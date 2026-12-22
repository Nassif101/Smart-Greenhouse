/*
 * test_control.c - Modes, commands, faults, safety limits and restarts.
 *
 * Each test starts a healthy greenhouse, changes something, lets time pass with
 * run(), and looks at the outputs.
 */
#include "control.h"
#include "test.h"

#define STEP_MS 20
#define MINUTE  60000
#define HOUR    (60 * MINUTE)

static control_t c;
static settings_t s;
static inputs_t in;
static outputs_t out;
static uint32_t next_id = 1;
static int pump_ms;             /* how long the pump was on, since start() or restart() */
static float max_led;

static void start(void)
{
    settings_defaults(&s);
    in = (inputs_t){.air_c = 22, .humidity_pct = 50, .lux = 8000, .soil_pct = 45,
                    .soil_ok = true, .water_present = true};
    control_init(&c, &s, false, NULL, false);
    pump_ms = 0;
    max_led = 0;
}

static void run(int ms)
{
    for (int t = 0; t < ms; t += STEP_MS) {
        control_step(&c, &in, STEP_MS, &out);
        pump_ms += out.pump ? STEP_MS : 0;
        max_led = fmaxf(max_led, fmaxf(out.led_pct[0], out.led_pct[1]));
    }
}

/* Resets the STM32: only the backup survives. */
static control_backup_t restart(bool unexpected)
{
    control_backup_t b;
    control_get_backup(&c, &b);
    control_init(&c, &s, false, &b, unexpected);
    pump_ms = 0;
    return b;
}

static const char *send(command_t cmd)
{
    cmd.has_id = true;
    cmd.id = next_id++;
    return control_command(&c, &cmd);
}

static const char *cmd(cmd_kind_t kind, int32_t value)
{
    return send((command_t){.kind = kind, .value = value});
}

static const char *pump_on(int32_t seconds)
{
    return send((command_t){.kind = CMD_PUMP, .on = true, .value = seconds});
}

static const char *pump_off(void)
{
    return send((command_t){.kind = CMD_PUMP});
}

static const char *led(int i, int32_t pct, int32_t ramp_s)
{
    return send((command_t){.kind = CMD_LED, .led = i, .value = pct, .ramp_s = ramp_s});
}

static const char *config(const char *name, int32_t value)
{
    command_t m = {.kind = CMD_CONFIG, .value = value};
    snprintf(m.name, sizeof m.name, "%s", name);
    return send(m);
}

static void net(bool mqtt_up, int32_t local_s)
{
    command_t m = {.kind = CMD_NETWORK, .mqtt_up = mqtt_up, .local_s = local_s};
    CHECK_STR(control_command(&c, &m), NULL);
}

static report_t report(void)
{
    report_t r;
    control_get_report(&c, &r);
    return r;
}

static const char *state(void)
{
    return report().state;
}

static bool has(const char *name)
{
    for (int i = 0; i < FAULT_COUNT; i++) {
        if (strcmp(control_fault_name(i), name) == 0) {
            return (report().faults >> i) & 1U;
        }
    }
    CHECK(!"known fault name");
    return false;
}

static void start_manual(void)
{
    start();
    CHECK_STR(cmd(CMD_MODE, MODE_MANUAL), NULL);
}

