/*
 * control.c - Modes, commands, faults and safety limits.
 *
 * control_step, at the end of this file, shows the order in which everything runs.
 * The mode decides what it wants first. apply_limits comes last and is the only
 * place that can overrule it. Reasons that only hold back automatic watering, such
 * as a failed soil sensor, are in may_water.
 */
#include "control.h"

#include <math.h>
#include <stddef.h>

#include "lighting.h"

#define MINUTE_MS           60000U
#define DAY_MS              (24U * 60U * MINUTE_MS)

#define NO_WATERING_S       60U     /* after start-up */
#define WAIT_FOR_TIME_S     30U     /* lights stay off, unless the time is known */
#define MANUAL_MS           (60U * MINUTE_MS)
#define LINK_MS             10000U

#define RUN_MAX_S           10      /* manual pump run */
#define REST_MS             30000U
#define INRUSH_MS           500U
#define PUMP_MAX_AMPS       3.0f
#define OVERCURRENT_MS      100U
#define WATER_LOW_MS        2000U
#define WATER_BACK_MS       10000U

#define HOT_C               40.0f
#define COOLED_C            37.0f
#define NO_SENSOR_FAN_PCT   50.0f

#define RAMP_MAX_S          3600
#define AT_ONCE             100000.0f   /* % per second */

#define RESETS_MAX          3U
#define RESETS_MS           (10U * MINUTE_MS)   /* plus two soaks, see control_init */

#define BIT(fault)          (1U << (fault))
#define PUMP_FAULTS         (BIT(FAULT_LOW_WATER) | BIT(FAULT_PUMP_OVERCURRENT) | \
                             BIT(FAULT_PUMP_DAILY_LIMIT))
#define WATERING_FAULTS     (PUMP_FAULTS | BIT(FAULT_WATERING_INEFFECTIVE) | BIT(FAULT_SOIL_SENSOR))
#define BLOCKING_FAULTS     (WATERING_FAULTS | BIT(FAULT_HIGH_TEMPERATURE))
/* These stay until clear_faults, even through a reset. */
#define LATCHED_FAULTS      (BIT(FAULT_PUMP_OVERCURRENT) | BIT(FAULT_WATERING_INEFFECTIVE) | \
                             BIT(FAULT_UNEXPECTED_RESET))

static const char *const fault_names[FAULT_COUNT] = {
    "low_water_level", "pump_overcurrent", "pump_daily_limit", "watering_ineffective",
    "soil_sensor_failed", "air_sensor_failed", "light_sensor_failed", "high_temperature",
    "comm_timeout", "unexpected_reset", "settings_invalid",
};

const char *control_fault_name(int fault)
{
    return fault_names[fault];
}

static bool has(const control_t *c, int fault)
{
    return (c->faults & BIT(fault)) != 0U;
}

static void set_fault(control_t *c, int fault, bool on)
{
    if (on) {
        c->faults |= BIT(fault);
    } else {
        c->faults &= ~BIT(fault);
    }
}

static uint32_t countdown(uint32_t left_ms, uint32_t dt_ms)
{
    return (left_ms > dt_ms) ? left_ms - dt_ms : 0U;
}

/* ---- Start-up, backup and report ---- */

void control_init(control_t *c, const settings_t *s, bool settings_bad,
                  const control_backup_t *backup, bool unexpected_reset)
{
    *c = (control_t){
        .settings = *s,
        .day_ms = s->light_on * (int32_t)MINUTE_MS,     /* until the real time is known */
        .link_left_ms = LINK_MS,
        .window_left_ms = DAY_MS,
    };
    set_fault(c, FAULT_SETTINGS_INVALID, settings_bad);

    if (backup != NULL) {
        c->stopped = backup->stopped != 0U;
        c->faults |= backup->faults & LATCHED_FAULTS;
        c->pump_used_ms = backup->pump_used_ms;
        c->window_left_ms = backup->window_left_ms;
        c->resets = backup->resets;
        c->resets_left_ms = backup->resets_left_ms;
        c->watering.ineffective = has(c, FAULT_WATERING_INEFFECTIVE);
        c->watering.phase = WATER_SOAK;
        c->watering.left_ms = backup->soak_left_ms;
        c->rest_left_ms = REST_MS;      /* the pump may have run just before the reset */
    }
    if (unexpected_reset) {
        set_fault(c, FAULT_UNEXPECTED_RESET, true);
        /* If the pump pulls the supply down, there is one reset per pulse. With two
         * soaks added, the third one still falls into this time. */
        if (c->resets == 0U) {
            c->resets_left_ms = RESETS_MS + 2U * (uint32_t)s->soak_s * 1000U;
        }
        c->resets++;
        if (c->resets >= RESETS_MAX) {
            c->stopped = true;
        }
    }
}

