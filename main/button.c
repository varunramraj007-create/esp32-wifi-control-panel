#include "button.h"

#include "app_config.h"
#include "button_fsm.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "led_control.h"
#include "settings.h"
#include "system_util.h"

static const char *TAG = "button";

static void on_long_press(void)
{
    ESP_LOGW(TAG, "held 5 s: forgetting Wi-Fi, restarting into setup mode");
    led_control_set(LED_MODE_BLINK, 100);
    if (settings_forget_wifi() != ESP_OK) {
        ESP_LOGE(TAG, "could not erase Wi-Fi settings");
        return;
    }
    restart_later(PANEL_RESTART_DELAY_MS);
}

static void button_task(void *arg)
{
    (void)arg;
    btn_fsm_t fsm;
    btn_fsm_init(&fsm, uptime_ms());
    for (;;) {
        bool pressed = gpio_get_level(PANEL_BUTTON_GPIO) == 0;   /* active low */
        btn_event_t evt = btn_fsm_update(&fsm, pressed, uptime_ms());
        if (evt == BTN_EVT_SHORT) {
            led_control_toggle();
            ESP_LOGI(TAG, "short press: LED toggled");
        } else if (evt == BTN_EVT_LONG) {
            on_long_press();
        }
        vTaskDelay(pdMS_TO_TICKS(PANEL_BUTTON_POLL_MS));
    }
}

esp_err_t button_start(void)
{
    const gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << PANEL_BUTTON_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t err = gpio_config(&cfg);
    if (err != ESP_OK) return err;
    if (xTaskCreate(button_task, "button", 3072, NULL, 4, NULL) != pdPASS) return ESP_ERR_NO_MEM;
    return ESP_OK;
}