static void test_modes(void)
{
    start();
    CHECK_STR(state(), "INIT");
    run(1000);
    CHECK_STR(state(), "AUTO_CONTROL");
    CHECK_STR(cmd(CMD_FAN, 50), "not_in_manual");
    CHECK_STR(pump_on(5), "not_in_manual");
    CHECK_STR(led(0, 50, 0), "not_in_manual");

    CHECK_STR(cmd(CMD_MODE, MODE_MANUAL), NULL);
    CHECK_STR(cmd(CMD_FAN, 50), NULL);
    run(2000);
    CHECK(out.fan_pct == 50);
    run(40 * MINUTE);
    CHECK_STR(cmd(CMD_FAN, 50), NULL);      /* starts the 60 minutes again */
    for (int i = 0; i < 59; i++) {
        run(MINUTE);
        net(true, -1);                      /* but a network message does not */
    }
    CHECK_STR(state(), "MANUAL_CONTROL");
    run(2 * MINUTE);
    CHECK_STR(state(), "AUTO_CONTROL");     /* forgotten in MANUAL */
    CHECK(out.fan_pct == 0);

    CHECK_STR(cmd(CMD_MODE, MODE_MANUAL), NULL);
    CHECK_STR(cmd(CMD_FAN, 50), NULL);
    CHECK_STR(led(0, 50, 0), NULL);
    run(2000);
    CHECK_STR(cmd(CMD_MODE, MODE_IDLE), NULL);
    in.air_c = 45;                          /* IDLE means off, whatever happens */
    run(20);
    CHECK(out.fan_pct == 0 && out.led_pct[0] == 0 && !out.pump);
    in.air_c = 22;
    run(20);
    CHECK_STR(state(), "IDLE");
    CHECK_STR(cmd(CMD_MODE, MODE_MANUAL), NULL);
    run(2000);
    CHECK(out.fan_pct == 0 && out.led_pct[0] == 0);     /* everything stays off */
}

static void test_manual_lights_and_fan(void)
{
    /* MANUAL begins with what AUTO was doing. */
    start();
    in.air_c = 29;
    in.lux = 0;
    run(60000);
    float led_before = out.led_pct[1];
    CHECK(led_before > 25 && led_before < 35);
    CHECK_STR(cmd(CMD_MODE, MODE_MANUAL), NULL);
    in.air_c = 22;
    run(5000);
    CHECK(out.led_pct[1] == led_before);
    CHECK_NEAR(out.fan_pct, 65, 0.1f);

    CHECK_STR(led(0, 60, 0), NULL);
    run(20);
    CHECK(out.led_pct[0] == 60 && out.led_pct[1] == led_before);
    CHECK_STR(led(0, 10, 5), NULL);         /* 50 % down in 5 s */
    run(2500);
    CHECK_NEAR(out.led_pct[0], 35, 0.5f);
    run(2600);
    CHECK_NEAR(out.led_pct[0], 10, 0.01f);

    CHECK_STR(led(0, 60, 10), NULL);
    run(5000);
    CHECK_STR(cmd(CMD_MODE, MODE_MANUAL), NULL);    /* already in MANUAL: nothing changes */
    run(5100);
    CHECK_NEAR(out.led_pct[0], 60, 0.01f);

    CHECK_STR(led(0, 101, 0), "out_of_range");
    CHECK_STR(led(0, -1, 0), "out_of_range");
    CHECK_STR(led(0, 50, 3601), "out_of_range");
    CHECK_STR(led(0, 50, -1), "out_of_range");
    CHECK_STR(cmd(CMD_FAN, 101), "out_of_range");
    CHECK_STR(cmd(CMD_FAN, -1), "out_of_range");
}

static void test_manual_pump(void)
{
    start_manual();
    CHECK_STR(pump_on(5), NULL);
    run(20000);
    CHECK(pump_ms == 5000);
    CHECK_STR(pump_on(5), "pump_busy");     /* 15 s after the last run */
    run(16000);
    CHECK_STR(pump_on(5), NULL);
    run(1000);
    CHECK(out.pump);
    CHECK_STR(pump_on(5), "pump_busy");     /* still running */
    CHECK_STR(pump_off(), NULL);
    run(20);
    CHECK(!out.pump);
    CHECK_STR(pump_on(11), "out_of_range");
    CHECK_STR(pump_on(0), "out_of_range");

    /* Leaving MANUAL ends the run. */
    start_manual();
    CHECK_STR(pump_on(10), NULL);
    run(1000);
    CHECK_STR(cmd(CMD_MODE, MODE_AUTO), NULL);
    run(10000);
    CHECK_STR(cmd(CMD_MODE, MODE_MANUAL), NULL);
    run(10000);
    CHECK(pump_ms == 1000);

    /* The water of a manual run needs time to spread before AUTO judges the soil. */
    start_manual();
    in.soil_pct = 30;
    CHECK_STR(pump_on(5), NULL);
    run(6000);
    CHECK_STR(cmd(CMD_MODE, MODE_AUTO), NULL);
    run(590000);
    CHECK(pump_ms == 5000);
    run(20000);
    CHECK(pump_ms == 7000);

    /* Entering MANUAL or "pump off" ends an automatic pulse. Off works in every mode. */
    start();
    in.soil_pct = 30;
    run(61000);
    CHECK(out.pump);
    CHECK_STR(pump_off(), NULL);
    run(20);
    CHECK(!out.pump);
    run(590000);
    CHECK(!out.pump);
    start();
    in.soil_pct = 30;
    run(61000);
    CHECK_STR(cmd(CMD_MODE, MODE_MANUAL), NULL);
    run(20);
    CHECK(!out.pump);
}

