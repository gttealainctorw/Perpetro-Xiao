#include "motion.h"
#include "motion_internal.h"

#include <math.h>
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "settings.h"
#include "status_led.h"

static const char *TAG = "motion";

#define MOTION_TASK_CORE  0
#define MOTION_TASK_PRIO  7
#define MOTION_TASK_STACK 4096

typedef struct {
    cmd_t cmd;      // CMD_NONE + has_pose for a raw pose request
    bool has_pose;
    pose_t pose;
} motion_req_t;

static QueueHandle_t s_queue;
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;

static pose_t s_cur = POSE_STAND;      // last pose written (already clamped)
static TickType_t s_last_wake;         // 50 Hz frame clock
static volatile bool s_busy;           // a user command is queued or running
static volatile bool s_abort;          // "stop" requested
static volatile bool s_recovering;     // returning to stand after a stop: not interruptible
static volatile cmd_t s_running = CMD_NONE;

/* ------------------------------------------------------------------ */
/* Easing                                                              */
/* ------------------------------------------------------------------ */
float ease_apply(ease_t e, float t)
{
    if (t <= 0.0f) {
        return 0.0f;
    }
    if (t >= 1.0f) {
        return 1.0f;
    }
    switch (e) {
    case EASE_LINEAR:
        return t;
    case EASE_SMOOTH:
        return t * t * (3.0f - 2.0f * t);
    case EASE_MINJERK:
    default:
        return t * t * t * (10.0f + t * (-15.0f + 6.0f * t));
    }
}

/* ------------------------------------------------------------------ */
/* Primitives (motion task only)                                       */
/* ------------------------------------------------------------------ */
bool mv_tick(void)
{
    const TickType_t period = pdMS_TO_TICKS(MOTION_PERIOD_MS);
    TickType_t now = xTaskGetTickCount();
    if ((TickType_t)(now - s_last_wake) > 3 * period) {
        s_last_wake = now; // we were idle: restart the frame clock instead of bursting
    }
    xTaskDelayUntil(&s_last_wake, period);
    return !s_abort;
}

void mv_write(const pose_t *p)
{
    for (int i = 0; i < LEG_COUNT; i++) {
        s_cur.a[i] = servo_hal_clamp(i, p->a[i]);
    }
    servo_hal_write(&s_cur);
}

pose_t mv_pose(void)
{
    return s_cur;
}

bool mv_to(pose_t target, uint32_t ms, ease_t e)
{
    for (int i = 0; i < LEG_COUNT; i++) {
        target.a[i] = servo_hal_clamp(i, target.a[i]);
    }
    if (ms < MOTION_PERIOD_MS) {
        ms = MOTION_PERIOD_MS;
    }
    const pose_t from = s_cur;
    const int64_t t0 = esp_timer_get_time();
    const float dur_us = (float)ms * 1000.0f;
    for (;;) {
        if (!mv_tick()) {
            return false;
        }
        float t = (float)(esp_timer_get_time() - t0) / dur_us;
        if (t > 1.0f) {
            t = 1.0f;
        }
        const float k = ease_apply(e, t);
        pose_t p;
        for (int i = 0; i < LEG_COUNT; i++) {
            p.a[i] = from.a[i] + (target.a[i] - from.a[i]) * k;
        }
        mv_write(&p);
        if (t >= 1.0f) {
            return true;
        }
    }
}

bool mv_hold(uint32_t ms)
{
    const int64_t end = esp_timer_get_time() + (int64_t)ms * 1000;
    while (esp_timer_get_time() < end) {
        if (!mv_tick()) {
            return false;
        }
    }
    return true;
}

bool mv_keyframes(const keyframe_t *k, int n)
{
    for (int i = 0; i < n; i++) {
        if (!mv_to(k[i].pose, k[i].ms, EASE_MINJERK)) {
            return false;
        }
        if (k[i].hold_ms && !mv_hold(k[i].hold_ms)) {
            return false;
        }
    }
    return true;
}

/* Duration so that the min-jerk peak speed (1.875 x average) stays below careful_dps */
static uint32_t careful_ms(float delta_deg)
{
    float ms = delta_deg * 1.875f / g_cfg.careful_dps * 1000.0f;
    return ms < 350.0f ? 350 : (uint32_t)ms;
}

