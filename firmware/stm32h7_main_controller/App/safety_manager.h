/*
 * safety_manager.h - Central safety authority for all greenhouse actuators.
 *
 * The STM32H7 must remain able to reject unsafe commands and shut down
 * actuators locally even if Ethernet, MQTT, or Node-RED are offline.
 */
#ifndef SAFETY_MANAGER_H
#define SAFETY_MANAGER_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    FAULT_NONE            = 0U,
    FAULT_LOW_WATER       = (1U << 0),
    FAULT_PUMP_OVERCURR   = (1U << 1),
    FAULT_LED_OVERTEMP    = (1U << 2),
    FAULT_SENSOR_TIMEOUT  = (1U << 3),
    FAULT_POWER_RAIL      = (1U << 4)
} gh_fault_flags_t;

void     safety_manager_init(void);
void     safety_manager_set_fault(gh_fault_flags_t flag);
void     safety_manager_clear_fault(gh_fault_flags_t flag);
uint32_t safety_manager_get_faults(void);
bool     safety_manager_is_critical_fault(void);
bool     safety_manager_allow_pump(void);

#endif /* SAFETY_MANAGER_H */