/* Several commands can arrive within one step. The pump must rest all the same. */
static void test_pump_always_rests(void)
{
    start_manual();
    in.soil_pct = 30;
    run(MINUTE);
    CHECK_STR(pump_on(9), NULL);
    run(5000);
    CHECK_STR(cmd(CMD_MODE, MODE_AUTO), NULL);      /* not straight into an automatic pulse */
    run(590000);
    CHECK(pump_ms == 5000);

    start_manual();
    CHECK_STR(pump_on(10), NULL);
    run(5000);
    CHECK_STR(pump_off(), NULL);
    CHECK_STR(pump_on(10), "pump_busy");
    run(20);
    CHECK(!out.pump);

    start();
    in.soil_pct = 30;
    run(61000);
    CHECK(out.pump);
    CHECK_STR(cmd(CMD_MODE, MODE_MANUAL), NULL);
    CHECK_STR(pump_on(10), "pump_busy");

    start_manual();
    CHECK_STR(pump_on(10), NULL);
    run(5000);
    restart(true);
    CHECK_STR(cmd(CMD_MODE, MODE_MANUAL), NULL);
    CHECK_STR(pump_on(10), "pump_busy");
}

static void test_daily_limit(void)
{
    /* Automatic and manual pump time count together. */
    start();
    in.soil_pct = 30;
    run(63000);
    CHECK(pump_ms == 2000);
    CHECK_STR(cmd(CMD_MODE, MODE_MANUAL), NULL);
    for (int t = 63; t < 3600; t += 41) {
        (void)pump_on(10);
        run(41000);
    }
    CHECK(pump_ms == 60000);
    CHECK(has("pump_daily_limit"));
    CHECK_STR(state(), "FAULT");
    CHECK_STR(pump_on(5), "pump_daily_limit");

    in.soil_pct = 45;
    run(22 * HOUR);
    CHECK(has("pump_daily_limit"));
    run(2 * HOUR);
    CHECK(!has("pump_daily_limit"));

    /* The second day has the same limit. */
    CHECK_STR(cmd(CMD_MODE, MODE_MANUAL), NULL);
    pump_ms = 0;
    for (int t = 0; t < 3600; t += 41) {
        (void)pump_on(10);
        run(41000);
    }
    CHECK(pump_ms == 60000);
}

static void test_automatic_watering(void)
{
    start();
    in.soil_pct = 30;
    run(59000);
    CHECK(pump_ms == 0);                    /* waits 60 s after start-up */
    run(3000);
    CHECK(pump_ms == 2000);

    start();
    in.soil_pct = 30;
    in.soil_ok = false;
    run(2 * MINUTE);
    CHECK(pump_ms == 0 && has("soil_sensor_failed"));
    in.soil_ok = true;
    run(20);
    CHECK(!has("soil_sensor_failed") && out.pump);

    start();
    in.soil_pct = 30;                       /* the soil does not get wetter */
    run(HOUR);
    CHECK(has("watering_ineffective") && pump_ms == 6000);
    CHECK_STR(state(), "FAULT");
    restart(false);
    run(HOUR);
    CHECK(has("watering_ineffective") && pump_ms == 0);
    CHECK_STR(cmd(CMD_CLEAR_FAULTS, 0), NULL);
    run(20);
    CHECK(!has("watering_ineffective") && out.pump);
}

