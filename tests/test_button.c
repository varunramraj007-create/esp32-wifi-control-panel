#include "button_fsm.h"
#include "test_util.h"

/* Feed the same raw reading every 10 ms from `from` until `to` (exclusive),
 * counting the events produced. */
typedef struct { int shorts, longs; } counts_t;

static counts_t feed(btn_fsm_t *b, bool raw, uint32_t from, uint32_t to)
{
    counts_t c = { 0, 0 };
    for (uint32_t t = from; t < to; t += 10) {
        btn_event_t e = btn_fsm_update(b, raw, t);
        if (e == BTN_EVT_SHORT) c.shorts++;
        if (e == BTN_EVT_LONG) c.longs++;
    }
    return c;
}

static void test_short_press(void)
{
    btn_fsm_t b;
    btn_fsm_init(&b, 0);
    counts_t c1 = feed(&b, false, 0, 100);
    counts_t c2 = feed(&b, true, 100, 400);      /* 300 ms press */
    counts_t c3 = feed(&b, false, 400, 600);
    CHECK_INT(c1.shorts + c2.shorts, 0);
    CHECK_INT(c3.shorts, 1);
    CHECK_INT(c1.longs + c2.longs + c3.longs, 0);
}

static void test_bounce_is_ignored(void)
{
    btn_fsm_t b;
    btn_fsm_init(&b, 0);
    /* 20 ms blips (shorter than the 30 ms debounce) never become presses */
    counts_t total = { 0, 0 };
    for (uint32_t t = 0; t < 1000; t += 40) {
        counts_t on = feed(&b, true, t, t + 20);
        counts_t off = feed(&b, false, t + 20, t + 40);
        total.shorts += on.shorts + off.shorts;
    }
    CHECK_INT(total.shorts, 0);
    CHECK(!b.pressed);

    /* a press with chatter at the start still counts exactly once */
    feed(&b, true, 1000, 1010);
    feed(&b, false, 1010, 1020);
    feed(&b, true, 1020, 1300);
    counts_t rel = feed(&b, false, 1300, 1500);
    CHECK_INT(rel.shorts, 1);
}

static void test_long_press(void)
{
    btn_fsm_t b;
    btn_fsm_init(&b, 0);
    counts_t held = feed(&b, true, 0, 7000);     /* held 7 s */
    counts_t rel = feed(&b, false, 7000, 7200);
    CHECK_INT(held.longs, 1);                    /* fires once, while held */
    CHECK_INT(held.shorts + rel.shorts, 0);      /* release is not a short press */
    CHECK_INT(rel.longs, 0);
}

static void test_medium_press_does_nothing(void)
{
    btn_fsm_t b;
    btn_fsm_init(&b, 0);
    counts_t held = feed(&b, true, 0, 2500);     /* 2.5 s: too long for short */
    counts_t rel = feed(&b, false, 2500, 2700);
    CHECK_INT(held.shorts + held.longs + rel.shorts + rel.longs, 0);
}

static void test_timer_wraparound(void)
{
    btn_fsm_t b;
    uint32_t start = 0xFFFFFF00u;                /* millis counter about to wrap */
    btn_fsm_init(&b, start);
    counts_t on = feed(&b, true, start, start + 200u);
    btn_event_t e = BTN_EVT_NONE;
    for (uint32_t t = start + 200u; t != start + 400u; t += 10u) {
        btn_event_t got = btn_fsm_update(&b, false, t);
        if (got != BTN_EVT_NONE) e = got;
    }
    CHECK_INT(on.shorts + on.longs, 0);
    CHECK_INT(e, BTN_EVT_SHORT);
}

int main(void)
{
    test_short_press();
    test_bounce_is_ignored();
    test_long_press();
    test_medium_press_does_nothing();
    test_timer_wraparound();
    return TEST_REPORT("test_button");
}