static float pair_delta(const pose_t *a, const pose_t *b, int l1, int l2)
{
    return fmaxf(fabsf(a->a[l1] - b->a[l1]), fabsf(a->a[l2] - b->a[l2]));
}

bool mv_careful(pose_t target)
{
    for (int i = 0; i < LEG_COUNT; i++) {
        target.a[i] = servo_hal_clamp(i, target.a[i]);
    }
    const float d_front = pair_delta(&s_cur, &target, LEG_FL, LEG_FR);
    const float d_rear = pair_delta(&s_cur, &target, LEG_BL, LEG_BR);
    const float d_max = fmaxf(d_front, d_rear);
    if (d_max < 0.5f) {
        return true;
    }
    if (d_max < 12.0f) {
        // Small correction: all legs together is stable enough
        return mv_to(target, careful_ms(d_max), EASE_MINJERK) && mv_hold(100);
    }
    // Rear legs coming back from splayed-backward (towards 90) lift the rear. The front feet
    // must stay planted under the chest while that happens (front legs stretched forward leave
    // the robot hanging on its heavy rear and it rotates nose-up, seen on video). So: front feet
    // a little back under the chest, rear up slowly, then the front to its target.
    const float rear_back = fmaxf(s_cur.a[LEG_BL] - target.a[LEG_BL], s_cur.a[LEG_BR] - target.a[LEG_BR]);
    if (rear_back > 15.0f && fmaxf(s_cur.a[LEG_BL], s_cur.a[LEG_BR]) > 105.0f) {
        pose_t lean = s_cur;
        lean.a[LEG_FL] = fminf(s_cur.a[LEG_FL], 80.0f);
        lean.a[LEG_FR] = fminf(s_cur.a[LEG_FR], 80.0f);
        const float d_lean = pair_delta(&s_cur, &lean, LEG_FL, LEG_FR);
        if (d_lean >= 0.5f && (!mv_to(lean, careful_ms(d_lean) + 300, EASE_MINJERK) || !mv_hold(300))) {
            return false;
        }
        pose_t rear_up = s_cur;
        rear_up.a[LEG_BL] = target.a[LEG_BL];
        rear_up.a[LEG_BR] = target.a[LEG_BR];
        if (!mv_to(rear_up, careful_ms(rear_back) * 2, EASE_MINJERK) || !mv_hold(300)) {
            return false;
        }
        const float d_front = pair_delta(&s_cur, &target, LEG_FL, LEG_FR);
        return mv_to(target, careful_ms(d_front) * 3 / 2, EASE_MINJERK) && mv_hold(200);
    }

    // Move one pair at a time: the other pair stays planted and keeps the body stable.
    // The pair that has further to go moves first.
    const bool front_first = d_front >= d_rear;
    pose_t mid = s_cur;
    const int a = front_first ? LEG_FL : LEG_BL;
    const int b = front_first ? LEG_FR : LEG_BR;
    mid.a[a] = target.a[a];
    mid.a[b] = target.a[b];
    if (!mv_to(mid, careful_ms(front_first ? d_front : d_rear), EASE_MINJERK) || !mv_hold(150)) {
        return false;
    }
    const float d_second = front_first ? d_rear : d_front;
    if (d_second >= 0.5f && !mv_to(target, careful_ms(d_second), EASE_MINJERK)) {
        return false;
    }
    return mv_hold(150);
}

static posture_t posture_of(const pose_t *p)
{
    const float front = (p->a[LEG_FL] + p->a[LEG_FR]) * 0.5f;
    const float rear = (p->a[LEG_BL] + p->a[LEG_BR]) * 0.5f;
    if (front >= 140.0f && (rear >= 150.0f || rear <= 40.0f)) {
        return POSTURE_LIE;
    }
    if (rear >= 115.0f && front <= 110.0f) {
        return POSTURE_SIT;
    }
    for (int i = 0; i < LEG_COUNT; i++) {
        if (fabsf(p->a[i] - 90.0f) > 6.0f) {
            return POSTURE_OTHER;
        }
    }
    return POSTURE_STAND;
}

posture_t mv_posture(void)
{
    return posture_of(&s_cur);
}