static void test_low_water(void)
{
    start_manual();
    in.water_present = false;
    run(1900);
    CHECK(!has("low_water_level"));
    run(200);
    CHECK(has("low_water_level"));
    CHECK_STR(pump_on(5), "low_water_level");
    in.water_present = true;
    run(9900);
    CHECK(has("low_water_level"));
    run(200);
    CHECK(!has("low_water_level"));

    /* A float that bobs up and down for short moments is not low water. */
    for (int i = 0; i < 20; i++) {
        in.water_present = !in.water_present;
        run(500);
    }
    CHECK(!has("low_water_level"));

    /* A run that was cut off does not go on when the water is back. */
    CHECK_STR(pump_on(10), NULL);
    in.water_present = false;
    run(3000);
    CHECK(!out.pump && pump_ms >= 1960 && pump_ms <= 2000);
    in.water_present = true;
    run(15000);
    CHECK(!out.pump && pump_ms <= 2000);
}

static void test_overcurrent(void)
{
    start_manual();
    CHECK_STR(pump_on(5), NULL);
    in.pump_amps = 3.5f;
    run(5000);
    CHECK(pump_ms >= 500 && pump_ms <= 640 && has("pump_overcurrent"));
    in.pump_amps = 0;
    run(MINUTE);
    CHECK_STR(pump_on(5), "pump_overcurrent");
    CHECK_STR(cmd(CMD_CLEAR_FAULTS, 0), NULL);
    CHECK_STR(pump_on(5), NULL);

    /* A short peak in the middle of a run is not a fault. */
    run(1000);
    in.pump_amps = 3.5f;
    run(80);
    in.pump_amps = 2.0f;
    run(1000);
    in.pump_amps = 3.5f;
    run(80);
    in.pump_amps = 2.0f;
    run(1000);
    CHECK(out.pump && !has("pump_overcurrent"));
}

static void test_heat_and_lost_sensors(void)
{
    start_manual();
    CHECK_STR(led(0, 80, 0), NULL);
    CHECK_STR(led(1, 80, 0), NULL);
    run(20);
    in.air_c = 40;
    run(20);
    CHECK(out.fan_pct == 100 && out.led_pct[0] == 0 && out.led_pct[1] == 0);
    CHECK(has("high_temperature"));
    CHECK_STR(state(), "FAULT");
    CHECK_STR(led(1, 50, 0), "high_temperature");
    CHECK_STR(led(1, 0, 0), NULL);
    in.air_age_ms = 20000;                  /* sensor lost while hot: stays hot */
    in.air_c = 20;
    run(2000);
    CHECK(out.fan_pct == 100);
    in.air_age_ms = 0;
    in.air_c = 37;
    run(20);
    CHECK(has("high_temperature"));
    in.air_c = 36.9f;
    run(20);
    CHECK(!has("high_temperature") && out.led_pct[0] == 80);

    CHECK_STR(led(0, 80, 10), NULL);        /* a ramp that has nowhere to go */
    run(20);
    in.air_c = 40;
    run(20);
    in.air_c = 30;
    run(20);
    CHECK(out.led_pct[0] == 80);            /* back at once after the heat */

    start();
    in.air_c = 40;
    run(20);
    CHECK(out.fan_pct == 100 && out.led_pct[0] == 0 && has("high_temperature"));

    start();
    in.air_age_ms = 10020;
    in.air_c = 39;                          /* an old value: not used */
    run(2000);
    CHECK(out.fan_pct == 50 && has("air_sensor_failed"));
    CHECK_STR(state(), "AUTO_CONTROL");     /* this fault does not block anything */

    start_manual();
    in.air_age_ms = 10020;
    CHECK_STR(cmd(CMD_FAN, 0), NULL);
    run(2000);
    CHECK(out.fan_pct == 50);
    CHECK_STR(cmd(CMD_FAN, 80), NULL);
    run(20);
    CHECK(out.fan_pct == 80);               /* "at least 50 %" */
    CHECK_STR(cmd(CMD_FAN, 0), NULL);
    in.air_age_ms = 0;
    run(20);
    CHECK(out.fan_pct == 0);
    CHECK_STR(cmd(CMD_FAN, 30), NULL);
    run(20);
    CHECK(out.fan_pct == 100);              /* a push to start turning */
    run(1000);
    CHECK(out.fan_pct == 30);

    start();
    CHECK_STR(config("fan_min", 60), NULL); /* this fan does not turn at 50 % */
    in.air_age_ms = 10020;
    run(2000);
    CHECK(out.fan_pct == 60);

    start();
    net(true, 12 * 3600);
    in.lux = 50000;
    in.lux_age_ms = 10020;
    run(2 * MINUTE);
    CHECK(out.led_pct[0] == 70 && has("light_sensor_failed"));
}

