#include "mdns_service.h"

#include <stdbool.h>

#include "esp_log.h"
#include "mdns.h"

static const char *TAG = "mdns";
static bool s_running;

esp_err_t mdns_service_start(const char *name)
{
    esp_err_t err = mdns_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "init failed: %s", esp_err_to_name(err));
        return err;
    }
    s_running = true;
    mdns_instance_name_set("ESP32 Control Panel");
    mdns_service_add(NULL, "_http", "_tcp", 80, NULL, 0);
    return mdns_service_rename(name);
}

esp_err_t mdns_service_rename(const char *name)
{
    if (!s_running) return ESP_ERR_INVALID_STATE;
    esp_err_t err = mdns_hostname_set(name);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "open http://%s.local", name);
    } else {
        ESP_LOGE(TAG, "hostname failed: %s", esp_err_to_name(err));
    }
    return err;
}
