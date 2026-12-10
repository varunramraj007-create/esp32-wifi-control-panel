/* form.h - read fields from an HTML form body ("ssid=My+Wifi&pass=abc%21").
 * Browsers send forms as application/x-www-form-urlencoded:
 *   pairs are separated by '&', '+' means space, "%21" is the byte 0x21. */
#ifndef FORM_H
#define FORM_H

#include <stddef.h>

#define FORM_ERR_NOT_FOUND     (-1)  /* key is not in the body                 */
#define FORM_ERR_TOO_LONG      (-2)  /* value does not fit in the output buffer */
#define FORM_ERR_BAD_ENCODING  (-3)  /* broken "%xx" escape or an embedded NUL  */

/* Decode src_len bytes of src into dst (always NUL-terminated on success).
 * Returns the decoded length, or a FORM_ERR_* code. */
int form_url_decode(const char *src, size_t src_len, char *dst, size_t dst_size);

/* Find `key` in the form body and decode its value into out.
 * Returns the value length (0 for "key=" or a bare "key"), or a FORM_ERR_* code. */
int form_get_field(const char *body, size_t body_len, const char *key,
                   char *out, size_t out_size);

#endif
