#include "button_fsm.h"

void btn_fsm_init(btn_fsm_t *b, uint32_t now_ms)
{
    b->pressed = false;
    b->last_raw = false;
    b->long_fired = false;
    b->raw_since_ms = now_ms;
    b->press_start_ms = now_ms;
}

btn_event_t btn_fsm_update(btn_fsm_t *b, bool raw_pressed, uint32_t now_ms)
{
    if (raw_pressed != b->last_raw) {               /* reading changed: restart timer */
        b->last_raw = raw_pressed;
        b->raw_since_ms = now_ms;
    }

    bool steady = (uint32_t)(now_ms - b->raw_since_ms) >= BTN_DEBOUNCE_MS;
    if (raw_pressed != b->pressed && steady) {
        b->pressed = raw_pressed;
        if (raw_pressed) {                          /* press confirmed */
            b->press_start_ms = now_ms;
            b->long_fired = false;
            return BTN_EVT_NONE;
        }
        uint32_t held = now_ms - b->press_start_ms; /* release confirmed */
        if (!b->long_fired && held < BTN_SHORT_MAX_MS) return BTN_EVT_SHORT;
        return BTN_EVT_NONE;
    }

    if (b->pressed && !b->long_fired &&
        (uint32_t)(now_ms - b->press_start_ms) >= BTN_LONG_MS) {
        b->long_fired = true;
        return BTN_EVT_LONG;
    }
    return BTN_EVT_NONE;
}
