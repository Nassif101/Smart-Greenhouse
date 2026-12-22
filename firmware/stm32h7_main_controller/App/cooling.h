/*
 * cooling.h - Fan speed from temperature and humidity.
 *
 *   fan %
 *   100 |                  .--------
 *       |                /
 *       |              /
 *   min |       :- - +
 *     0 +-------+----+-----+-------- temperature
 *            on - 1  on   full
 *
 * Once running, the fan keeps the minimum speed until 1 C below fan_on_temp.
 * Otherwise it would switch on and off all the time around that temperature.
 */
#ifndef COOLING_H
#define COOLING_H

#include <stdbool.h>
#include <stdint.h>

#include "settings.h"

typedef struct {
    bool temp_on;           /* running because of temperature */
    bool humid_on;          /* running because of humidity */
    bool running;           /* fan is turning, for cooling_kick */
    uint32_t kick_ms;       /* time left at full power */
} cooling_t;

/* The wanted fan speed in %. */
float cooling_auto(cooling_t *c, const settings_t *s, float temp_c, float humidity_pct);

/* A fan may not start at low power, so it gets 100 % for its first second. */
float cooling_kick(cooling_t *c, float wanted_pct, uint32_t dt_ms);

#endif /* COOLING_H */
