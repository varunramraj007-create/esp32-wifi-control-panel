/* led_control.h - drive the on-board LED with PWM (LEDC peripheral).
 * A small task redraws the LED every 20 ms from the current mode/brightness. */
#ifndef LED_CONTROL_H
#define LED_CONTROL_H

#include "esp_err.h"
#include "led_curve.h"

esp_err_t led_control_start(led_mode_t mode, int brightness);
void      led_control_set(led_mode_t mode, int brightness);
void      led_control_get(led_mode_t *mode, int *brightness);
void      led_control_toggle(void);   /* off <-> the last mode that was lit */

#endif
