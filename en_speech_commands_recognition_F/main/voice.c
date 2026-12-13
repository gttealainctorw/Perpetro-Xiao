#include "voice.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"
#include "esp_log.h"

#include "esp_afe_sr_iface.h"
#include "esp_afe_sr_models.h"
#include "esp_mn_iface.h"
#include "esp_mn_models.h"
#include "esp_mn_speech_commands.h"
#include "model_path.h"
#include "esp_board_init.h"

#include "commands.h"
#include "motion.h"
#include "settings.h"
#include "status_led.h"

static const char *TAG = "voice";

#define FEED_CORE   0
#define DETECT_CORE 1
#define MN_TIMEOUT_MS 6000

static const esp_afe_sr_iface_t *s_afe;
static esp_afe_sr_data_t *s_afe_data;
static srmodel_list_t *s_models;

static volatile bool s_listening;
static volatile float s_rms_dbfs = -120.0f, s_peak_dbfs = -120.0f; // after DC removal
static volatile float s_dc_dbfs = -120.0f;                          // DC offset of the raw mic
static volatile float s_afe_volume_db;
static char s_last_text[64] = "-";
static volatile float s_last_prob;
static volatile int s_wake_count, s_cmd_count, s_ignored_count;

static inline int64_t now_ms(void)
{
    return esp_timer_get_time() / 1000;
}

/* ------------------------------------------------------------------ */
static void feed_task(void *arg)
{
    const int chunk = s_afe->get_feed_chunksize(s_afe_data);
    const int nch = s_afe->get_feed_channel_num(s_afe_data);
    configASSERT(nch == esp_get_feed_channel());
    const int bytes = chunk * nch * sizeof(int16_t);
    int16_t *buf = malloc(bytes);
    configASSERT(buf);

    // DC blocker: the XIAO PDM microphone output carries a constant offset (about -28 dBFS),
    // which wastes headroom and biases the AFE. One-pole high-pass, ~12 Hz at 16 kHz.
    const float R = 0.995f;
    float x_prev = 0.0f, y_prev = 0.0f;

    double acc = 0.0, dc_acc = 0.0;
    int32_t peak = 0;
    uint32_t n = 0;
    int64_t t_report = now_ms();

    for (;;) {
        if (esp_get_feed_data(true, buf, bytes) != ESP_OK) {
            vTaskDelay(pdMS_TO_TICKS(5)); // do not feed stale/garbage audio
            continue;
        }
        for (int i = 0; i < chunk * nch; i++) {
            const float x = buf[i];
            float y = x - x_prev + R * y_prev;
            x_prev = x;
            y_prev = y;
            if (y > 32767.0f) {
                y = 32767.0f;
            } else if (y < -32768.0f) {
                y = -32768.0f;
            }
            const int32_t v = (int32_t)y;
            buf[i] = (int16_t)v;
            dc_acc += x;
            acc += (double)v * v;
            if (abs(v) > peak) {
                peak = abs(v);
            }
        }
        n += chunk * nch;
        if (now_ms() - t_report >= 1000) {
            double rms = sqrt(acc / (n ? n : 1));
            double dc = fabs(dc_acc / (n ? n : 1));
            s_rms_dbfs = 20.0f * log10f((float)(rms + 1e-3) / 32768.0f);
            s_peak_dbfs = 20.0f * log10f((float)(peak + 1) / 32768.0f);
            s_dc_dbfs = 20.0f * log10f((float)(dc + 1e-3) / 32768.0f);
            acc = 0;
            dc_acc = 0;
            peak = 0;
            n = 0;
            t_report = now_ms();
        }
        s_afe->feed(s_afe_data, buf);
    }
}

/* ------------------------------------------------------------------ */
static void start_listening(void)
{
    s_listening = true;
    status_led_set(true);
}

static void stop_listening(void)
{
    s_listening = false;
    status_led_set(false);
    s_afe->enable_wakenet(s_afe_data);
    printf("\n----- waiting for \"Jarvis\" -----\n");
}

static void handle_command(int cmd, float prob, const char *text)
{
    strlcpy(s_last_text, text, sizeof(s_last_text));
    s_last_prob = prob;

    if (cmd < 0 || cmd >= CMD_COUNT) {
        return;
    }
    if (prob < g_cfg.min_prob) {
        ESP_LOGW(TAG, "rejected \"%s\" (prob %.2f < min_prob %.2f)", text, prob, g_cfg.min_prob);
        s_ignored_count++;
        return;
    }
    if (motion_busy()) {
        if (cmd == CMD_STOP && prob >= g_cfg.stop_min_prob) {
            ESP_LOGI(TAG, "STOP while moving");
            motion_stop();
            status_led_blink(2);
            s_cmd_count++;
        } else {
            ESP_LOGW(TAG, "ignored \"%s\": robot is still moving (only \"stop\" is accepted)", text);
            s_ignored_count++;
        }
        return;
    }
    motion_result_t r = motion_request((cmd_t)cmd);
    if (r == MOTION_OK) {
        ESP_LOGI(TAG, "command: %s (\"%s\", prob %.2f)", cmd_name((cmd_t)cmd), text, prob);
        status_led_blink(1);
        s_cmd_count++;
    } else {
        ESP_LOGW(TAG, "command %s not accepted (%d)", cmd_name((cmd_t)cmd), r);
        s_ignored_count++;
    }
}

