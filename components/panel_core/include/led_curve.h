/* led_curve.h - what the LED should show at any moment, as pure maths.
 * The firmware calls led_level_at() every 20 ms and turns the result into a
 * PWM duty with led_percent_to_duty(). */
#ifndef LED_CURVE_H
#define LED_CURVE_H

#include <stdbool.h>
#include <stdint.h>

#define LED_BLINK_HALF_MS      500u   /* blink: 0.5 s on, 0.5 s off       */
#define LED_BREATHE_PERIOD_MS 2000u   /* breathe: dim -> bright -> dim    */

typedef enum {
    LED_MODE_OFF = 0,
    LED_MODE_ON,
    LED_MODE_BLINK,
    LED_MODE_BREATHE,
    LED_MODE_COUNT,
} led_mode_t;

const char *led_mode_name(led_mode_t mode);            /* "off", "on", ...  */
bool led_mode_parse(const char *name, led_mode_t *out);

/* Brightness (0..100 %) the LED should have at time t_ms. */
int led_level_at(led_mode_t mode, int brightness_pct, uint32_t t_ms);

/* Percent -> PWM duty for a timer with `bits` resolution. Squared, because the
 * eye is far more sensitive to changes at low brightness ("gamma"). */
uint32_t led_percent_to_duty(int percent, unsigned bits);

#endif
