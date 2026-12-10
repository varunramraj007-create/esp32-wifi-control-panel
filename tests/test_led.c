#include "led_curve.h"
#include "test_util.h"

static void test_names(void)
{
    led_mode_t m = LED_MODE_OFF;
    CHECK_STR(led_mode_name(LED_MODE_BREATHE), "breathe");
    CHECK_STR(led_mode_name((led_mode_t)99), "off");
    CHECK(led_mode_parse("blink", &m));
    CHECK_INT(m, LED_MODE_BLINK);
    for (int i = 0; i < LED_MODE_COUNT; i++) {          /* name <-> mode round trip */
        CHECK(led_mode_parse(led_mode_name((led_mode_t)i), &m));
        CHECK_INT(m, i);
    }
    m = LED_MODE_ON;
    CHECK(!led_mode_parse("disco", &m));
    CHECK(!led_mode_parse("BLINK", &m));
    CHECK(!led_mode_parse(NULL, &m));
    CHECK_INT(m, LED_MODE_ON);
}

static void test_levels(void)
{
    CHECK_INT(led_level_at(LED_MODE_OFF, 80, 123), 0);
    CHECK_INT(led_level_at(LED_MODE_ON, 80, 123), 80);
    CHECK_INT(led_level_at(LED_MODE_ON, 150, 0), 100);    /* clamped */
    CHECK_INT(led_level_at(LED_MODE_ON, -5, 0), 0);
    CHECK_INT(led_level_at(LED_MODE_BLINK, 60, 0), 60);
    CHECK_INT(led_level_at(LED_MODE_BLINK, 60, 499), 60);
    CHECK_INT(led_level_at(LED_MODE_BLINK, 60, 500), 0);
    CHECK_INT(led_level_at(LED_MODE_BLINK, 60, 1000), 60);
    CHECK_INT(led_level_at(LED_MODE_BREATHE, 100, 0), 0);
    CHECK_INT(led_level_at(LED_MODE_BREATHE, 100, 500), 50);
    CHECK_INT(led_level_at(LED_MODE_BREATHE, 100, 1000), 100);
    CHECK_INT(led_level_at(LED_MODE_BREATHE, 100, 1500), 50);
    CHECK_INT(led_level_at(LED_MODE_BREATHE, 100, 2000), 0);
    CHECK_INT(led_level_at(LED_MODE_BREATHE, 40, 1000), 40);
    CHECK_INT(led_level_at((led_mode_t)42, 100, 0), 0);
}

static void test_duty(void)
{
    CHECK_INT(led_percent_to_duty(0, 13), 0);
    CHECK_INT(led_percent_to_duty(100, 13), 8191);
    CHECK_INT(led_percent_to_duty(50, 13), 2047);         /* 8191 * 0.25 */
    CHECK_INT(led_percent_to_duty(10, 13), 81);
    CHECK_INT(led_percent_to_duty(200, 13), 8191);
    CHECK_INT(led_percent_to_duty(50, 0), 0);
    CHECK_INT(led_percent_to_duty(50, 21), 0);
    uint32_t prev = 0;                                     /* never decreases */
    int monotonic = 1;
    for (int p = 0; p <= 100; p++) {
        uint32_t d = led_percent_to_duty(p, 13);
        if (d < prev) monotonic = 0;
        prev = d;
    }
    CHECK(monotonic);
}

int main(void)
{
    test_names();
    test_levels();
    test_duty();
    return TEST_REPORT("test_led");
}
