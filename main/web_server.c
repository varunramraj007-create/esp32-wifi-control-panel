#include "web_server.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app_config.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "form.h"
#include "json_util.h"
#include "led_control.h"
#include "mdns_service.h"
#include "ota_update.h"
#include "settings.h"
#include "system_util.h"
#include "validate.h"
#include "wifi_manager.h"

static const char *TAG = "web";

/* Pages baked into the firmware by EMBED_TXTFILES (main/CMakeLists.txt) */
extern const char index_html_start[] asm("_binary_index_html_start");
extern const char index_html_end[]   asm("_binary_index_html_end");
extern const char setup_html_start[] asm("_binary_setup_html_start");
extern const char setup_html_end[]   asm("_binary_setup_html_end");

#define BAD_REQUEST "400 Bad Request"
#define FORBIDDEN   "403 Forbidden"
#define SERVER_ERR  "500 Internal Server Error"

#define FORM_MAX_RECV_TIMEOUTS 3

static httpd_handle_t s_server;

/* ---------- shared helpers ---------- */

esp_err_t web_reply_json(httpd_req_t *req, const char *status, const char *json)
{
    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_sendstr(req, json);
}

esp_err_t web_reply_error(httpd_req_t *req, const char *status, const char *message)
{
    char safe[160];
    char json[200];
    if (json_escape(message, safe, sizeof safe) < 0) strcpy(safe, "error");
    snprintf(json, sizeof json, "{\"ok\":false,\"error\":\"%s\"}", safe);
    return web_reply_json(req, status, json);
}

static bool has_panel_header(httpd_req_t *req)
{
    return httpd_req_get_hdr_value_len(req, "X-Panel") > 0;
}

/* Read a small form body into buf. Returns its length or -1. */
static int read_form(httpd_req_t *req, char *buf, size_t size)
{
    size_t got = 0;
    int timeouts = 0;
    if (req->content_len >= size) return -1;
    while (got < req->content_len) {
        int n = httpd_req_recv(req, buf + got, req->content_len - got);
        if (n == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts <= FORM_MAX_RECV_TIMEOUTS) continue;
        if (n <= 0) return -1;
        got += (size_t)n;
    }
    buf[got] = '\0';
    return (int)got;
}

/* Common start of every POST handler: CSRF header + read body. */
static bool begin_post(httpd_req_t *req, char *body, size_t size, int *len)
{
    if (!has_panel_header(req)) {
        web_reply_error(req, FORBIDDEN, "missing X-Panel header");
        return false;
    }
    *len = read_form(req, body, size);
    if (*len < 0) {
        web_reply_error(req, BAD_REQUEST, "body too large or interrupted");
        return false;
    }
    return true;
}

/* ---------- pages ---------- */

static esp_err_t page_handler(httpd_req_t *req)
{
    bool setup = wifi_manager_kind() == WIFI_KIND_SETUP;
    const char *start = setup ? setup_html_start : index_html_start;
    const char *end = setup ? setup_html_end : index_html_end;
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    return httpd_resp_send(req, start, end - start - 1);   /* -1: skip the added NUL */
}

/* ---------- status ---------- */

static esp_err_t status_handler(httpd_req_t *req)
{
    panel_settings_t s;
    wifi_status_t w;
    led_mode_t mode;
    int brightness;
    char name[48], ssid[100];
    char *json = malloc(768);

    if (json == NULL) return web_reply_error(req, SERVER_ERR, "out of memory");
    settings_snapshot(&s);
    wifi_manager_status(&w);
    led_control_get(&mode, &brightness);
    json_escape(s.name, name, sizeof name);
    json_escape(w.ssid, ssid, sizeof ssid);
    const esp_app_desc_t *app = esp_app_get_description();

    snprintf(json, 768,
             "{\"ok\":true,\"name\":\"%s\",\"version\":\"%s\",\"idf\":\"%s\","
             "\"partition\":\"%s\",\"ota_state\":\"%s\",\"uptime_s\":%u,"
             "\"heap_free\":%u,\"heap_min\":%u,\"reset_reason\":\"%s\","
             "\"wifi\":{\"mode\":\"%s\",\"ssid\":\"%s\",\"ip\":\"%s\",\"rssi\":%d},"
             "\"led\":{\"mode\":\"%s\",\"brightness\":%d}}",
             name, app->version, app->idf_ver, esp_ota_get_running_partition()->label,
             ota_running_state_str(), (unsigned)(uptime_ms() / 1000u),
             (unsigned)esp_get_free_heap_size(), (unsigned)esp_get_minimum_free_heap_size(),
             reset_reason_str(), w.kind == WIFI_KIND_SETUP ? "setup" : "station",
             ssid, w.ip, w.rssi, led_mode_name(mode), brightness);
    esp_err_t err = web_reply_json(req, "200 OK", json);
    free(json);
    return err;
}

