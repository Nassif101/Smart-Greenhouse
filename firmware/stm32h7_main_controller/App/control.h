/*
 * control.h - Decides what the pump, lights and fan do.
 *
 *   inputs_t  ----> control_step() ----> outputs_t       every 20 ms
 *   command_t ----> control_command() -> NULL or a reason
 *   control_get_report()  -> what the outside world is told
 *   control_get_backup()  -> what must survive a reset
 */
#ifndef CONTROL_H
#define CONTROL_H

#include <stdbool.h>
#include <stdint.h>

#include "cooling.h"
#include "settings.h"
#include "watering.h"

#define SENSOR_LOST_MS  10000U  /* an I2C sensor counts as failed after this time */

typedef struct {
    float air_c, humidity_pct, lux, soil_pct, pump_amps;
    uint16_t soil_raw;
    uint32_t air_age_ms, lux_age_ms;    /* since the last good reading; SENSOR_LOST_MS before the first */
    bool soil_ok, water_present;
} inputs_t;

typedef struct {
    bool pump;
    float led_pct[2];
    float fan_pct;
} outputs_t;

typedef enum { MODE_AUTO, MODE_MANUAL, MODE_IDLE } run_mode_t;

/* Each fault is one bit in a number: fault 3 is on if bit 3 is 1. */
enum {
    FAULT_LOW_WATER,
    FAULT_PUMP_OVERCURRENT,
    FAULT_PUMP_DAILY_LIMIT,
    FAULT_WATERING_INEFFECTIVE,
    FAULT_SOIL_SENSOR,
    FAULT_AIR_SENSOR,
    FAULT_LIGHT_SENSOR,
    FAULT_HIGH_TEMPERATURE,
    FAULT_COMM_TIMEOUT,
    FAULT_UNEXPECTED_RESET,
    FAULT_SETTINGS_INVALID,
    FAULT_COUNT
};

typedef enum {
    CMD_PUMP, CMD_LED, CMD_FAN, CMD_MODE, CMD_CONFIG, CMD_STOP, CMD_CLEAR_FAULTS, CMD_NETWORK
} cmd_kind_t;

typedef struct {
    cmd_kind_t kind;
    bool has_id;
    uint32_t id;
    int led;                /* 0 or 1 */
    bool on;                /* pump */
    int32_t value;          /* seconds, percent, run_mode_t or setting value */
    int32_t ramp_s;         /* lights: time to reach the new brightness */
    char name[20];          /* setting name */
    bool mqtt_up;           /* network message */
    int32_t local_s;        /* network message: seconds since midnight, -1 = unknown */
} command_t;

/* What survives a reset. All times are what is left, in ms. */
typedef struct {
    uint32_t stopped;
    uint32_t faults;
    uint32_t pump_used_ms, window_left_ms;
    uint32_t soak_left_ms;
    uint32_t resets, resets_left_ms;
} control_backup_t;

typedef struct {
    const char *state;
    run_mode_t mode;
    uint32_t faults;
    outputs_t out;
    inputs_t in;
    settings_t settings;
    uint32_t resend;        /* goes up when all retained messages must be sent again */
    uint32_t uptime_s;
} report_t;

#define REMEMBERED_IDS 8

/* Everything the control logic remembers. Other files only pass it around. */
typedef struct {
    settings_t settings;
    inputs_t in;
    outputs_t out;

    run_mode_t mode;
    bool started;               /* the first step is done */
    bool stopped;               /* SAFE_SHUTDOWN */
    uint32_t faults;

    /* time */
    uint32_t uptime_s, uptime_ms;
    int32_t day_ms;             /* since midnight */
    bool time_known;
    uint32_t manual_left_ms;    /* until MANUAL returns to AUTO */
    uint32_t link_left_ms;      /* until comm_timeout */

    /* pump */
    watering_t watering;
    uint32_t run_left_ms;       /* of a manual run */
    uint32_t rest_left_ms;      /* until the next manual run is allowed */
    uint32_t pump_used_ms, window_left_ms;
    uint32_t inrush_left_ms;    /* a starting motor draws more current */
    uint32_t over_ms, water_ms; /* how long the current / float switch has been wrong */

    /* fan and lights */
    cooling_t cooling;
    float fan_pct;              /* wanted, before the safety limits */
    float led_target[2], led_rate[2];   /* MANUAL: brightness and % per second */

    /* resets and messages */
    uint32_t resets, resets_left_ms;
    bool link_seen, mqtt_up;
    uint32_t resend;
    struct {
        bool used;
        uint32_t id;
        const char *reason;
    } recent[REMEMBERED_IDS];
    int recent_next;
} control_t;

/* backup is NULL after power-on. unexpected_reset: watchdog or supply dip. */
void control_init(control_t *c, const settings_t *s, bool settings_bad,
                  const control_backup_t *backup, bool unexpected_reset);

/* Returns NULL if the command is accepted, otherwise the reason. */
const char *control_command(control_t *c, const command_t *cmd);

void control_step(control_t *c, const inputs_t *in, uint32_t dt_ms, outputs_t *out);

void control_get_backup(const control_t *c, control_backup_t *b);
void control_get_report(const control_t *c, report_t *r);
const char *control_fault_name(int fault);

#endif /* CONTROL_H */
