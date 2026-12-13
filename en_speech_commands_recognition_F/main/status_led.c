#include "status_led.h"

#include "driver/gpio.h"
#include "esp_timer.h"

#define LED_GPIO       21
#define LED_ON_LEVEL   0
#define BLINK_HALF_US  90000

static bool s_state;
static volatile int s_toggles_left;
static esp_timer_handle_t s_timer;

static void drive(bool on)
{
    gpio_set_level(LED_GPIO, on ? LED_ON_LEVEL : !LED_ON_LEVEL);
}

static void blink_cb(void *arg)
{
    if (s_toggles_left <= 0) {
        drive(s_state);
        return;
    }
    s_toggles_left--;
    drive(s_toggles_left % 2 == 1); // on, off, on, off ...
    esp_timer_start_once(s_timer, BLINK_HALF_US);
}

void status_led_init(void)
{
    gpio_config_t io = {
        .pin_bit_mask = 1ULL << LED_GPIO,
        .mode = GPIO_MODE_OUTPUT,
    };
    gpio_config(&io);
    drive(false);
    const esp_timer_create_args_t args = {.callback = blink_cb, .name = "led"};
    esp_timer_create(&args, &s_timer);
}

void status_led_set(bool on)
{
    s_state = on;
    if (s_toggles_left <= 0) {
        drive(on);
    }
}

void status_led_blink(int times)
{
    esp_timer_stop(s_timer);
    s_toggles_left = times * 2;
    blink_cb(NULL);
}
