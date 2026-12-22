/*
 * greenhouse_sim.c - Imitates the greenhouse, so that the dashboard works without hardware.
 *
 * Real:     the STM32's rules and messages (App/) and the ESP32's bridge.c
 * Imitated: soil, air, light and the tank, in greenhouse_step()
 *
 *   input:  <topic> <payload>                     as mosquitto_sub -v prints them
 *   output: <topic> TAB <1 = retained> TAB <payload>      run.sh publishes them
 */
#include <math.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "analog.h"
#include "bridge.h"
#include "control.h"
#include "messages.h"

#define STEP_MS      20
#define SENSORS_MS   5000
#define HEARTBEAT_MS 2000

#define RAW_DRY      52000      /* what the soil sensor would measure at 0 and 100 % */
#define RAW_WET      24000

static control_t control;

static uint32_t now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint32_t)(t.tv_sec * 1000 + t.tv_nsec / 1000000);
}

static int32_t local_s(void)
{
    time_t now = time(NULL);
    struct tm t;
    localtime_r(&now, &t);
    return t.tm_hour * 3600 + t.tm_min * 60 + t.tm_sec;
}

/* What the pump, lights and fan do to the greenhouse, and what the sensors then measure.
 * The numbers are invented. The soil dries much faster than real soil. */
static void greenhouse_step(const outputs_t *out, inputs_t *in)
{
    static float soil = 38.0f, air = 23.0f, humidity = 60.0f;
    const float dt = STEP_MS / 1000.0f;

    soil += ((out->pump ? 2.0f : 0.0f) - 0.02f) * dt;
    soil = fminf(fmaxf(soil, 0.0f), 100.0f);

    float leds = (out->led_pct[0] + out->led_pct[1]) / 200.0f;      /* 0 to 1 */
    float fan = out->fan_pct / 100.0f;
    float sun = fmaxf(0.0f, sinf(((float)local_s() / 3600.0f - 6.0f) / 14.0f * 3.1416f));

    air += (22.0f + 4.0f * sun + 5.0f * leds - 4.0f * fan - air) * dt / 60.0f;
    humidity += (55.0f + 0.4f * soil - 20.0f * fan - humidity) * dt / 60.0f;

    in->air_c = air;
    in->humidity_pct = humidity;
    in->lux = 6000.0f * sun + 9000.0f * leds;
    in->soil_raw = (uint16_t)((float)RAW_DRY - soil / 100.0f * (float)(RAW_DRY - RAW_WET));
    in->soil_ok = analog_soil_percent(in->soil_raw, control.settings.soil_raw_dry,
                                      control.settings.soil_raw_wet, &in->soil_pct);
    in->pump_amps = out->pump ? 1.0f : 0.0f;
    in->water_present = true;
}

/* A line from the STM32 on its way to MQTT. */
static bool send_line(const char *line)
{
    route_t route;
    if (bridge_route(line, &route)) {
        printf("%s\t%d\t%s\n", route.topic, route.retain, line);
    }
    return true;
}

/* A command from MQTT on its way to the STM32, and the answer. */
static void run_command(const char *topic, const char *payload)
{
    char line[LINE_SIZE];
    size_t len = strlen(payload);
    if (!bridge_command(topic, payload, len, line, sizeof line)) {
        bridge_reject(payload, len, "invalid_json", line, sizeof line);
        (void)send_line(line);
        return;
    }
    command_t cmd = {0};
    const char *reason = messages_parse(line, &cmd);
    if (reason == NULL) {
        reason = control_command(&control, &cmd);
    }
    messages_ack(line, sizeof line, cmd.has_id, cmd.id, reason);
    (void)send_line(line);
}

static void read_commands(void)
{
    static char text[512];
    static size_t len;
    struct pollfd input = {.fd = STDIN_FILENO, .events = POLLIN};

    while (poll(&input, 1, 0) > 0) {
        char ch;
        if (read(STDIN_FILENO, &ch, 1) != 1) {
            exit(0);                            /* no more input: mosquitto_sub has ended */
        }
        if (ch != '\n') {
            if (len < sizeof text - 1) {
                text[len++] = ch;
            }
            continue;
        }
        text[len] = '\0';
        len = 0;
        char *space = strchr(text, ' ');
        if (space != NULL) {
            *space = '\0';
            run_command(text, space + 1);
        }
    }
}

/* What the ESP32 tells the STM32 every 5 s. */
static void tell_time(void)
{
    char line[LINE_SIZE];
    command_t cmd = {0};
    bridge_network(line, sizeof line, true, true, local_s());
    if (messages_parse(line, &cmd) == NULL) {
        (void)control_command(&control, &cmd);
    }
}

int main(void)
{
    static report_t now, sent;
    inputs_t in = {0};
    outputs_t out = {0};

    settings_t settings;
    settings_defaults(&settings);
    settings.soil_raw_dry = RAW_DRY;            /* as after a calibration */
    settings.soil_raw_wet = RAW_WET;
    control_init(&control, &settings, false, NULL, false);
    setvbuf(stdout, NULL, _IOLBF, 0);           /* send each line at once */

    uint32_t start = now_ms();
    for (uint32_t ms = 0;; ms += STEP_MS) {
        while (now_ms() - start < ms) {
            usleep(1000);
        }
        read_commands();
        if (ms % SENSORS_MS == 0) {
            tell_time();
        }
        greenhouse_step(&out, &in);
        control_step(&control, &in, STEP_MS, &out);

        control_get_report(&control, &now);
        (void)messages_changes(&now, &sent, ms == 0, send_line);
        sent = now;
        if (ms % SENSORS_MS == 0) {
            (void)messages_sensors(&now, send_line);
        }
        if (ms % HEARTBEAT_MS == 0) {
            (void)messages_heartbeat(&now, send_line);
        }
    }
}
