/* app_config.h - every pin, name and timing used by sub1, in one place. */
#ifndef APP_CONFIG_H
#define APP_CONFIG_H

/* Pins (ESP32 DevKit V1) */
#define PANEL_LED_GPIO            2       /* on-board blue LED, active high   */
#define PANEL_BUTTON_GPIO         0       /* on-board BOOT button, low = held */

/* Names */
#define PANEL_DEFAULT_NAME        "esp32-panel"   /* -> http://esp32-panel.local */
#define PANEL_SETUP_AP_PREFIX     "ESP32-Setup-"  /* + last 4 hex digits of MAC  */
#define PANEL_SETUP_AP_CHANNEL    1
#define PANEL_SETUP_AP_MAX_CLIENTS 4

/* LED */
#define PANEL_DEFAULT_BRIGHTNESS  50      /* percent */
#define PANEL_LED_PWM_HZ          5000
#define PANEL_LED_PWM_BITS        13      /* duty 0..8191 */
#define PANEL_LED_UPDATE_MS       20

/* Wi-Fi */
#define PANEL_WIFI_CONNECT_TIMEOUT_MS 15000   /* then fall back to setup mode */
#define PANEL_WIFI_MAX_RETRIES        5       /* before the first success     */
#define PANEL_WIFI_SCAN_MAX           20

/* Button */
#define PANEL_BUTTON_POLL_MS      10

/* OTA */
#define PANEL_OTA_CHUNK_SIZE      4096
#define PANEL_OTA_SELFTEST_MS     30000   /* new firmware must be healthy by then */
#define PANEL_RESTART_DELAY_MS    1500    /* let the HTTP reply reach the browser */

/* Web */
#define PANEL_FORM_BODY_MAX       512

#endif
