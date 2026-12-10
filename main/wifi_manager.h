/* wifi_manager.h - join the saved home Wi-Fi, or open a setup hotspot.
 *
 *   saved network + it connects  -> STATION mode  (normal use)
 *   no saved network, or it fails -> SETUP mode   (hotspot "ESP32-Setup-XXXX",
 *                                                  page at http://192.168.4.1) */
#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "settings.h"

typedef enum {
    WIFI_KIND_STATION = 0,
    WIFI_KIND_SETUP,
} wifi_kind_t;

typedef struct {
    wifi_kind_t kind;
    bool        connected;      /* station: has an IP address  */
    char        ip[16];
    char        ssid[33];       /* station: home network; setup: our hotspot */
    int         rssi;           /* station signal, dBm (0 if unknown) */
} wifi_status_t;

typedef struct {
    char ssid[33];
    int  rssi;
    bool secure;
} wifi_net_t;

esp_err_t   wifi_manager_start(const panel_settings_t *settings);
wifi_kind_t wifi_manager_kind(void);
void        wifi_manager_status(wifi_status_t *out);

/* Scan nearby networks (blocks ~2 s). Returns how many were written to out. */
int wifi_manager_scan(wifi_net_t *out, int max);

/* For the OTA self-test: true once the device works as it should
 * (station connected; or setup mode on a device that has no saved network). */
bool wifi_manager_wait_healthy(uint32_t timeout_ms);

#endif
