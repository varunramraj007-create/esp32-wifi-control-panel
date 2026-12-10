#include "validate.h"

#include <stddef.h>
#include <string.h>

bool validate_ssid(const char *ssid)
{
    if (ssid == NULL) return false;
    size_t len = strlen(ssid);
    if (len == 0 || len > SSID_MAX_LEN) return false;
    for (size_t i = 0; i < len; i++) {
        if ((unsigned char)ssid[i] < 0x20 || ssid[i] == 0x7F) return false;
    }
    return true;
}

bool validate_wifi_password(const char *pass)
{
    if (pass == NULL) return false;
    size_t len = strlen(pass);
    if (len == 0) return true;                               /* open network */
    if (len < WIFI_PASS_MIN_LEN || len > WIFI_PASS_MAX_LEN) return false;
    for (size_t i = 0; i < len; i++) {
        if (pass[i] < 0x20 || pass[i] > 0x7E) return false;  /* printable ASCII */
    }
    return true;
}

bool validate_device_name(const char *name)
{
    if (name == NULL) return false;
    size_t len = strlen(name);
    if (len == 0 || len > DEVICE_NAME_MAX_LEN) return false;
    if (name[0] == '-' || name[len - 1] == '-') return false;
    for (size_t i = 0; i < len; i++) {
        char c = name[i];
        bool ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-';
        if (!ok) return false;
    }
    return true;
}

bool parse_percent(const char *text, int *out)
{
    if (text == NULL || out == NULL) return false;
    size_t len = strlen(text);
    if (len == 0 || len > 3) return false;
    int value = 0;
    for (size_t i = 0; i < len; i++) {
        if (text[i] < '0' || text[i] > '9') return false;
        value = value * 10 + (text[i] - '0');
    }
    if (value > 100) return false;
    *out = value;
    return true;
}
