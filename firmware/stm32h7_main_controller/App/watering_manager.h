/*
 * watering_manager.h - Automated and manual pump control (1 pump channel).
 */
#ifndef WATERING_MANAGER_H
#define WATERING_MANAGER_H

#include <stdbool.h>
#include <stdint.h>

void watering_manager_init(void);
void watering_manager_update_auto(uint32_t now_ms);
bool watering_manager_set_pump(bool on);
void watering_manager_force_off(void);
bool watering_manager_is_pump_on(void);

#endif /* WATERING_MANAGER_H */