static void test_time_of_day(void)
{
    start();                                /* unknown: start-up counts as light_on */
    in.lux = 0;
    run(29000);
    CHECK(out.led_pct[0] == 0);
    run(11000);
    CHECK(out.led_pct[0] > 0);
    net(true, 3600);                        /* it is really 01:00 */
    run(20);
    CHECK(out.led_pct[0] == 0);
    run(5 * HOUR - 1000);
    CHECK(out.led_pct[0] == 0);
    run(3000);
    CHECK(out.led_pct[0] > 0);              /* 06:00 */
    run(16 * HOUR);
    CHECK(out.led_pct[0] == 0);             /* 22:00 */
    run(8 * HOUR);
    CHECK(out.led_pct[0] > 0);              /* the next morning, without a new message */

    start();
    in.lux = 0;
    net(true, 3600);
    run(MINUTE);
    CHECK(max_led == 0);

    start();
    in.lux = 0;
    net(true, 12 * 3600);
    run(2000);
    CHECK(out.led_pct[0] > 0);              /* time known: no need to wait 30 s */
    net(true, -1);                          /* later unknown again: keeps counting */
    net(true, 86400);                       /* not a time of day */
    run(2000);
    CHECK(out.led_pct[0] > 3);
}

static void test_stop(void)
{
    start_manual();
    CHECK_STR(cmd(CMD_FAN, 50), NULL);
    CHECK_STR(led(0, 50, 0), NULL);
    CHECK_STR(pump_on(10), NULL);
    run(2000);
    CHECK_STR(cmd(CMD_STOP, 0), NULL);
    CHECK_STR(state(), "SAFE_SHUTDOWN");
    in.air_c = 45;
    run(20);
    CHECK(out.fan_pct == 0 && out.led_pct[0] == 0 && !out.pump);
    in.air_c = 22;
    run(20);

    CHECK_STR(cmd(CMD_MODE, MODE_MANUAL), NULL);
    CHECK_STR(pump_on(5), "safe_shutdown");     /* not even in MANUAL */
    CHECK_STR(led(0, 50, 0), "safe_shutdown");
    CHECK_STR(cmd(CMD_FAN, 50), "safe_shutdown");
    CHECK_STR(pump_off(), NULL);
    run(5000);
    CHECK(out.fan_pct == 0 && out.led_pct[0] == 0 && !out.pump);
    CHECK_STR(cmd(CMD_MODE, MODE_AUTO), NULL);
    CHECK_STR(cmd(CMD_CLEAR_FAULTS, 0), NULL);
    CHECK_STR(state(), "AUTO_CONTROL");

    /* Dry soil during a stop. Nothing was pumped, so there is no soak to wait for. */
    start();
    in.soil_pct = 30;
    CHECK_STR(cmd(CMD_STOP, 0), NULL);
    run(5 * MINUTE);
    CHECK(pump_ms == 0);
    CHECK_STR(cmd(CMD_CLEAR_FAULTS, 0), NULL);
    run(5000);
    CHECK(pump_ms == 2000);

    /* The same, but the owner first chooses what happens after the stop. */
    start();
    in.soil_pct = 30;
    CHECK_STR(cmd(CMD_STOP, 0), NULL);
    CHECK_STR(config("pump_daily_s", 10), NULL);
    CHECK_STR(cmd(CMD_MODE, MODE_IDLE), NULL);
    CHECK_STR(state(), "SAFE_SHUTDOWN");
    CHECK_STR(cmd(CMD_CLEAR_FAULTS, 0), NULL);
    run(5 * MINUTE);
    CHECK_STR(state(), "IDLE");
    CHECK(pump_ms == 0);
}

