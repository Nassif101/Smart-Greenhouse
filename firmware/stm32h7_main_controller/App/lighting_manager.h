/*
 * lighting_manager.h - Control for the 2 constant-current LED strip channels.
 */
#ifndef LIGHTING_MANAGER_H
#define LIGHTING_MANAGER_H

#include <stdint.h>

#define GH_LED_CHANNEL_COUNT 2U

void    lighting_manager_init(void);
void    lighting_manager_update_auto(uint32_t now_ms);
void    lighting_manager_set_brightness(uint8_t channel, uint8_t percent);
uint8_t lighting_manager_get_brightness(uint8_t channel);
void    lighting_manager_force_off(void);

#endif /* LIGHTING_MANAGER_H */
