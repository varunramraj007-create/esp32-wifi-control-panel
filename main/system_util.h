/* system_util.h - small helpers shared by several modules. */
#ifndef SYSTEM_UTIL_H
#define SYSTEM_UTIL_H

#include <stdint.h>

/* Restart the chip after delay_ms, without blocking the caller
 * (so an HTTP handler can still send its reply). */
void restart_later(uint32_t delay_ms);

/* Why the chip last reset, as a short word: "power-on", "panic", ... */
const char *reset_reason_str(void);

/* Milliseconds since boot (wraps after ~49 days, which is fine for timers). */
uint32_t uptime_ms(void);

#endif
