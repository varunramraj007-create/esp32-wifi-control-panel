/* validate.h - check every value that arrives from the web page or from flash
 * before the firmware uses it. Never trust input. */
#ifndef VALIDATE_H
#define VALIDATE_H

#include <stdbool.h>

#define SSID_MAX_LEN         32   /* 802.11 limit                         */
#define WIFI_PASS_MIN_LEN     8   /* WPA2 limit                           */
#define WIFI_PASS_MAX_LEN    63
#define DEVICE_NAME_MAX_LEN  24   /* becomes  http://<name>.local         */

/* 1..32 bytes, no control characters. */
bool validate_ssid(const char *ssid);

/* "" (open network) or 8..63 printable ASCII characters. */
bool validate_wifi_password(const char *pass);

/* 1..24 of a-z 0-9 '-', not starting or ending with '-' (a valid hostname). */
bool validate_device_name(const char *name);

/* "0".."100" (digits only) -> *out. Returns true on success. */
bool parse_percent(const char *text, int *out);

#endif
