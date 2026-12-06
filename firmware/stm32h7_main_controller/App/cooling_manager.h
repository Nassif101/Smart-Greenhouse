/*
 * cooling_manager.h - 12 V fan PWM speed controller (1 fan channel).
 */
#ifndef COOLING_MANAGER_H
#define COOLING_MANAGER_H

#include <stdint.h>

void    cooling_manager_init(void);
void    cooling_manager_update_auto(uint32_t now_ms);
void    cooling_manager_set_speed(uint8_t percent);
uint8_t cooling_manager_get_speed(void);
void    cooling_manager_force_off(void);

#endif /* COOLING_MANAGER_H */
