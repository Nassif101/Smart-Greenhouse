/*
 * greenhouse_controller.h - Top-level Smart Greenhouse state machine.
 *
 * States match docs/requirements.md Section 6:
 *   INIT -> SELF_TEST -> IDLE -> AUTO_CONTROL / MANUAL_CONTROL
 *   Any state -> FAULT / SAFE_SHUTDOWN on safety violations.
 */
#ifndef GREENHOUSE_CONTROLLER_H
#define GREENHOUSE_CONTROLLER_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    GH_STATE_INIT = 0,
    GH_STATE_SELF_TEST,
    GH_STATE_IDLE,
    GH_STATE_AUTO_CONTROL,
    GH_STATE_MANUAL_CONTROL,
    GH_STATE_FAULT,
    GH_STATE_SAFE_SHUTDOWN
} gh_state_t;

void        gh_controller_init(void);
void        gh_controller_step(uint32_t now_ms);
gh_state_t  gh_controller_get_state(void);
const char *gh_state_to_str(gh_state_t state);
bool        gh_controller_request_mode(gh_state_t requested);

#endif /* GREENHOUSE_CONTROLLER_H */