/* ---------- LED ---------- */

static esp_err_t led_handler(httpd_req_t *req)
{
    char body[PANEL_FORM_BODY_MAX], value[16];
    int len;
    if (!begin_post(req, body, sizeof body, &len)) return ESP_OK;

    led_mode_t mode;
    int brightness;
    led_control_get(&mode, &brightness);
    int r = form_get_field(body, len, "mode", value, sizeof value);
    if (r != FORM_ERR_NOT_FOUND && (r < 0 || !led_mode_parse(value, &mode))) {
        return web_reply_error(req, BAD_REQUEST, "mode must be off, on, blink or breathe");
    }
    r = form_get_field(body, len, "brightness", value, sizeof value);
    if (r != FORM_ERR_NOT_FOUND && (r < 0 || !parse_percent(value, &brightness))) {
        return web_reply_error(req, BAD_REQUEST, "brightness must be 0-100");
    }
    led_control_set(mode, brightness);

    bool save = form_get_field(body, len, "save", value, sizeof value) >= 0 &&
                strcmp(value, "1") == 0;
    if (save && settings_save_led(mode, brightness) != ESP_OK) {
        return web_reply_error(req, SERVER_ERR, "could not save");
    }
    char json[96];
    snprintf(json, sizeof json, "{\"ok\":true,\"mode\":\"%s\",\"brightness\":%d,\"saved\":%s}",
             led_mode_name(mode), brightness, save ? "true" : "false");
    return web_reply_json(req, "200 OK", json);
}

/* ---------- device name ---------- */

static esp_err_t name_handler(httpd_req_t *req)
{
    char body[PANEL_FORM_BODY_MAX], name[DEVICE_NAME_MAX_LEN + 1];
    int len;
    if (!begin_post(req, body, sizeof body, &len)) return ESP_OK;

    if (form_get_field(body, len, "name", name, sizeof name) < 0 ||
        !validate_device_name(name)) {
        return web_reply_error(req, BAD_REQUEST,
                               "name: 1-24 of a-z, 0-9 and '-', not starting/ending with '-'");
    }
    if (settings_save_name(name) != ESP_OK) return web_reply_error(req, SERVER_ERR, "could not save");
    if (wifi_manager_kind() == WIFI_KIND_STATION) mdns_service_rename(name);

    char json[80];
    snprintf(json, sizeof json, "{\"ok\":true,\"name\":\"%s\"}", name); /* validated: no escaping */
    return web_reply_json(req, "200 OK", json);
}

/* ---------- Wi-Fi ---------- */

static esp_err_t scan_handler(httpd_req_t *req)
{
    const size_t cap = 4096;
    wifi_net_t *nets = calloc(PANEL_WIFI_SCAN_MAX, sizeof *nets);
    char *json = malloc(cap);
    if (nets == NULL || json == NULL) {
        free(nets);
        free(json);
        return web_reply_error(req, SERVER_ERR, "out of memory");
    }

    int n = wifi_manager_scan(nets, PANEL_WIFI_SCAN_MAX);
    size_t used = (size_t)snprintf(json, cap, "{\"ok\":true,\"networks\":[");
    for (int i = 0; i < n && used < cap - 128; i++) {
        char ssid[200];
        if (json_escape(nets[i].ssid, ssid, sizeof ssid) < 0) continue;
        used += (size_t)snprintf(json + used, cap - used,
                                 "%s{\"ssid\":\"%s\",\"rssi\":%d,\"secure\":%s}",
                                 i ? "," : "", ssid, nets[i].rssi,
                                 nets[i].secure ? "true" : "false");
    }
    snprintf(json + used, cap - used, "]}");
    esp_err_t err = web_reply_json(req, "200 OK", json);
    free(nets);
    free(json);
    return err;
}

