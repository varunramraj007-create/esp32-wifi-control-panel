#include "validate.h"
#include "test_util.h"

static void test_ssid(void)
{
    CHECK(validate_ssid("Home"));
    CHECK(validate_ssid("A"));
    CHECK(validate_ssid("12345678901234567890123456789012"));        /* 32 */
    CHECK(!validate_ssid("123456789012345678901234567890123"));      /* 33 */
    CHECK(!validate_ssid(""));
    CHECK(!validate_ssid(NULL));
    CHECK(!validate_ssid("bad\nname"));
    CHECK(validate_ssid("caf\xc3\xa9 wifi"));                         /* UTF-8 ok */
}

static void test_password(void)
{
    CHECK(validate_wifi_password(""));                                 /* open */
    CHECK(validate_wifi_password("12345678"));
    CHECK(!validate_wifi_password("1234567"));
    CHECK(validate_wifi_password("p@ss word with spaces!"));
    char max[64];
    memset(max, 'x', 63);
    max[63] = '\0';
    CHECK(validate_wifi_password(max));
    char over[65];
    memset(over, 'x', 64);
    over[64] = '\0';
    CHECK(!validate_wifi_password(over));
    CHECK(!validate_wifi_password("tab\there!"));
    CHECK(!validate_wifi_password("caf\xc3\xa9" "1234"));
    CHECK(!validate_wifi_password(NULL));
}

static void test_name(void)
{
    CHECK(validate_device_name("esp32-panel"));
    CHECK(validate_device_name("a"));
    CHECK(validate_device_name("kitchen2"));
    CHECK(validate_device_name("abcdefghijklmnopqrstuvwx"));          /* 24 */
    CHECK(!validate_device_name("abcdefghijklmnopqrstuvwxy"));        /* 25 */
    CHECK(!validate_device_name(""));
    CHECK(!validate_device_name("-start"));
    CHECK(!validate_device_name("end-"));
    CHECK(!validate_device_name("Upper"));
    CHECK(!validate_device_name("has space"));
    CHECK(!validate_device_name("dot.local"));
    CHECK(!validate_device_name("<script>"));
    CHECK(!validate_device_name(NULL));
}

static void test_percent(void)
{
    int v = -1;
    CHECK(parse_percent("0", &v));
    CHECK_INT(v, 0);
    CHECK(parse_percent("100", &v));
    CHECK_INT(v, 100);
    CHECK(parse_percent("042", &v));
    CHECK_INT(v, 42);
    v = 7;
    CHECK(!parse_percent("101", &v));
    CHECK_INT(v, 7);                                                   /* untouched */
    CHECK(!parse_percent("", &v));
    CHECK(!parse_percent("-1", &v));
    CHECK(!parse_percent("5%", &v));
    CHECK(!parse_percent("1000", &v));
    CHECK(!parse_percent(" 5", &v));
    CHECK(!parse_percent(NULL, &v));
    CHECK(!parse_percent("5", NULL));
}

int main(void)
{
    test_ssid();
    test_password();
    test_name();
    test_percent();
    return TEST_REPORT("test_validate");
}
