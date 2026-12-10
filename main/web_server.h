/* web_server.h - the HTTP server: web page + small JSON API.
 *
 *   GET  /             control page (setup page while in setup mode)
 *   GET  /api/status   device status as JSON
 *   POST /api/led      mode=breathe&brightness=40[&save=1]
 *   POST /api/name     name=kitchen
 *   GET  /api/scan     nearby Wi-Fi networks
 *   POST /api/wifi     ssid=...&pass=...   (saves and restarts)
 *   POST /api/forget   forget Wi-Fi and restart into setup mode
 *   POST /api/reboot
 *   POST /api/ota      raw firmware .bin as the request body
 *
 * Every POST must carry the header "X-Panel: 1" (our page adds it). A random
 * web site you visit cannot add custom headers to requests sent to your board,
 * so this blocks "cross-site request forgery". */
#ifndef WEB_SERVER_H
#define WEB_SERVER_H

#include <stdbool.h>

#include "esp_err.h"
#include "esp_http_server.h"

esp_err_t web_server_start(void);
bool      web_server_is_running(void);

/* JSON replies shared with ota_update.c. `status` is e.g. "200 OK". */
esp_err_t web_reply_json(httpd_req_t *req, const char *status, const char *json);
esp_err_t web_reply_error(httpd_req_t *req, const char *status, const char *message);

#endif
