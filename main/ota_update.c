#include "ota_update.h"

#include <stdio.h>
#include <stdlib.h>

#include "app_config.h"
#include "esp_app_format.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "system_util.h"
#include "web_server.h"
#include "wifi_manager.h"

static const char *TAG = "ota";

#define OTA_MAX_RECV_TIMEOUTS 5

/* ---------- upload ---------- */

typedef struct {
    esp_ota_handle_t handle;
    bool             begun;
    size_t           received;
    const char      *error;          /* NULL = no error yet */
} ota_job_t;

static void write_chunk(ota_job_t *job, const esp_partition_t *target,
                        const uint8_t *data, size_t len)
{
    if (!job->begun) {
        if (data[0] != ESP_IMAGE_HEADER_MAGIC) {             /* 0xE9 */
            job->error = "not an ESP32 app image - upload build/wifi_panel.bin";
            return;
        }
        if (esp_ota_begin(target, OTA_WITH_SEQUENTIAL_WRITES, &job->handle) != ESP_OK) {
            job->error = "could not start the update";
            return;
        }
        job->begun = true;
    }
    if (esp_ota_write(job->handle, data, len) != ESP_OK) {
        job->error = "flash write failed";
        return;
    }
    job->received += len;
}

static void receive_image(httpd_req_t *req, const esp_partition_t *target, ota_job_t *job)
{
    uint8_t *buf = malloc(PANEL_OTA_CHUNK_SIZE);
    int timeouts = 0;

    if (buf == NULL) {
        job->error = "out of memory";
        return;
    }
    while (job->error == NULL && job->received < req->content_len) {
        size_t want = req->content_len - job->received;
        if (want > PANEL_OTA_CHUNK_SIZE) want = PANEL_OTA_CHUNK_SIZE;
        int n = httpd_req_recv(req, (char *)buf, want);
        if (n == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts <= OTA_MAX_RECV_TIMEOUTS) continue;
        if (n <= 0) {
            job->error = "upload interrupted";
            break;
        }
        write_chunk(job, target, buf, (size_t)n);
    }
    free(buf);
}

static void finish_image(const esp_partition_t *target, ota_job_t *job)
{
    if (job->error != NULL) {
        if (job->begun) esp_ota_abort(job->handle);
        return;
    }
    esp_err_t err = esp_ota_end(job->handle);                 /* checks the image */
    if (err == ESP_ERR_OTA_VALIDATE_FAILED) {
        job->error = "image failed verification (damaged, or built for another chip)";
    } else if (err != ESP_OK) {
        job->error = "could not finish the update";
    } else if (esp_ota_set_boot_partition(target) != ESP_OK) {
        job->error = "could not select the new firmware";
    }
}

esp_err_t ota_upload_handler(httpd_req_t *req)
{
    const esp_partition_t *target = esp_ota_get_next_update_partition(NULL);
    if (target == NULL) return web_reply_error(req, "500 Internal Server Error", "no OTA slot");
    if (req->content_len == 0) return web_reply_error(req, "400 Bad Request", "empty upload");
    if (req->content_len > target->size) {
        return web_reply_error(req, "413 Payload Too Large", "firmware is larger than the slot");
    }

    ESP_LOGI(TAG, "receiving %u bytes into %s", (unsigned)req->content_len, target->label);
    ota_job_t job = { 0 };
    receive_image(req, target, &job);
    finish_image(target, &job);
    if (job.error != NULL) {
        ESP_LOGE(TAG, "update failed: %s", job.error);
        return web_reply_error(req, "400 Bad Request", job.error);
    }

    char json[96];
    snprintf(json, sizeof json, "{\"ok\":true,\"partition\":\"%s\",\"bytes\":%u}",
             target->label, (unsigned)job.received);
    ESP_LOGI(TAG, "update written to %s; restarting into it on trial", target->label);
    restart_later(PANEL_RESTART_DELAY_MS);
    return web_reply_json(req, "200 OK", json);
}

/* ---------- trial boot / self-test ---------- */

const char *ota_running_state_str(void)
{
    esp_ota_img_states_t state;
    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) != ESP_OK) {
        return "usb-flashed";                 /* written over USB, never via OTA */
    }
    switch (state) {
    case ESP_OTA_IMG_VALID:          return "valid";
    case ESP_OTA_IMG_PENDING_VERIFY: return "pending-verify";
    case ESP_OTA_IMG_NEW:            return "new";
    case ESP_OTA_IMG_INVALID:        return "invalid";
    case ESP_OTA_IMG_ABORTED:        return "aborted";
    default:                         return "undefined";
    }
}

static void selftest_task(void *arg)
{
    (void)arg;
    ESP_LOGW(TAG, "NEW FIRMWARE ON TRIAL: self-test has %d s", PANEL_OTA_SELFTEST_MS / 1000);
    uint32_t start = uptime_ms();
    bool wifi_ok = wifi_manager_wait_healthy(PANEL_OTA_SELFTEST_MS);

    /* give the web server the rest of the time window to come up */
    while (!web_server_is_running() && uptime_ms() - start < PANEL_OTA_SELFTEST_MS) {
        vTaskDelay(pdMS_TO_TICKS(500));
    }
    bool web_ok = web_server_is_running();

    if (wifi_ok && web_ok) {
        esp_ota_mark_app_valid_cancel_rollback();
        ESP_LOGI(TAG, "self-test passed: firmware confirmed");
    } else {
        ESP_LOGE(TAG, "self-test FAILED (wifi=%d web=%d): rolling back", wifi_ok, web_ok);
        esp_ota_mark_app_invalid_rollback_and_reboot();   /* does not return on success */
    }
    vTaskDelete(NULL);
}

void ota_selftest_start(void)
{
    esp_ota_img_states_t state;
    const esp_partition_t *running = esp_ota_get_running_partition();
    if (esp_ota_get_state_partition(running, &state) != ESP_OK ||
        state != ESP_OTA_IMG_PENDING_VERIFY) {
        return;                                /* nothing to prove */
    }
    if (xTaskCreate(selftest_task, "selftest", 4096, NULL, 5, NULL) != pdPASS) {
        ESP_LOGE(TAG, "could not start self-test; rolling back");
        esp_ota_mark_app_invalid_rollback_and_reboot();
    }
}