static void test_ids(void)
{
    start_manual();
    command_t on = {.kind = CMD_PUMP, .on = true, .value = 5, .has_id = true, .id = 700};
    CHECK_STR(control_command(&c, &on), NULL);
    run(MINUTE);
    CHECK_STR(control_command(&c, &on), NULL);      /* delivered twice: same answer, */
    run(MINUTE);
    CHECK(pump_ms == 5000);                         /* but it ran once */

    command_t bad = {.kind = CMD_FAN, .value = 200, .has_id = true, .id = 701};
    CHECK_STR(control_command(&c, &bad), "out_of_range");
    bad.value = 20;
    CHECK_STR(control_command(&c, &bad), "out_of_range");

    for (int i = 0; i < 6; i++) {
        CHECK_STR(cmd(CMD_FAN, 30), NULL);
    }
    CHECK_STR(control_command(&c, &on), NULL);
    run(MINUTE);
    CHECK(pump_ms == 5000);                         /* 700 is the oldest of 8 */
    CHECK_STR(cmd(CMD_FAN, 30), NULL);
    CHECK_STR(control_command(&c, &on), NULL);
    run(MINUTE);
    CHECK(pump_ms == 10000);                        /* and now it is forgotten */

    command_t no_id = {.kind = CMD_FAN, .value = 30};
    CHECK_STR(control_command(&c, &no_id), "missing_field");

    command_t stop = {.kind = CMD_STOP, .has_id = true, .id = 700};     /* an id already used */
    CHECK_STR(control_command(&c, &stop), NULL);
    CHECK_STR(state(), "SAFE_SHUTDOWN");
    CHECK_STR(cmd(CMD_CLEAR_FAULTS, 0), NULL);
    stop.has_id = false;
    CHECK_STR(control_command(&c, &stop), NULL);
    CHECK_STR(state(), "SAFE_SHUTDOWN");
}

static void test_link(void)
{
    start();
    run(9900);
    CHECK(!has("comm_timeout"));
    run(200);
    CHECK(has("comm_timeout"));
    CHECK_STR(state(), "AUTO_CONTROL");             /* carries on without the network */

    uint32_t before = report().resend;
    net(false, -1);
    run(20);
    CHECK(!has("comm_timeout"));
    CHECK(report().resend == before + 1);           /* the first message */
    net(false, -1);
    CHECK(report().resend == before + 1);
    net(true, -1);
    CHECK(report().resend == before + 2);           /* MQTT came up */
    net(true, -1);
    net(false, -1);
    CHECK(report().resend == before + 2);
    net(true, -1);
    CHECK(report().resend == before + 3);
    run(10100);                                     /* cable between the boards unplugged */
    net(true, -1);
    CHECK(report().resend == before + 4);
    run(10100);
    CHECK_STR(cmd(CMD_CLEAR_FAULTS, 0), NULL);      /* a command arrives first */
    run(20);
    net(true, -1);
    CHECK(report().resend == before + 5);
}

static void test_settings_commands(void)
{
    start();
    control_init(&c, &s, true, NULL, false);        /* the saved settings were damaged */
    CHECK(has("settings_invalid"));
    CHECK_STR(config("soil_dry", 60), "out_of_range");
    CHECK_STR(config("nonsense", 1), "unknown_target");
    CHECK(has("settings_invalid"));
    CHECK_STR(config("soil_dry", 40), NULL);
    CHECK(!has("settings_invalid"));
    CHECK(report().settings.soil_dry == 40);

    /* After a restart only the settings that were read then count. */
    control_init(&c, &s, true, NULL, false);
    restart(false);
    CHECK(!has("settings_invalid"));
}

static void test_report(void)
{
    start_manual();
    in.lux = 1234;
    CHECK_STR(led(1, 40, 0), NULL);
    run(90000);
    report_t r = report();
    CHECK(r.mode == MODE_MANUAL && r.uptime_s == 90 && r.in.lux == 1234 && r.out.led_pct[1] == 40);
}