void control_get_backup(const control_t *c, control_backup_t *b)
{
    uint32_t soak_left_ms = 0U;
    if (c->out.pump) {
        soak_left_ms = (uint32_t)c->settings.soak_s * 1000U;    /* a reset ends this run */
    } else if (c->watering.phase == WATER_SOAK) {
        soak_left_ms = c->watering.left_ms;
    }
    *b = (control_backup_t){
        .stopped = c->stopped,
        .faults = c->faults,            /* control_init takes only the latched ones */
        .pump_used_ms = c->pump_used_ms,
        .window_left_ms = c->window_left_ms,
        .soak_left_ms = soak_left_ms,
        .resets = c->resets,
        .resets_left_ms = c->resets_left_ms,
    };
}

static const char *state_name(const control_t *c)
{
    static const char *const mode_names[] = {"AUTO_CONTROL", "MANUAL_CONTROL", "IDLE"};

    if (c->stopped) {
        return "SAFE_SHUTDOWN";
    }
    if (!c->started) {
        return "INIT";
    }
    if ((c->faults & BLOCKING_FAULTS) != 0U) {
        return "FAULT";
    }
    return mode_names[c->mode];
}

void control_get_report(const control_t *c, report_t *r)
{
    *r = (report_t){
        .state = state_name(c),
        .mode = c->mode,
        .faults = c->faults,
        .out = c->out,
        .in = c->in,
        .settings = c->settings,
        .resend = c->resend,
        .uptime_s = c->uptime_s,
    };
}

/* ---- Commands ---- */

/* Ends a run. Then the pump rests, and the water gets time to spread. */
static void stop_pump(control_t *c)
{
    c->run_left_ms = 0U;
    if (c->out.pump) {
        c->rest_left_ms = REST_MS;
        watering_stop(&c->watering, &c->settings);
    }
}

static void set_mode(control_t *c, run_mode_t mode)
{
    c->mode = mode;
    stop_pump(c);
    for (int i = 0; i < 2; i++) {       /* MANUAL begins with the lights as they are */
        c->led_target[i] = c->out.led_pct[i];
        c->led_rate[i] = AT_ONCE;
    }
}

static const char *pump_command(control_t *c, const command_t *cmd)
{
    if (!cmd->on) {                     /* always accepted */
        stop_pump(c);
        return NULL;
    }
    if (c->mode != MODE_MANUAL) {
        return "not_in_manual";
    }
    if (cmd->value < 1 || cmd->value > RUN_MAX_S) {
        return "out_of_range";
    }
    for (int i = 0; i < FAULT_COUNT; i++) {
        if ((c->faults & PUMP_FAULTS & BIT(i)) != 0U) {
            return fault_names[i];
        }
    }
    if (c->run_left_ms > 0U || c->rest_left_ms > 0U) {
        return "pump_busy";
    }
    c->run_left_ms = (uint32_t)cmd->value * 1000U;
    return NULL;
}

static const char *led_command(control_t *c, const command_t *cmd)
{
    if (c->mode != MODE_MANUAL) {
        return "not_in_manual";
    }
    if (cmd->value < 0 || cmd->value > 100 || cmd->ramp_s < 0 || cmd->ramp_s > RAMP_MAX_S) {
        return "out_of_range";
    }
    if (cmd->value > 0 && has(c, FAULT_HIGH_TEMPERATURE)) {
        return fault_names[FAULT_HIGH_TEMPERATURE];
    }
    float change = fabsf((float)cmd->value - c->out.led_pct[cmd->led]);
    c->led_target[cmd->led] = (float)cmd->value;
    c->led_rate[cmd->led] = (cmd->ramp_s > 0) ? change / (float)cmd->ramp_s : AT_ONCE;
    return NULL;
}

static const char *fan_command(control_t *c, const command_t *cmd)
{
    if (c->mode != MODE_MANUAL) {
        return "not_in_manual";
    }
    if (cmd->value < 0 || cmd->value > 100) {
        return "out_of_range";
    }
    c->fan_pct = (float)cmd->value;
    return NULL;
}

