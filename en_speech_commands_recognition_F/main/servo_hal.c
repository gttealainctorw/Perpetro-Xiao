#include "servo_hal.h"

#include "driver/ledc.h"
#include "esp_log.h"

static const char *TAG = "servo";

#define SERVO_TIMER      LEDC_TIMER_0
#define SERVO_MODE       LEDC_LOW_SPEED_MODE
#define SERVO_RES        LEDC_TIMER_14_BIT
#define SERVO_DUTY_MAX   ((1u << 14) - 1)

static const int s_gpio[LEG_COUNT] = {SERVO_FL_GPIO, SERVO_FR_GPIO, SERVO_BL_GPIO, SERVO_BR_GPIO};
static const ledc_channel_t s_ch[LEG_COUNT] = {LEDC_CHANNEL_0, LEDC_CHANNEL_1, LEDC_CHANNEL_2, LEDC_CHANNEL_3};
// Mounting direction: FR and BL are mirrored (same as set_fr/set_bl in the original firmware)
static const float s_dir[LEG_COUNT] = {+1.0f, -1.0f, -1.0f, +1.0f};

static bool s_attached = false;

float servo_hal_clamp(int leg, float deg)
{
    if (deg < g_cfg.min_deg[leg]) {
        return g_cfg.min_deg[leg];
    }
    if (deg > g_cfg.max_deg[leg]) {
        return g_cfg.max_deg[leg];
    }
    return deg;
}

float servo_hal_pulse_us(int leg, float deg)
{
    deg = servo_hal_clamp(leg, deg);
    float us = g_cfg.center_us[leg] + s_dir[leg] * (deg - 90.0f) * g_cfg.us_per_deg[leg];
    // Absolute safety net, whatever the calibration says
    if (us < 450.0f) {
        us = 450.0f;
    } else if (us > 2550.0f) {
        us = 2550.0f;
    }
    return us;
}

static uint32_t us_to_duty(float us)
{
    float duty = us * (float)(SERVO_DUTY_MAX + 1) / (float)SERVO_PERIOD_US + 0.5f;
    return (uint32_t)duty;
}

void servo_hal_init(void)
{
    ledc_timer_config_t timer = {
        .speed_mode = SERVO_MODE,
        .timer_num = SERVO_TIMER,
        .duty_resolution = SERVO_RES,
        .freq_hz = SERVO_FREQ_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer));

    for (int i = 0; i < LEG_COUNT; i++) {
        ledc_channel_config_t ch = {
            .gpio_num = s_gpio[i],
            .speed_mode = SERVO_MODE,
            .channel = s_ch[i],
            .intr_type = LEDC_INTR_DISABLE,
            .timer_sel = SERVO_TIMER,
            .duty = 0, // start released; motion_init() decides the first pose
            .hpoint = 0,
        };
        ESP_ERROR_CHECK(ledc_channel_config(&ch));
    }
    s_attached = false;
    ESP_LOGI(TAG, "LEDC ready (50 Hz, 14 bit, %.2f us/step)", (float)SERVO_PERIOD_US / (SERVO_DUTY_MAX + 1));
}

void servo_hal_write(const pose_t *p)
{
    for (int i = 0; i < LEG_COUNT; i++) {
        ledc_set_duty(SERVO_MODE, s_ch[i], us_to_duty(servo_hal_pulse_us(i, p->a[i])));
        ledc_update_duty(SERVO_MODE, s_ch[i]);
    }
    s_attached = true;
}

void servo_hal_detach(void)
{
    for (int i = 0; i < LEG_COUNT; i++) {
        ledc_set_duty(SERVO_MODE, s_ch[i], 0);
        ledc_update_duty(SERVO_MODE, s_ch[i]);
    }
    s_attached = false;
}

bool servo_hal_attached(void)
{
    return s_attached;
}