static esp_err_t wifi_handler(httpd_req_t *req)
{
    char body[PANEL_FORM_BODY_MAX];
    char ssid[SSID_MAX_LEN + 1], pass[WIFI_PASS_MAX_LEN + 1] = "";
    int len;
    if (!begin_post(req, body, sizeof body, &len)) return ESP_OK;

    if (form_get_field(body, len, "ssid", ssid, sizeof ssid) < 0 || !validate_ssid(ssid)) {
        return web_reply_error(req, BAD_REQUEST, "Wi-Fi name must be 1-32 characters");
    }
    int plen = form_get_field(body, len, "pass", pass, sizeof pass);
    if (plen == FORM_ERR_NOT_FOUND) pass[0] = '\0';
    if ((plen < 0 && plen != FORM_ERR_NOT_FOUND) || !validate_wifi_password(pass)) {
        return web_reply_error(req, BAD_REQUEST, "password must be empty or 8-63 characters");
    }
    if (settings_save_wifi(ssid, pass) != ESP_OK) return web_reply_error(req, SERVER_ERR, "could not save");

    ESP_LOGI(TAG, "Wi-Fi saved ('%s'); restarting to join it", ssid);
    restart_later(PANEL_RESTART_DELAY_MS);
    return web_reply_json(req, "200 OK", "{\"ok\":true,\"restarting\":true}");
}

static esp_err_t forget_handler(httpd_req_t *req)
{
    char body[PANEL_FORM_BODY_MAX];
    int len;
    if (!begin_post(req, body, sizeof body, &len)) return ESP_OK;
    if (settings_forget_wifi() != ESP_OK) return web_reply_error(req, SERVER_ERR, "could not erase");
    restart_later(PANEL_RESTART_DELAY_MS);
    return web_reply_json(req, "200 OK", "{\"ok\":true,\"restarting\":true}");
}

static esp_err_t reboot_handler(httpd_req_t *req)
{
    char body[PANEL_FORM_BODY_MAX];
    int len;
    if (!begin_post(req, body, sizeof body, &len)) return ESP_OK;
    restart_later(PANEL_RESTART_DELAY_MS);
    return web_reply_json(req, "200 OK", "{\"ok\":true,\"restarting\":true}");
}

static esp_err_t ota_handler(httpd_req_t *req)
{
    if (!has_panel_header(req)) return web_reply_error(req, FORBIDDEN, "missing X-Panel header");
    return ota_upload_handler(req);
}

/* ---------- start ---------- */

static const httpd_uri_t ROUTES[] = {
    { .uri = "/",           .method = HTTP_GET,  .handler = page_handler   },
    { .uri = "/api/status", .method = HTTP_GET,  .handler = status_handler },
    { .uri = "/api/scan",   .method = HTTP_GET,  .handler = scan_handler   },
    { .uri = "/api/led",    .method = HTTP_POST, .handler = led_handler    },
    { .uri = "/api/name",   .method = HTTP_POST, .handler = name_handler   },
    { .uri = "/api/wifi",   .method = HTTP_POST, .handler = wifi_handler   },
    { .uri = "/api/forget", .method = HTTP_POST, .handler = forget_handler },
    { .uri = "/api/reboot", .method = HTTP_POST, .handler = reboot_handler },
    { .uri = "/api/ota",    .method = HTTP_POST, .handler = ota_handler    },
};

esp_err_t web_server_start(void)
{
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.max_uri_handlers = sizeof ROUTES / sizeof ROUTES[0] + 2;
    cfg.stack_size = 8192;              /* scan + JSON building need room */
    cfg.lru_purge_enable = true;        /* drop idle browser sockets when full */
    cfg.recv_wait_timeout = 10;         /* seconds; slow Wi-Fi during uploads */

    esp_err_t err = httpd_start(&s_server, &cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "could not start: %s", esp_err_to_name(err));
        return err;
    }
    for (size_t i = 0; i < sizeof ROUTES / sizeof ROUTES[0]; i++) {
        httpd_register_uri_handler(s_server, &ROUTES[i]);
    }
    ESP_LOGI(TAG, "web server running on port %d", cfg.server_port);
    return ESP_OK;
}

bool web_server_is_running(void)
{
    return s_server != NULL;
}