static const char *run_command(control_t *c, const command_t *cmd)
{
    /* Mode and settings can still be changed after a stop, so that clear_faults does not
     * have to start everything again. Until then, apply_limits keeps the outputs off. */
    bool pump_on = cmd->kind == CMD_PUMP && cmd->on;
    if (c->stopped && (pump_on || cmd->kind == CMD_LED || cmd->kind == CMD_FAN)) {
        return "safe_shutdown";
    }

    switch (cmd->kind) {
    case CMD_PUMP:
        return pump_command(c, cmd);
    case CMD_LED:
        return led_command(c, cmd);
    case CMD_FAN:
        return fan_command(c, cmd);
    case CMD_MODE:
        if (c->mode != (run_mode_t)cmd->value) {
            set_mode(c, (run_mode_t)cmd->value);
        }
        return NULL;
    case CMD_CONFIG: {
        const char *reason = settings_set(&c->settings, cmd->name, cmd->value);
        if (reason == NULL) {
            set_fault(c, FAULT_SETTINGS_INVALID, false);    /* they are saved again now */
        }
        return reason;
    }
    case CMD_STOP:
        c->stopped = true;
        set_mode(c, MODE_AUTO);         /* the mode after clear_faults, unless changed */
        return NULL;
    case CMD_CLEAR_FAULTS:
        c->stopped = false;
        c->faults &= ~LATCHED_FAULTS;
        c->watering.ineffective = false;
        c->resets = 0U;
        return NULL;
    case CMD_NETWORK:                   /* handled in control_command */
        break;
    }
    return NULL;
}

static void network_message(control_t *c, const command_t *cmd)
{
    if (cmd->local_s >= 0 && cmd->local_s < (int32_t)(DAY_MS / 1000U)) {
        c->day_ms = cmd->local_s * 1000;
        c->time_known = true;
    }
    /* Send everything again if messages may have been lost until now. */
    if (!c->link_seen || (cmd->mqtt_up && !c->mqtt_up)) {
        c->resend++;
    }
    c->link_seen = true;
    c->mqtt_up = cmd->mqtt_up;
}

const char *control_command(control_t *c, const command_t *cmd)
{
    c->link_left_ms = LINK_MS;
    if (cmd->kind == CMD_NETWORK) {
        network_message(c, cmd);
        return NULL;
    }

    /* MQTT may deliver a command twice. Run it once, but give the same answer.
     * A stop always runs: once too often does no harm. */
    if (cmd->kind != CMD_STOP) {
        if (!cmd->has_id) {
            return "missing_field";
        }
        for (int i = 0; i < REMEMBERED_IDS; i++) {
            if (c->recent[i].used && c->recent[i].id == cmd->id) {
                return c->recent[i].reason;
            }
        }
    }

    const char *reason = run_command(c, cmd);
    c->manual_left_ms = MANUAL_MS;
    if (cmd->has_id) {
        c->recent[c->recent_next].used = true;
        c->recent[c->recent_next].id = cmd->id;
        c->recent[c->recent_next].reason = reason;
        c->recent_next = (c->recent_next + 1) % REMEMBERED_IDS;
    }
    return reason;
}

/* ---- One step ---- */

static void update_timers(control_t *c, uint32_t dt_ms)
{
    c->uptime_ms += dt_ms;
    while (c->uptime_ms >= 1000U) {
        c->uptime_ms -= 1000U;
        c->uptime_s++;
    }
    c->day_ms = (c->day_ms + (int32_t)dt_ms) % (int32_t)DAY_MS;

    c->link_left_ms = countdown(c->link_left_ms, dt_ms);
    if (c->link_left_ms == 0U) {
        c->link_seen = false;
    }
    c->rest_left_ms = countdown(c->rest_left_ms, dt_ms);
    c->manual_left_ms = countdown(c->manual_left_ms, dt_ms);
    if (c->mode == MODE_MANUAL && c->manual_left_ms == 0U) {
        set_mode(c, MODE_AUTO);
    }

    if (c->out.pump) {
        c->pump_used_ms += dt_ms;
        c->run_left_ms = countdown(c->run_left_ms, dt_ms);
        c->inrush_left_ms = countdown(c->inrush_left_ms, dt_ms);
    }
    c->window_left_ms = countdown(c->window_left_ms, dt_ms);
    if (c->window_left_ms == 0U) {
        c->window_left_ms = DAY_MS;
        c->pump_used_ms = 0U;
    }

    c->resets_left_ms = countdown(c->resets_left_ms, dt_ms);
    if (c->resets_left_ms == 0U) {
        c->resets = 0U;
    }
}

