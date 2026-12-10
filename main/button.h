/* button.h - the on-board BOOT button (GPIO0).
 *   short press  -> LED on/off
 *   hold 5 s     -> forget Wi-Fi and restart into setup mode */
#ifndef BUTTON_H
#define BUTTON_H

#include "esp_err.h"

esp_err_t button_start(void);

#endif
