#include "wifi_manager.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app_config.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

static const char *TAG = "wifi";

#define BIT_CONNECTED       BIT0   /* station has an IP address        */
#define BIT_FAILED          BIT1   /* gave up before ever connecting   */
#define BIT_EVER_CONNECTED  BIT2   /* after this, always keep retrying */

static EventGroupHandle_t s_events;
static esp_netif_t *s_sta_netif;
static wifi_kind_t s_kind = WIFI_KIND_SETUP;
static bool s_had_credentials;
static int s_retries;
static char s_ip[16];
static char s_ssid[33];

static void on_wifi_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        if (s_kind == WIFI_KIND_STATION) esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        xEventGroupClearBits(s_events, BIT_CONNECTED);
        s_ip[0] = '\0';
        if (s_kind != WIFI_KIND_STATION) return;
        bool ever = xEventGroupGetBits(s_events) & BIT_EVER_CONNECTED;
        if (ever || s_retries < PANEL_WIFI_MAX_RETRIES) {
            s_retries++;
            ESP_LOGW(TAG, "disconnected, retry %d", s_retries);
            esp_wifi_connect();
        } else {
            xEventGroupSetBits(s_events, BIT_FAILED);
        }
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *e = data;
        esp_ip4addr_ntoa(&e->ip_info.ip, s_ip, sizeof s_ip);
        s_retries = 0;
        ESP_LOGI(TAG, "connected, IP %s", s_ip);
        xEventGroupSetBits(s_events, BIT_CONNECTED | BIT_EVER_CONNECTED);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_AP_STACONNECTED) {
        ESP_LOGI(TAG, "a phone/laptop joined the setup hotspot");
    }
}

static esp_err_t wifi_core_init(const char *hostname)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    s_events = xEventGroupCreate();
    if (s_events == NULL) return ESP_ERR_NO_MEM;

    s_sta_netif = esp_netif_create_default_wifi_sta();
    esp_netif_create_default_wifi_ap();
    esp_netif_set_hostname(s_sta_netif, hostname);       /* name in your router's list */

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM)); /* we keep creds in NVS */
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_wifi_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_wifi_event, NULL));
    return ESP_OK;
}

static bool start_station(const panel_settings_t *s)
{
    wifi_config_t wc = { 0 };
    memcpy(wc.sta.ssid, s->ssid, strlen(s->ssid));          /* fields are not C strings */
    memcpy(wc.sta.password, s->pass, strlen(s->pass));
    wc.sta.threshold.authmode = s->pass[0] ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;

    s_kind = WIFI_KIND_STATION;
    snprintf(s_ssid, sizeof s_ssid, "%s", s->ssid);
    ESP_LOGI(TAG, "joining '%s' ...", s->ssid);
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wc));
    ESP_ERROR_CHECK(esp_wifi_start());

    EventBits_t bits = xEventGroupWaitBits(s_events, BIT_CONNECTED | BIT_FAILED, pdFALSE,
                                           pdFALSE, pdMS_TO_TICKS(PANEL_WIFI_CONNECT_TIMEOUT_MS));
    return (bits & BIT_CONNECTED) != 0;
}

static void start_setup_hotspot(void)
{
    uint8_t mac[6];
    wifi_config_t ap = { 0 };

    s_kind = WIFI_KIND_SETUP;
    esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
    snprintf(s_ssid, sizeof s_ssid, "%s%02X%02X", PANEL_SETUP_AP_PREFIX, mac[4], mac[5]);
    memcpy(ap.ap.ssid, s_ssid, strlen(s_ssid));
    ap.ap.ssid_len = (uint8_t)strlen(s_ssid);
    ap.ap.channel = PANEL_SETUP_AP_CHANNEL;
    ap.ap.max_connection = PANEL_SETUP_AP_MAX_CLIENTS;
    ap.ap.authmode = WIFI_AUTH_OPEN;                  /* see README "Limits" */

    /* AP+STA: the hotspot runs while the station side can still scan networks */
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_LOGW(TAG, "SETUP MODE: join Wi-Fi '%s', then open http://192.168.4.1", s_ssid);
}

esp_err_t wifi_manager_start(const panel_settings_t *settings)
{
    esp_err_t err = wifi_core_init(settings->name);
    if (err != ESP_OK) return err;

    s_had_credentials = settings->ssid[0] != '\0';
    if (s_had_credentials) {
        if (start_station(settings)) return ESP_OK;
        ESP_LOGW(TAG, "could not join '%s'; falling back to setup mode", settings->ssid);
        s_kind = WIFI_KIND_SETUP;                     /* stops reconnect attempts */
        ESP_ERROR_CHECK(esp_wifi_stop());
    }
    start_setup_hotspot();
    return ESP_OK;
}

wifi_kind_t wifi_manager_kind(void)
{
    return s_kind;
}

void wifi_manager_status(wifi_status_t *out)
{
    memset(out, 0, sizeof *out);
    out->kind = s_kind;
    out->connected = (xEventGroupGetBits(s_events) & BIT_CONNECTED) != 0;
    snprintf(out->ip, sizeof out->ip, "%s", s_kind == WIFI_KIND_SETUP ? "192.168.4.1" : s_ip);
    snprintf(out->ssid, sizeof out->ssid, "%s", s_ssid);
    wifi_ap_record_t ap;
    if (out->connected && esp_wifi_sta_get_ap_info(&ap) == ESP_OK) out->rssi = ap.rssi;
}

int wifi_manager_scan(wifi_net_t *out, int max)
{
    uint16_t count = PANEL_WIFI_SCAN_MAX;
    wifi_ap_record_t *recs = calloc(count, sizeof *recs);
    if (recs == NULL) return 0;

    int n = 0;
    if (esp_wifi_scan_start(NULL, true) == ESP_OK &&
        esp_wifi_scan_get_ap_records(&count, recs) == ESP_OK) {
        for (uint16_t i = 0; i < count && n < max; i++) {
            if (recs[i].ssid[0] == '\0') continue;    /* hidden network */
            snprintf(out[n].ssid, sizeof out[n].ssid, "%s", (const char *)recs[i].ssid);
            out[n].rssi = recs[i].rssi;
            out[n].secure = recs[i].authmode != WIFI_AUTH_OPEN;
            n++;
        }
    }
    free(recs);
    return n;
}

bool wifi_manager_wait_healthy(uint32_t timeout_ms)
{
    if (s_kind == WIFI_KIND_SETUP) return !s_had_credentials;
    EventBits_t bits = xEventGroupWaitBits(s_events, BIT_CONNECTED, pdFALSE, pdFALSE,
                                           pdMS_TO_TICKS(timeout_ms));
    return (bits & BIT_CONNECTED) != 0;
}
