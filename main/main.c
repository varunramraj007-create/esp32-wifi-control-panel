/* sub1 - Wi-Fi Control Panel
 *
 * Boot sequence:
 *   1. load settings from NVS
 *   2. start the LED (PWM) with the saved mode
 *   3. join the saved Wi-Fi, or open the setup hotspot
 *   4. start mDNS (http://<name>.local), the web server and the BOOT button
 *   5. if this firmware just arrived by OTA: run the self-test, then confirm
 *      it or roll back */
#include "app_config.h"
#include "button.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "led_control.h"
#include "mdns_service.h"
#include "ota_update.h"
#include "sdkconfig.h"
#include "settings.h"
#include "system_util.h"
#include "web_server.h"
#include "wifi_manager.h"

static const char *TAG = "main";

static void print_banner(void)
{
    const esp_app_desc_t *app = esp_app_get_description();
    ESP_LOGI(TAG, "==============================================");
    ESP_LOGI(TAG, " sub1 Wi-Fi Control Panel v%s", app->version);
    ESP_LOGI(TAG, " slot %s (%s), reset: %s", esp_ota_get_running_partition()->label,
             ota_running_state_str(), reset_reason_str());
    ESP_LOGI(TAG, "==============================================");
}

static void start_web(void)
{
#if CONFIG_PANEL_FAULT_INJECT
    ESP_LOGE(TAG, "FAULT INJECTION BUILD: web server NOT started (rollback demo)");
#else
    ESP_ERROR_CHECK(web_server_start());
#endif
}

void app_main(void)
{
    print_banner();
    ESP_ERROR_CHECK(settings_init());

    panel_settings_t s;
    settings_snapshot(&s);
    ESP_ERROR_CHECK(led_control_start(s.led_mode, s.brightness));
    ESP_ERROR_CHECK(wifi_manager_start(&s));

    if (wifi_manager_kind() == WIFI_KIND_SETUP) {
        led_control_set(LED_MODE_BLINK, 100);         /* "I need setting up" (not saved) */
    } else {
        mdns_service_start(s.name);                   /* failure here is not fatal */
    }
    start_web();
    ESP_ERROR_CHECK(button_start());
    ota_selftest_start();
    ESP_LOGI(TAG, "ready");
}
