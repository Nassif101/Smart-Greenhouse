/*
 * watchdog.h - Restarts the STM32 if the program hangs, and finds out why it started.
 */
#ifndef WATCHDOG_H
#define WATCHDOG_H

#include <stdbool.h>

/* Once started, it cannot be stopped. Call watchdog_feed at least every 2 s. It
 * pauses while a debugger holds the CPU. */
void watchdog_start(void);
void watchdog_feed(void);

/* True if the watchdog or a supply dip caused the last reset. Call it once: it also
 * clears the flags. backup_ok = the backup registers still held good data. */
bool watchdog_unexpected_reset(bool backup_ok);

/* The rule behind it. RM0433, table "Reset source identification".
 *
 * As delivered, the chip's brown-out reset is off. Then a supply dip looks like a
 * normal power-on. But if the backup registers have kept their data, the power was
 * gone only for a moment. */
static inline bool reset_unexpected(bool watchdog, bool brownout, bool power_on, bool backup_ok)
{
    return watchdog || (brownout && (!power_on || backup_ok));
}

#endif /* WATCHDOG_H */