const char *posture_name(posture_t p)
{
    switch (p) {
    case POSTURE_STAND: return "stand";
    case POSTURE_SIT:   return "sit";
    case POSTURE_LIE:   return "lie";
    default:            return "other";
    }
}

bool mv_stand_safely(void)
{
    const posture_t ps = mv_posture();
    const pose_t c = mv_pose();
    // Seen on video of the real robot (heavy at the back): with the front legs stretched forward
    // the front end does NOT come down, the robot stays sitting on its rear with the front legs in
    // the air, and lifting the rear then rotates it nose-up onto its back end. The front feet must
    // stay planted UNDER the chest. So getting up is the sit-down sequence in reverse (the sit
    // itself never tips it over): front feet a little back under the chest, then the rear rises
    // slowly in two steps, nose slightly down, and only then the final stand.
    if (ps == POSTURE_SIT) {
        const keyframe_t up[] = {
            {POSE(80, 80, c.a[LEG_BL], c.a[LEG_BR]), 700, 300}, // front feet under the chest
            {POSE(78, 78, 115, 115), 1500, 300},                // rear up halfway
            {POSE(75, 75, 95, 95), 1500, 300},                  // rear nearly straight, nose a bit down
            {POSE_STAND, 900, 200},
        };
        return mv_keyframes(up, sizeof(up) / sizeof(up[0]));
    }
    if (ps == POSTURE_LIE && c.a[LEG_BL] > 90.0f) {
        const keyframe_t up[] = {
            {POSE(175, 175, 110, 110), 1200, 300}, // rear up part way, chest still on the floor
            {POSE(75, 75, 110, 110), 1800, 300},   // front feet come under the chest: body up
            {POSE(75, 75, 95, 95), 900, 250},
            {POSE_STAND, 900, 200},
        };
        return mv_keyframes(up, sizeof(up) / sizeof(up[0]));
    }
    if (ps == POSTURE_LIE) {
        // legacy flat pose with the rear feet tucked forward: rear goes back while lying first
        const keyframe_t back[] = {{POSE(175, 175, 175, 175), 1500, 300}};
        return mv_keyframes(back, 1) && mv_stand_safely();
    }
    return mv_careful(POSE_STAND);
}

/* ------------------------------------------------------------------ */
/* Task                                                                */
/* ------------------------------------------------------------------ */
static void run_request(const motion_req_t *req)
{
    if (req->has_pose) {
        mv_careful(req->pose);
        return;
    }
    switch (req->cmd) {
    case CMD_WALK:
    case CMD_BACK:
    case CMD_LEFT:
    case CMD_RIGHT:
        gait_run(req->cmd);
        break;
    case CMD_STOP:
    case CMD_STAND:
        mv_stand_safely();
        break;
    default:
        anim_run(req->cmd);
        break;
    }
}

static void motion_task(void *arg)
{
    motion_req_t req;
    for (;;) {
        TickType_t wait = portMAX_DELAY;
        // Release the torque only when lying with the belly on the floor. Standing or sitting
        // with the servos released, the body (heavy at the back) sags; when the next command
        // re-grabs the legs they snap back to the last pose at full speed, and that kick flipped
        // the robot over backwards. So in any posture that stands on its legs, keep holding.
        if (servo_hal_attached() && g_cfg.idle_detach_ms > 0 && mv_posture() == POSTURE_LIE) {
            wait = pdMS_TO_TICKS(g_cfg.idle_detach_ms);
        }
        if (xQueueReceive(s_queue, &req, wait) != pdTRUE) {
            servo_hal_detach(); // idle: release torque (quieter for the microphone, saves battery)
            ESP_LOGI(TAG, "idle -> servos released (posture: %s)", posture_name(mv_posture()));
            continue;
        }

        const bool is_nod = !req.has_pose && req.cmd == CMD_ACK;
        if (is_nod && mv_posture() != POSTURE_STAND && mv_posture() != POSTURE_SIT) {
            continue; // "I heard you" cue only when standing or sitting (never wakes a sleeping robot)
        }
        s_running = req.cmd;
        s_last_wake = xTaskGetTickCount();
        if (!servo_hal_attached()) {
            // Re-grab the legs at the last known pose before moving
            servo_hal_write(&s_cur);
            vTaskDelay(pdMS_TO_TICKS(80));
        }

        const int64_t t0 = esp_timer_get_time();
        if (!is_nod) {
            ESP_LOGI(TAG, ">> %s (from %s)", req.has_pose ? "pose" : cmd_name(req.cmd), posture_name(mv_posture()));
        } else {
            ESP_LOGI(TAG, "wake word heard -> %s (from %s)", g_cfg.wake_ack == 2 ? "nod" : "left paw up",
                     posture_name(mv_posture()));
        }
        run_request(&req);

        if (s_abort) {
            s_recovering = true;
            s_abort = false;
            ESP_LOGW(TAG, "stopped -> returning to stand carefully");
            mv_stand_safely();
            s_recovering = false;
            s_abort = false;
        }
        if (!is_nod) {
            mv_hold(g_cfg.settle_ms);
            ESP_LOGI(TAG, "<< %s done in %d ms, posture %s", req.has_pose ? "pose" : cmd_name(req.cmd),
                     (int)((esp_timer_get_time() - t0) / 1000), posture_name(mv_posture()));
        }
        if (req.cmd == CMD_SLEEP && !req.has_pose) {
            servo_hal_detach();
            status_led_set(false);
        }
        s_running = CMD_NONE;
        if (!is_nod) {
            s_abort = false; // a "stop" heard during the settle pause has nothing left to stop
            s_busy = false;
        }
    }
}

