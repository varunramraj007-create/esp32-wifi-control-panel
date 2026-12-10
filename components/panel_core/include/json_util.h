/* json_util.h - make text safe to put inside a JSON string.
 * Wi-Fi names come from the air and the device name comes from a web form,
 * so a name like  my"wifi  must become  my\"wifi  or the JSON breaks. */
#ifndef JSON_UTIL_H
#define JSON_UTIL_H

#include <stddef.h>

/* Escape `in` into out (NUL-terminated). Returns the output length,
 * or -1 if it does not fit (out is then set to ""). */
int json_escape(const char *in, char *out, size_t out_size);

#endif
