/* settings.h - settings kept in NVS (a small key-value store in flash),
 * so they survive power cycles and firmware updates. */
#ifndef SETTINGS_H
#define SETTINGS_H

#include <stdbool.h>

#include "esp_err.h"
#include "led_curve.h"
#include "validate.h"

typedef struct {
    char       ssid[SSID_MAX_LEN + 1];
    char       pass[WIFI_PASS_MAX_LEN + 1];
    char       name[DEVICE_NAME_MAX_LEN + 1];
    int        brightness;      /* 0..100 */
    led_mode_t led_mode;
} panel_settings_t;

esp_err_t settings_init(void);                 /* open NVS (formats it if needed) */
void      settings_snapshot(panel_settings_t *out);   /* copy of current settings */
bool      settings_have_wifi(void);

/* Each save validates, writes to flash, then updates the copy in RAM. */
esp_err_t settings_save_wifi(const char *ssid, const char *pass);
esp_err_t settings_save_name(const char *name);
esp_err_t settings_save_led(led_mode_t mode, int brightness);
esp_err_t settings_forget_wifi(void);

#endif
