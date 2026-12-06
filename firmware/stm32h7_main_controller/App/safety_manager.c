/*
 * safety_manager.c - Safety fault flags and actuator permission checks.
 */
#include "safety_manager.h"

static uint32_t s_active_faults = FAULT_NONE;

void safety_manager_init(void)
{
    s_active_faults = FAULT_NONE;
}

void safety_manager_set_fault(gh_fault_flags_t flag)
{
    s_active_faults |= (uint32_t)flag;
}

void safety_manager_clear_fault(gh_fault_flags_t flag)
{
    s_active_faults &= ~(uint32_t)flag;
}

uint32_t safety_manager_get_faults(void)
{
    return s_active_faults;
}

bool safety_manager_is_critical_fault(void)
{
    return (s_active_faults & (FAULT_POWER_RAIL | FAULT_PUMP_OVERCURR)) != 0U;
}

bool safety_manager_allow_pump(void)
{
    return (s_active_faults & (FAULT_LOW_WATER | FAULT_PUMP_OVERCURR | FAULT_POWER_RAIL)) == 0U;
}