static void update_faults(control_t *c, uint32_t dt_ms)
{
    const inputs_t *in = &c->in;

    /* The float switch must disagree with the fault for a while to change it. */
    bool low = has(c, FAULT_LOW_WATER);
    c->water_ms = (in->water_present == low) ? c->water_ms + dt_ms : 0U;
    if (c->water_ms >= (low ? WATER_BACK_MS : WATER_LOW_MS)) {
        set_fault(c, FAULT_LOW_WATER, !low);
        c->water_ms = 0U;
    }

    bool over = c->out.pump && c->inrush_left_ms == 0U && in->pump_amps > PUMP_MAX_AMPS;
    c->over_ms = over ? c->over_ms + dt_ms : 0U;
    if (c->over_ms >= OVERCURRENT_MS) {
        set_fault(c, FAULT_PUMP_OVERCURRENT, true);
    }

    set_fault(c, FAULT_PUMP_DAILY_LIMIT,
              c->pump_used_ms >= (uint32_t)c->settings.pump_daily_s * 1000U);
    set_fault(c, FAULT_WATERING_INEFFECTIVE, c->watering.ineffective);
    set_fault(c, FAULT_SOIL_SENSOR, !in->soil_ok);
    set_fault(c, FAULT_AIR_SENSOR, in->air_age_ms >= SENSOR_LOST_MS);
    set_fault(c, FAULT_LIGHT_SENSOR, in->lux_age_ms >= SENSOR_LOST_MS);
    set_fault(c, FAULT_COMM_TIMEOUT, c->link_left_ms == 0U);

    if (!has(c, FAULT_AIR_SENSOR)) {    /* without a reading, hot stays hot */
        if (in->air_c >= HOT_C) {
            set_fault(c, FAULT_HIGH_TEMPERATURE, true);
        } else if (in->air_c < COOLED_C) {
            set_fault(c, FAULT_HIGH_TEMPERATURE, false);
        }
    }
}

static float no_sensor_fan_pct(const control_t *c)
{
    return fmaxf(NO_SENSOR_FAN_PCT, (float)c->settings.fan_min);
}

static void auto_lights_and_fan(control_t *c, uint32_t dt_ms, outputs_t *want)
{
    bool waiting = !c->time_known && c->uptime_s < WAIT_FOR_TIME_S;
    bool day = !waiting && lighting_is_day(&c->settings, c->day_ms);
    for (int i = 0; i < 2; i++) {
        want->led_pct[i] = day ? lighting_auto(c->out.led_pct[i], &c->settings,
                                               !has(c, FAULT_LIGHT_SENSOR), c->in.lux, dt_ms)
                               : 0.0f;
    }
    c->fan_pct = has(c, FAULT_AIR_SENSOR)
                     ? no_sensor_fan_pct(c)
                     : cooling_auto(&c->cooling, &c->settings, c->in.air_c, c->in.humidity_pct);
    want->fan_pct = c->fan_pct;
}

static void manual_outputs(control_t *c, uint32_t dt_ms, outputs_t *want)
{
    want->pump = c->run_left_ms > 0U;
    for (int i = 0; i < 2; i++) {
        want->led_pct[i] = lighting_ramp(c->out.led_pct[i], c->led_target[i], c->led_rate[i], dt_ms);
    }
    want->fan_pct = c->fan_pct;
}

/* The safety limits. The last ones are the strongest. */
static void apply_limits(control_t *c, outputs_t *want)
{
    if ((c->faults & PUMP_FAULTS) != 0U) {
        want->pump = false;
    }
    if (has(c, FAULT_AIR_SENSOR)) {
        want->fan_pct = fmaxf(want->fan_pct, no_sensor_fan_pct(c));
    }
    if (has(c, FAULT_HIGH_TEMPERATURE)) {
        for (int i = 0; i < 2; i++) {
            want->led_pct[i] = 0.0f;
            c->led_rate[i] = AT_ONCE;   /* MANUAL: back to led_target afterwards */
        }
        want->fan_pct = 100.0f;
    }
    if (c->stopped || c->mode == MODE_IDLE) {
        *want = (outputs_t){0};
        c->fan_pct = 0.0f;
    }
}

void control_step(control_t *c, const inputs_t *in, uint32_t dt_ms, outputs_t *out)
{
    c->in = *in;
    c->started = true;
    update_timers(c, dt_ms);
    update_faults(c, dt_ms);

    outputs_t want = {0};
    /* Called in every mode, because a soak goes on in MANUAL too. */
    bool may_water = c->mode == MODE_AUTO && !c->stopped && c->uptime_s >= NO_WATERING_S &&
                     (c->faults & WATERING_FAULTS) == 0U;
    want.pump = watering_step(&c->watering, &c->settings, in->soil_pct, may_water, dt_ms);

    if (c->mode == MODE_AUTO) {
        auto_lights_and_fan(c, dt_ms, &want);
    } else if (c->mode == MODE_MANUAL) {
        manual_outputs(c, dt_ms, &want);
    }
    apply_limits(c, &want);
    want.fan_pct = cooling_kick(&c->cooling, want.fan_pct, dt_ms);

    if (want.pump && !c->out.pump) {
        c->inrush_left_ms = INRUSH_MS;
    }
    if (!want.pump) {
        stop_pump(c);
    }
    c->out = want;
    *out = want;
}
