/* ota_update.h - firmware updates over Wi-Fi, with automatic rollback.
 *
 * Upload: the browser POSTs the new .bin; it is written into the OTA slot that
 * is NOT running, checked, and marked as the next boot. Then the board restarts.
 *
 * Trial boot: the bootloader starts the new firmware in "pending verify" state.
 * ota_selftest_start() checks Wi-Fi and the web server within 30 s. Healthy ->
 * confirm. Not healthy (or a crash/reset first) -> the bootloader goes back to
 * the previous firmware. */
#ifndef OTA_UPDATE_H
#define OTA_UPDATE_H

#include "esp_err.h"
#include "esp_http_server.h"

esp_err_t   ota_upload_handler(httpd_req_t *req);
void        ota_selftest_start(void);
const char *ota_running_state_str(void);   /* "valid", "pending-verify", ... */

#endif
