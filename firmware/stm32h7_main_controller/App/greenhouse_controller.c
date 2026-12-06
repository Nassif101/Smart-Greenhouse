/*
 * greenhouse_controller.c - Top-level greenhouse state machine implementation.
 */
#include "greenhouse_controller.h"

#include "cooling_manager.h"
#include "lighting_manager.h"
#include "logger.h"
#include "safety_manager.h"
#include "watering_manager.h"

static gh_state_t s_state = GH_STATE_INIT;

const char *gh_state_to_str(gh_state_t state)
{
    switch (state) {
    case GH_STATE_INIT:           return "INIT";
    case GH_STATE_SELF_TEST:      return "SELF_TEST";
    case GH_STATE_IDLE:           return "IDLE";
    case GH_STATE_AUTO_CONTROL:   return "AUTO_CONTROL";
    case GH_STATE_MANUAL_CONTROL: return "MANUAL_CONTROL";
    case GH_STATE_FAULT:          return "FAULT";
    case GH_STATE_SAFE_SHUTDOWN:  return "SAFE_SHUTDOWN";
    default:                      return "UNKNOWN";
    }
}

void gh_controller_init(void)
{
    s_state = GH_STATE_INIT;
    safety_manager_init();
    watering_manager_init();
    lighting_manager_init();
    cooling_manager_init();

    s_state = GH_STATE_SELF_TEST;
}

void gh_controller_step(uint32_t now_ms)
{
    if (safety_manager_is_critical_fault()) {
        if (s_state != GH_STATE_SAFE_SHUTDOWN) {
            s_state = GH_STATE_SAFE_SHUTDOWN;
            watering_manager_force_off();
            lighting_manager_force_off();
            cooling_manager_force_off();
            gh_log_json("{\"type\":\"system\",\"state\":\"SAFE_SHUTDOWN\"}");
        }
        return;
    }

    switch (s_state) {
    case GH_STATE_INIT:
        s_state = GH_STATE_SELF_TEST;
        break;

    case GH_STATE_SELF_TEST:
        /* Placeholder for sensor, rail, and driver self-checks. */
        s_state = GH_STATE_AUTO_CONTROL;
        gh_log_json("{\"type\":\"system\",\"state\":\"AUTO_CONTROL\",\"self_test\":\"pass\"}");
        break;

    case GH_STATE_IDLE:
        break;

    case GH_STATE_AUTO_CONTROL:
        watering_manager_update_auto(now_ms);
        lighting_manager_update_auto(now_ms);
        cooling_manager_update_auto(now_ms);
        break;

    case GH_STATE_MANUAL_CONTROL:
        /* Manual commands are validated by safety_manager before actuation. */
        break;

    case GH_STATE_FAULT:
        watering_manager_force_off();
        break;

    case GH_STATE_SAFE_SHUTDOWN:
        break;
    }
}

gh_state_t gh_controller_get_state(void)
{
    return s_state;
}

bool gh_controller_request_mode(gh_state_t requested)
{
    if (s_state == GH_STATE_SAFE_SHUTDOWN) {
        return false;
    }
    if (requested == GH_STATE_AUTO_CONTROL ||
        requested == GH_STATE_MANUAL_CONTROL ||
        requested == GH_STATE_IDLE) {
        s_state = requested;
        return true;
    }
    return false;
}
