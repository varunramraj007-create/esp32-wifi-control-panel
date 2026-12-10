#include "system_util.h"

#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"

static const char *TAG = "system";

static void restart_cb(void *arg)
{
    (void)arg;
    ESP_LOGW(TAG, "restarting now");
    esp_restart();
}

void restart_later(uint32_t delay_ms)
{
    static esp_timer_handle_t timer;
    const esp_timer_create_args_t args = { .callback = restart_cb, .name = "restart" };

    if (timer == NULL && esp_timer_create(&args, &timer) != ESP_OK) {
        esp_restart();                         /* no timer: restart right away */
    }
    esp_timer_stop(timer);                     /* fine if it was not running */
    ESP_ERROR_CHECK(esp_timer_start_once(timer, (uint64_t)delay_ms * 1000u));
    ESP_LOGW(TAG, "restart in %u ms", (unsigned)delay_ms);
}

const char *reset_reason_str(void)
{
    switch (esp_reset_reason()) {
    case ESP_RST_POWERON:  return "power-on";
    case ESP_RST_EXT:      return "reset-pin";
    case ESP_RST_SW:       return "software";
    case ESP_RST_PANIC:    return "panic";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:      return "watchdog";
    case ESP_RST_BROWNOUT: return "brownout";
    case ESP_RST_DEEPSLEEP:return "deep-sleep";
    default:               return "other";
    }
}

uint32_t uptime_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}
