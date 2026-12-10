#include "form.h"

#include <string.h>

static int hex_value(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

int form_url_decode(const char *src, size_t src_len, char *dst, size_t dst_size)
{
    size_t out = 0;

    if (dst == NULL || dst_size == 0) return FORM_ERR_TOO_LONG;
    for (size_t i = 0; i < src_len; i++) {
        char c = src[i];
        if (c == '+') {
            c = ' ';
        } else if (c == '%') {
            if (i + 2 >= src_len) return FORM_ERR_BAD_ENCODING;   /* needs 2 hex digits */
            int hi = hex_value(src[i + 1]);
            int lo = hex_value(src[i + 2]);
            if (hi < 0 || lo < 0) return FORM_ERR_BAD_ENCODING;
            c = (char)((hi << 4) | lo);
            if (c == '\0') return FORM_ERR_BAD_ENCODING;   /* would cut the C string */
            i += 2;
        }
        if (out + 1 >= dst_size) return FORM_ERR_TOO_LONG;
        dst[out++] = c;
    }
    dst[out] = '\0';
    return (int)out;
}

int form_get_field(const char *body, size_t body_len, const char *key,
                   char *out, size_t out_size)
{
    size_t key_len = strlen(key);
    size_t pos = 0;

    if (body == NULL || key_len == 0) return FORM_ERR_NOT_FOUND;
    while (pos < body_len) {
        const char *pair = body + pos;
        const char *amp = memchr(pair, '&', body_len - pos);
        size_t pair_len = amp ? (size_t)(amp - pair) : body_len - pos;

        if (pair_len >= key_len && memcmp(pair, key, key_len) == 0) {
            if (pair_len == key_len) {                    /* bare "key" */
                return form_url_decode(pair, 0, out, out_size);
            }
            if (pair[key_len] == '=') {
                return form_url_decode(pair + key_len + 1, pair_len - key_len - 1,
                                       out, out_size);
            }
        }
        pos += pair_len + 1;
    }
    return FORM_ERR_NOT_FOUND;
}
