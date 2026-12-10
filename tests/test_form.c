#include "form.h"
#include "test_util.h"

static int get(const char *body, const char *key, char *out, size_t size)
{
    return form_get_field(body, strlen(body), key, out, size);
}

static void test_decode(void)
{
    char out[32];
    CHECK_INT(form_url_decode("My+Wifi", 7, out, sizeof out), 7);
    CHECK_STR(out, "My Wifi");
    CHECK_INT(form_url_decode("a%21b%2Bc", 9, out, sizeof out), 5);
    CHECK_STR(out, "a!b+c");
    CHECK_INT(form_url_decode("%e2%82%ac", 9, out, sizeof out), 3);   /* UTF-8 euro */
    CHECK_STR(out, "\xe2\x82\xac");
    CHECK_INT(form_url_decode("", 0, out, sizeof out), 0);
    CHECK_STR(out, "");
}

static void test_decode_errors(void)
{
    char out[4];
    CHECK_INT(form_url_decode("%4", 2, out, sizeof out), FORM_ERR_BAD_ENCODING);
    CHECK_INT(form_url_decode("%", 1, out, sizeof out), FORM_ERR_BAD_ENCODING);
    CHECK_INT(form_url_decode("%zz", 3, out, sizeof out), FORM_ERR_BAD_ENCODING);
    CHECK_INT(form_url_decode("a%00b", 5, out, sizeof out), FORM_ERR_BAD_ENCODING);
    CHECK_INT(form_url_decode("abc", 3, out, sizeof out), 3);         /* fits exactly */
    CHECK_INT(form_url_decode("abcd", 4, out, sizeof out), FORM_ERR_TOO_LONG);
    CHECK_INT(form_url_decode("a", 1, out, 0), FORM_ERR_TOO_LONG);
}

static void test_fields(void)
{
    char out[40];
    const char *body = "ssid=Home+Net&pass=p%40ss+word&save=1&empty=&bare";
    CHECK_INT(get(body, "ssid", out, sizeof out), 8);
    CHECK_STR(out, "Home Net");
    CHECK_INT(get(body, "pass", out, sizeof out), 9);
    CHECK_STR(out, "p@ss word");
    CHECK_INT(get(body, "save", out, sizeof out), 1);
    CHECK_STR(out, "1");
    CHECK_INT(get(body, "empty", out, sizeof out), 0);
    CHECK_INT(get(body, "bare", out, sizeof out), 0);
    CHECK_INT(get(body, "missing", out, sizeof out), FORM_ERR_NOT_FOUND);
    CHECK_INT(get(body, "", out, sizeof out), FORM_ERR_NOT_FOUND);
}

static void test_field_prefixes(void)
{
    char out[16];
    /* "pass" must not match "password=..." and vice versa */
    CHECK_INT(get("password=x&pass=y", "pass", out, sizeof out), 1);
    CHECK_STR(out, "y");
    CHECK_INT(get("pass=y", "password", out, sizeof out), FORM_ERR_NOT_FOUND);
    CHECK_INT(get("a=1&&b=2", "b", out, sizeof out), 1);               /* empty pair */
    CHECK_STR(out, "2");
    /* body_len limits the search: "b" lies past the end */
    CHECK_INT(form_get_field("a=1&b=2", 3, "b", out, sizeof out), FORM_ERR_NOT_FOUND);
    CHECK_INT(get("name=waytoolongforthisbuffer", "name", out, sizeof out), FORM_ERR_TOO_LONG);
}

int main(void)
{
    test_decode();
    test_decode_errors();
    test_fields();
    test_field_prefixes();
    return TEST_REPORT("test_form");
}
