#include "led_curve.h"

#include <stddef.h>
#include <string.h>

static const char *const MODE_NAMES[LED_MODE_COUNT] = { "off", "on", "blink", "breathe" };

const char *led_mode_name(led_mode_t mode)
{
    return ((unsigned)mode < LED_MODE_COUNT) ? MODE_NAMES[mode] : "off";
}

bool led_mode_parse(const char *name, led_mode_t *out)
{
    if (name == NULL || out == NULL) return false;
    for (unsigned i = 0; i < LED_MODE_COUNT; i++) {
        if (strcmp(name, MODE_NAMES[i]) == 0) {
            *out = (led_mode_t)i;
            return true;
        }
    }
    return false;
}

static int clamp_percent(int p)
{
    return p < 0 ? 0 : (p > 100 ? 100 : p);
}

int led_level_at(led_mode_t mode, int brightness_pct, uint32_t t_ms)
{
    int b = clamp_percent(brightness_pct);
    switch (mode) {
    case LED_MODE_ON:
        return b;
    case LED_MODE_BLINK:
        return ((t_ms / LED_BLINK_HALF_MS) % 2u == 0u) ? b : 0;
    case LED_MODE_BREATHE: {
        uint32_t half = LED_BREATHE_PERIOD_MS / 2u;
        uint32_t phase = t_ms % LED_BREATHE_PERIOD_MS;
        uint32_t tri = (phase < half) ? phase : LED_BREATHE_PERIOD_MS - phase; /* 0..half */
        return (int)(((uint32_t)b * tri) / half);
    }
    case LED_MODE_OFF:
    default:
        return 0;
    }
}

uint32_t led_percent_to_duty(int percent, unsigned bits)
{
    if (bits == 0 || bits > 20) return 0;
    uint64_t max = (1u << bits) - 1u;
    uint64_t p = (uint64_t)clamp_percent(percent);
    return (uint32_t)((max * p * p) / 10000u);
}
