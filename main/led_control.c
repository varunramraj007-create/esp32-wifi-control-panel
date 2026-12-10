#include "led_control.h"

#include "app_config.h"
#include "driver/ledc.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "system_util.h"

static const char *TAG = "led";

#define LED_SPEED_MODE LEDC_LOW_SPEED_MODE
#define LED_TIMER      LEDC_TIMER_0
#define LED_CHANNEL    LEDC_CHANNEL_0

static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static led_mode_t s_mode = LED_MODE_OFF;
static led_mode_t s_last_lit = LED_MODE_ON;     /* restored by toggle */
static int s_brightness;

static esp_err_t pwm_init(void)
{
    const ledc_timer_config_t timer = {
        .speed_mode = LED_SPEED_MODE,
        .duty_resolution = (ledc_timer_bit_t)PANEL_LED_PWM_BITS,
        .timer_num = LED_TIMER,
        .freq_hz = PANEL_LED_PWM_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    const ledc_channel_config_t channel = {
        .gpio_num = PANEL_LED_GPIO,
        .speed_mode = LED_SPEED_MODE,
        .channel = LED_CHANNEL,
        .timer_sel = LED_TIMER,
        .duty = 0,
        .hpoint = 0,
    };
    esp_err_t err = ledc_timer_config(&timer);
    return err == ESP_OK ? ledc_channel_config(&channel) : err;
}

static void led_task(void *arg)
{
    (void)arg;
    uint32_t last_duty = UINT32_MAX;
    for (;;) {
        led_mode_t mode;
        int brightness;
        led_control_get(&mode, &brightness);
        int level = led_level_at(mode, brightness, uptime_ms());
        uint32_t duty = led_percent_to_duty(level, PANEL_LED_PWM_BITS);
        if (duty != last_duty) {                 /* only touch hardware on change */
            ledc_set_duty(LED_SPEED_MODE, LED_CHANNEL, duty);
            ledc_update_duty(LED_SPEED_MODE, LED_CHANNEL);
            last_duty = duty;
        }
        vTaskDelay(pdMS_TO_TICKS(PANEL_LED_UPDATE_MS));
    }
}

esp_err_t led_control_start(led_mode_t mode, int brightness)
{
    esp_err_t err = pwm_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "PWM init failed: %s", esp_err_to_name(err));
        return err;
    }
    led_control_set(mode, brightness);
    if (xTaskCreate(led_task, "led", 2048, NULL, 3, NULL) != pdPASS) return ESP_ERR_NO_MEM;
    return ESP_OK;
}

void led_control_set(led_mode_t mode, int brightness)
{
    if ((unsigned)mode >= LED_MODE_COUNT) mode = LED_MODE_OFF;
    if (brightness < 0) brightness = 0;
    if (brightness > 100) brightness = 100;
    portENTER_CRITICAL(&s_lock);
    s_mode = mode;
    s_brightness = brightness;
    if (mode != LED_MODE_OFF) s_last_lit = mode;
    portEXIT_CRITICAL(&s_lock);
}

void led_control_get(led_mode_t *mode, int *brightness)
{
    portENTER_CRITICAL(&s_lock);
    *mode = s_mode;
    *brightness = s_brightness;
    portEXIT_CRITICAL(&s_lock);
}

void led_control_toggle(void)
{
    portENTER_CRITICAL(&s_lock);
    s_mode = (s_mode == LED_MODE_OFF) ? s_last_lit : LED_MODE_OFF;
    portEXIT_CRITICAL(&s_lock);
}