static void detect_task(void *arg)
{
    const int afe_chunk = s_afe->get_fetch_chunksize(s_afe_data);
    char *mn_name = esp_srmodel_filter(s_models, ESP_MN_PREFIX, ESP_MN_ENGLISH);
    configASSERT(mn_name);
    esp_mn_iface_t *mn = esp_mn_handle_from_name(mn_name);
    model_iface_data_t *md = mn->create(mn_name, MN_TIMEOUT_MS);
    configASSERT(mn->get_samp_chunksize(md) == afe_chunk);
    ESP_LOGI(TAG, "MultiNet model: %s", mn_name);

    // Register every phrase of the command table (several phrases per command)
    esp_mn_commands_alloc(mn, md);
    for (size_t i = 0; i < g_cmd_phrase_count; i++) {
        if (esp_mn_commands_add(g_cmd_phrases[i].id, g_cmd_phrases[i].phrase) != ESP_OK) {
            ESP_LOGE(TAG, "cannot add phrase \"%s\"", g_cmd_phrases[i].phrase);
        }
    }
    esp_mn_error_t *err = esp_mn_commands_update();
    if (err) {
        for (int i = 0; i < err->num; i++) {
            ESP_LOGE(TAG, "phrase rejected by the model: \"%s\"", err->phrases[i]->string);
        }
    }
    if (g_cfg.mn_threshold > 0.0f) {
        mn->set_det_threshold(md, g_cfg.mn_threshold);
        ESP_LOGI(TAG, "MultiNet threshold set to %.2f", g_cfg.mn_threshold);
    }
    mn->print_active_speech_commands(md);
    printf("\n----- ready: say \"Jarvis\", then a command -----\n");

    int64_t listen_until = 0;
    for (;;) {
        afe_fetch_result_t *res = s_afe->fetch(s_afe_data);
        if (!res || res->ret_value == ESP_FAIL) {
            ESP_LOGE(TAG, "AFE fetch error");
            vTaskDelay(pdMS_TO_TICKS(10));
            continue; // keep the voice pipeline alive
        }
        s_afe_volume_db = res->data_volume;

        if (res->wakeup_state == WAKENET_DETECTED) {
            s_wake_count++;
            printf("\n>>> WAKE WORD (volume %.1f dB) - listening\n", res->data_volume);
            mn->clean(md);
            start_listening();
            listen_until = now_ms() + g_cfg.listen_ms;
            if (g_cfg.wake_ack) {
                motion_request(CMD_ACK); // raises the left paw: "I heard you"
            }
            continue;
        }
        if (!s_listening) {
            continue;
        }
        if (motion_busy()) {
            listen_until = now_ms() + g_cfg.listen_ms; // stay attentive during and after a movement
        }

        esp_mn_state_t st = mn->detect(md, res->data);
        if (st == ESP_MN_STATE_DETECTED) {
            esp_mn_results_t *r = mn->get_results(md);
            for (int i = 0; i < r->num; i++) {
                printf("  TOP %d: id=%d (%s) prob=%.3f\n", i + 1, r->command_id[i],
                       cmd_name((cmd_t)r->command_id[i]), r->prob[i]);
            }
            if (r->num > 0) {
                handle_command(r->command_id[0], r->prob[0], r->string);
            }
            mn->clean(md);
            listen_until = now_ms() + g_cfg.listen_ms;
        } else if (st == ESP_MN_STATE_TIMEOUT) {
            if (now_ms() < listen_until || motion_busy()) {
                mn->clean(md); // window still open: keep listening without "Jarvis"
            } else {
                stop_listening();
            }
        }
    }
}

/* ------------------------------------------------------------------ */
void voice_start(void)
{
    s_models = esp_srmodel_init("model"); // partition label in partitions.csv
    ESP_ERROR_CHECK(esp_board_init(16000, 1, 16));

    afe_config_t *cfg = afe_config_init(esp_get_input_format(), s_models, AFE_TYPE_SR, AFE_MODE_LOW_COST);
    cfg->afe_linear_gain = g_cfg.mic_gain;
    cfg->wakenet_mode = g_cfg.wake_aggressive ? DET_MODE_95 : DET_MODE_90;
    ESP_LOGI(TAG, "AFE: wakenet=%s%s%s ns=%d vad=%d agc=%d gain=%.2f wake_mode=%s",
             cfg->wakenet_model_name ? cfg->wakenet_model_name : "none",
             cfg->wakenet_model_name_2 ? " + " : "", cfg->wakenet_model_name_2 ? cfg->wakenet_model_name_2 : "",
             cfg->ns_init, cfg->vad_init, cfg->agc_init, cfg->afe_linear_gain,
             g_cfg.wake_aggressive ? "aggressive" : "normal");

    s_afe = esp_afe_handle_from_config(cfg);
    s_afe_data = s_afe->create_from_config(cfg);
    afe_config_free(cfg);
    configASSERT(s_afe_data);

    xTaskCreatePinnedToCore(detect_task, "detect", 8 * 1024, NULL, 5, NULL, DETECT_CORE);
    xTaskCreatePinnedToCore(feed_task, "feed", 8 * 1024, NULL, 5, NULL, FEED_CORE);
}

void voice_print_status(void)
{
    printf("voice: %s | wakes=%d commands=%d ignored=%d | last=\"%s\" prob=%.3f\n",
           s_listening ? "LISTENING" : "waiting for Jarvis", s_wake_count, s_cmd_count, s_ignored_count,
           s_last_text, s_last_prob);
    printf("mic: rms=%.1f dBFS peak=%.1f dBFS (DC removed, offset was %.1f dBFS) | afe volume=%.1f dB | gain=%.2f\n",
           s_rms_dbfs, s_peak_dbfs, s_dc_dbfs, s_afe_volume_db, g_cfg.mic_gain);
}

void voice_print_levels(int seconds)
{
    for (int i = 0; i < seconds; i++) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        printf("mic rms=%6.1f dBFS  peak=%6.1f dBFS  dc=%6.1f dBFS  afe=%5.1f dB\n", s_rms_dbfs, s_peak_dbfs,
               s_dc_dbfs, s_afe_volume_db);
    }
}
