/* button_fsm.h - turn raw button readings into "short press" / "long press".
 * Mechanical buttons bounce (flicker on/off for a few ms), so a change only
 * counts once the reading has been steady for BTN_DEBOUNCE_MS. */
#ifndef BUTTON_FSM_H
#define BUTTON_FSM_H

#include <stdbool.h>
#include <stdint.h>

#define BTN_DEBOUNCE_MS     30u    /* reading must be steady this long        */
#define BTN_SHORT_MAX_MS  1000u    /* released before this -> short press      */
#define BTN_LONG_MS       5000u    /* held this long -> long press (fires once) */

typedef enum {
    BTN_EVT_NONE = 0,
    BTN_EVT_SHORT,
    BTN_EVT_LONG,
} btn_event_t;

typedef struct {
    bool     pressed;         /* debounced state                   */
    bool     last_raw;        /* last raw reading                  */
    bool     long_fired;      /* long press already reported       */
    uint32_t raw_since_ms;    /* when the raw reading last changed */
    uint32_t press_start_ms;  /* when the debounced press began    */
} btn_fsm_t;

void btn_fsm_init(btn_fsm_t *b, uint32_t now_ms);

/* Call every few ms with the raw reading (true = pressed). */
btn_event_t btn_fsm_update(btn_fsm_t *b, bool raw_pressed, uint32_t now_ms);

#endif
