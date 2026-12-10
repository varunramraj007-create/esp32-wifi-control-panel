#include "json_util.h"

#include <stdio.h>

int json_escape(const char *in, char *out, size_t out_size)
{
    size_t o = 0;

    if (out == NULL || out_size == 0) return -1;
    for (const unsigned char *p = (const unsigned char *)in; p && *p; p++) {
        char esc[7];
        size_t n;
        if (*p == '"' || *p == '\\') {
            esc[0] = '\\';
            esc[1] = (char)*p;
            n = 2;
        } else if (*p < 0x20) {                       /* control characters */
            n = (size_t)snprintf(esc, sizeof esc, "\\u%04x", *p);
        } else {
            esc[0] = (char)*p;                        /* UTF-8 bytes pass through */
            n = 1;
        }
        if (o + n >= out_size) {
            out[0] = '\0';
            return -1;
        }
        for (size_t k = 0; k < n; k++) out[o++] = esc[k];
    }
    out[o] = '\0';
    return (int)o;
}