void motion_init(void)
{
    s_queue = xQueueCreate(1, sizeof(motion_req_t));
    configASSERT(s_queue);
    // Power-on: the real leg position is unknown, so the first pose is a gentle stand
    s_cur = POSE_STAND;
    servo_hal_write(&s_cur);
    xTaskCreatePinnedToCore(motion_task, "motion", MOTION_TASK_STACK, NULL, MOTION_TASK_PRIO, NULL,
                            MOTION_TASK_CORE);
}

static motion_result_t submit(const motion_req_t *req, bool is_nod)
{
    bool accepted = false;
    taskENTER_CRITICAL(&s_lock);
    if (!s_busy) {
        if (!is_nod) {
            s_busy = true;
        }
        accepted = true;
    }
    taskEXIT_CRITICAL(&s_lock);
    if (!accepted) {
        return MOTION_BUSY;
    }
    if (is_nod && s_running != CMD_NONE) {
        return MOTION_BUSY; // already moving: no acknowledgement gesture
    }
    xQueueOverwrite(s_queue, req);
    return MOTION_OK;
}

motion_result_t motion_request(cmd_t cmd)
{
    if (cmd == CMD_STOP) {
        motion_stop();
        return MOTION_OK;
    }
    if (cmd == CMD_NONE || (cmd >= CMD_COUNT && cmd != CMD_ACK)) {
        return MOTION_INVALID;
    }
    motion_req_t req = {.cmd = cmd, .has_pose = false};
    return submit(&req, cmd == CMD_ACK);
}

motion_result_t motion_request_pose(pose_t pose)
{
    motion_req_t req = {.cmd = CMD_NONE, .has_pose = true, .pose = pose};
    return submit(&req, false);
}

void motion_stop(void)
{
    if (s_busy || s_running != CMD_NONE) {
        if (!s_recovering) {
            s_abort = true;
        }
        return;
    }
    motion_req_t req = {.cmd = CMD_STAND, .has_pose = false};
    submit(&req, false);
}

bool motion_busy(void)
{
    return s_busy;
}

void motion_print_status(void)
{
    printf("posture=%s attached=%d busy=%d running=%s\n", posture_name(mv_posture()), servo_hal_attached(),
           s_busy, s_running == CMD_NONE ? "-" : cmd_name(s_running));
    printf("pose deg   FL=%.1f FR=%.1f BL=%.1f BR=%.1f\n", s_cur.a[0], s_cur.a[1], s_cur.a[2], s_cur.a[3]);
    printf("pulse us   FL=%.0f FR=%.0f BL=%.0f BR=%.0f\n", servo_hal_pulse_us(0, s_cur.a[0]),
           servo_hal_pulse_us(1, s_cur.a[1]), servo_hal_pulse_us(2, s_cur.a[2]), servo_hal_pulse_us(3, s_cur.a[3]));
}