static void test_restarts(void)
{
    start();
    CHECK_STR(cmd(CMD_STOP, 0), NULL);
    restart(false);
    CHECK_STR(state(), "SAFE_SHUTDOWN");

    start_manual();
    in.pump_amps = 3.5f;
    CHECK_STR(pump_on(5), NULL);
    run(1000);
    restart(false);
    CHECK(has("pump_overcurrent"));

    /* 55 s of pump time used. 10 s are asked, 5 s are left. */
    start_manual();
    CHECK_STR(config("pump_daily_s", 55), NULL);
    for (int i = 0; i < 6; i++) {
        CHECK_STR(pump_on(10), NULL);
        run(41000);
    }
    CHECK(pump_ms == 55000);
    restart(false);
    run(30000);
    CHECK_STR(cmd(CMD_MODE, MODE_MANUAL), NULL);
    CHECK_STR(pump_on(10), NULL);
    run(41000);
    CHECK(pump_ms == 5000);

    /* Reset during a pulse: a full soak follows, so it cannot pump again at once. */
    start();
    in.soil_pct = 30;
    run(61000);
    CHECK(out.pump);
    control_backup_t b = restart(true);
    CHECK(b.soak_left_ms == 600000);
    run(590000);
    CHECK(pump_ms == 0 && has("unexpected_reset"));
    CHECK_STR(state(), "AUTO_CONTROL");
    run(20000);
    CHECK(pump_ms == 2000);
    CHECK_STR(cmd(CMD_CLEAR_FAULTS, 0), NULL);
    CHECK(!has("unexpected_reset"));

    /* The same for a manual run. The 24 hours go on too. */
    start_manual();
    run(HOUR);
    CHECK_STR(cmd(CMD_MODE, MODE_MANUAL), NULL);
    CHECK_STR(pump_on(5), NULL);
    run(1000);
    b = restart(false);
    CHECK(b.soak_left_ms == 600000);
    b = restart(false);
    CHECK(b.window_left_ms == 23 * HOUR - 1000);
    start();
    in.soil_pct = 30;
    run(63000);

    /* Reset in the middle of a soak: the rest of it is still waited for. */
    run(300000);
    b = restart(false);
    CHECK(b.soak_left_ms > 200000 && b.soak_left_ms < 400000);

    /* A pump that pulls the supply down resets the STM32 at every pulse. */
    for (int32_t soak_s = 600; soak_s <= 3600; soak_s += 3000) {
        start();
        s.soak_s = soak_s;
        control_init(&c, &s, false, NULL, false);
        in.soil_pct = 30;
        for (int i = 0; i < 3; i++) {
            CHECK_STR(state(), "INIT");
            while (!out.pump) {
                run(20);
            }
            out.pump = false;
            restart(true);
        }
        CHECK_STR(state(), "SAFE_SHUTDOWN");
    }

    /* Three unexpected resets in a short time. */
    start();
    restart(true);
    run(MINUTE);
    restart(true);
    CHECK_STR(state(), "INIT");
    run(MINUTE);
    restart(true);
    CHECK_STR(state(), "SAFE_SHUTDOWN");
    CHECK_STR(cmd(CMD_CLEAR_FAULTS, 0), NULL);
    restart(true);
    CHECK_STR(state(), "INIT");             /* clearing starts the count again */

    /* Three within 32 or 80 minutes are not enough. */
    start();
    for (int i = 0; i < 3; i++) {
        restart(true);
        run(16 * MINUTE);
    }
    CHECK_STR(state(), "AUTO_CONTROL");
    start();
    for (int i = 0; i < 3; i++) {
        restart(true);
        run(40 * MINUTE);
    }
    CHECK_STR(state(), "AUTO_CONTROL");

    /* Expected resets, such as the reset button, do not count. */
    start();
    for (int i = 0; i < 5; i++) {
        restart(false);
    }
    CHECK_STR(state(), "INIT");
}

int main(void)
{
    test_modes();
    test_manual_lights_and_fan();
    test_manual_pump();
    test_pump_always_rests();
    test_daily_limit();
    test_automatic_watering();
    test_low_water();
    test_overcurrent();
    test_heat_and_lost_sensors();
    test_time_of_day();
    test_stop();
    test_ids();
    test_link();
    test_settings_commands();
    test_report();
    test_restarts();
    TEST_END();
}
