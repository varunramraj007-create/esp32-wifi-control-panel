#include "settings.h"

#include <string.h>

#include "app_config.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char *TAG = "settings";
static const char *NVS_NAMESPACE = "panel";

static panel_settings_t s_current;      /* RAM copy, guarded by s_lock */
static SemaphoreHandle_t s_lock;

static void apply_defaults(panel_settings_t *s)
{
    memset(s, 0, sizeof *s);
    strcpy(s->name, PANEL_DEFAULT_NAME);
    s->brightness = PANEL_DEFAULT_BRIGHTNESS;
    s->led_mode = LED_MODE_ON;
}

/* Read one string key; keep `out` unchanged if missing or invalid. */
static void read_str(nvs_handle_t h, const char *key, char *out, size_t size,
                     bool (*valid)(const char *))
{
    char buf[80];
    size_t len = sizeof buf;
    if (size > sizeof buf || nvs_get_str(h, key, buf, &len) != ESP_OK) return;
    if (strlen(buf) >= size || (valid && !valid(buf))) {
        ESP_LOGW(TAG, "ignoring invalid stored '%s'", key);
        return;
    }
    strcpy(out, buf);
}

static void load_from_flash(panel_settings_t *s)
{
    nvs_handle_t h;
    apply_defaults(s);
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &h) != ESP_OK) return; /* first boot */

    read_str(h, "ssid", s->ssid, sizeof s->ssid, validate_ssid);
    read_str(h, "pass", s->pass, sizeof s->pass, validate_wifi_password);
    read_str(h, "name", s->name, sizeof s->name, validate_device_name);
    uint8_t b, m;
    if (nvs_get_u8(h, "bright", &b) == ESP_OK && b <= 100) s->brightness = b;
    if (nvs_get_u8(h, "mode", &m) == ESP_OK && m < LED_MODE_COUNT) s->led_mode = (led_mode_t)m;
    if (s->ssid[0] == '\0') s->pass[0] = '\0';   /* never keep a password alone */
    nvs_close(h);
}

esp_err_t settings_init(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS layout changed, erasing it");
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    if (err != ESP_OK) return err;

    s_lock = xSemaphoreCreateMutex();
    if (s_lock == NULL) return ESP_ERR_NO_MEM;
    load_from_flash(&s_current);
    ESP_LOGI(TAG, "name=%s wifi=%s led=%s %d%%", s_current.name,
             s_current.ssid[0] ? s_current.ssid : "(none)",
             led_mode_name(s_current.led_mode), s_current.brightness);
    return ESP_OK;
}

void settings_snapshot(panel_settings_t *out)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    *out = s_current;
    xSemaphoreGive(s_lock);
}

bool settings_have_wifi(void)
{
    panel_settings_t s;
    settings_snapshot(&s);
    return s.ssid[0] != '\0';
}

/* Open NVS, let `write` set keys, commit; on success copy `next` into RAM. */
static esp_err_t commit(const panel_settings_t *next,
                        esp_err_t (*write)(nvs_handle_t, const panel_settings_t *))
{
    nvs_handle_t h;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h);
    if (err == ESP_OK) {
        err = write(h, next);
        if (err == ESP_OK) err = nvs_commit(h);
        nvs_close(h);
    }
    if (err == ESP_OK) s_current = *next;
    xSemaphoreGive(s_lock);
    if (err != ESP_OK) ESP_LOGE(TAG, "save failed: %s", esp_err_to_name(err));
    return err;
}

static esp_err_t write_wifi(nvs_handle_t h, const panel_settings_t *s)
{
    esp_err_t err = nvs_set_str(h, "ssid", s->ssid);
    return err == ESP_OK ? nvs_set_str(h, "pass", s->pass) : err;
}

static esp_err_t write_name(nvs_handle_t h, const panel_settings_t *s)
{
    return nvs_set_str(h, "name", s->name);
}

static esp_err_t write_led(nvs_handle_t h, const panel_settings_t *s)
{
    esp_err_t err = nvs_set_u8(h, "bright", (uint8_t)s->brightness);
    return err == ESP_OK ? nvs_set_u8(h, "mode", (uint8_t)s->led_mode) : err;
}

esp_err_t settings_save_wifi(const char *ssid, const char *pass)
{
    if (!validate_ssid(ssid) || !validate_wifi_password(pass)) return ESP_ERR_INVALID_ARG;
    panel_settings_t next;
    settings_snapshot(&next);
    strcpy(next.ssid, ssid);
    strcpy(next.pass, pass);
    return commit(&next, write_wifi);
}

esp_err_t settings_save_name(const char *name)
{
    if (!validate_device_name(name)) return ESP_ERR_INVALID_ARG;
    panel_settings_t next;
    settings_snapshot(&next);
    strcpy(next.name, name);
    return commit(&next, write_name);
}

esp_err_t settings_save_led(led_mode_t mode, int brightness)
{
    if ((unsigned)mode >= LED_MODE_COUNT || brightness < 0 || brightness > 100) {
        return ESP_ERR_INVALID_ARG;
    }
    panel_settings_t next;
    settings_snapshot(&next);
    next.led_mode = mode;
    next.brightness = brightness;
    return commit(&next, write_led);
}

esp_err_t settings_forget_wifi(void)
{
    panel_settings_t next;
    settings_snapshot(&next);
    next.ssid[0] = '\0';
    next.pass[0] = '\0';
    return commit(&next, write_wifi);
}
