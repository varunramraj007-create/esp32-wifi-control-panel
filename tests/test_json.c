#include "json_util.h"
#include "test_util.h"

int main(void)
{
    char out[32];
    CHECK_INT(json_escape("plain", out, sizeof out), 5);
    CHECK_STR(out, "plain");
    CHECK_INT(json_escape("my\"wifi\\", out, sizeof out), 10);
    CHECK_STR(out, "my\\\"wifi\\\\");
    CHECK_INT(json_escape("a\nb\x01", out, sizeof out), 14);
    CHECK_STR(out, "a\\u000ab\\u0001");
    CHECK_INT(json_escape("caf\xc3\xa9", out, sizeof out), 5);       /* UTF-8 kept */
    CHECK_INT(json_escape("", out, sizeof out), 0);
    CHECK_INT(json_escape(NULL, out, sizeof out), 0);

    char small[4];
    CHECK_INT(json_escape("abc", small, sizeof small), 3);             /* fits exactly */
    CHECK_INT(json_escape("abcd", small, sizeof small), -1);
    CHECK_STR(small, "");
    CHECK_INT(json_escape("a\"", small, sizeof small), 3);
    CHECK_INT(json_escape("ab\"", small, sizeof small), -1);           /* escape won't fit */
    CHECK_INT(json_escape("x", small, 0), -1);
    return TEST_REPORT("test_json");
}
