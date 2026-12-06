/*
 * watering_manager.c - Pump manager stub (hardware driver to be wired in Phase 1).
 */
#include "watering_manager.h"

#include "safety_manager.h"

static bool s_pump_on = false;

void watering_manager_init(void)
{
    s_pump_on = false;
}

void watering_manager_update_auto(uint32_t now_ms)
{
    (void)now_ms;
    /* TODO: evaluate SEN0193 soil moisture readings and safety interlocks. */
    if (!safety_manager_allow_pump()) {
        watering_manager_force_off();
    }
}

bool watering_manager_set_pump(bool on)
{
    if (on && !safety_manager_allow_pump()) {
        s_pump_on = false;
        return false;
    }
    s_pump_on = on;
    return true;
}

void watering_manager_force_off(void)
{
    s_pump_on = false;
}

bool watering_manager_is_pump_on(void)
{
    return s_pump_on;
}
