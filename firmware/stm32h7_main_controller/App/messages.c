/*
 * messages.c - See messages.h. The formats are in the design document, "Messages".
 */
#include "messages.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "json.h"

/* In the order of run_mode_t. */
static const char *const mode_words[] = {"auto", "manual", "idle"};
#define MODE_COUNT 3

/* ---- Receiving ---- */

line_result_t line_feed(line_reader_t *r, char ch)
{
    if (ch == '\n' || ch == '\r') {     /* Enter in a terminal program sends '\r' */
        line_result_t result = r->skipping ? LINE_TOO_LONG : r->len > 0U ? LINE_READY : LINE_NONE;
        r->text[r->len] = '\0';
        r->len = 0U;
        r->skipping = false;
        return result;
    }
    if ((unsigned char)ch < ' ') {
        if (r->len == 0U) {
            return LINE_NONE;           /* noise while a board starts */
        }
        ch = ' ';
    }
    if (r->len == LINE_MAX_LEN) {
        r->skipping = true;
    } else {
        r->text[r->len++] = ch;
    }
    return LINE_NONE;
}

/* The two readers below return NULL if the value is fine, otherwise the reason. */

static const char *read_int(const json_t *j, const char *key, int32_t *out)
{
    if (json_int(j, key, out)) {
        return NULL;
    }
    return (json_find(j, key) != NULL) ? "out_of_range" : "missing_field";
}

/* The value must be one of the words. out becomes its position in the list. */
static const char *read_word(const json_t *j, const char *key, const char *const words[],
                             int count, int32_t *out)
{
    char text[24];
    if (json_find(j, key) == NULL) {
        return "missing_field";
    }
    if (json_string(j, key, text, sizeof text)) {
        for (int i = 0; i < count; i++) {
            if (strcmp(text, words[i]) == 0) {
                *out = i;
                return NULL;
            }
        }
    }
    return "out_of_range";
}

static const char *parse_pump(const json_t *j, command_t *out)
{
    static const char *const words[] = {"off", "on"};
    int32_t on = 0;
    out->kind = CMD_PUMP;
    const char *reason = read_word(j, "state", words, 2, &on);
    out->on = on == 1;
    if (reason == NULL && out->on) {
        reason = read_int(j, "duration_s", &out->value);
    }
    return reason;
}

static const char *parse_led(const json_t *j, int led, command_t *out)
{
    out->kind = CMD_LED;
    out->led = led;
    const char *reason = read_int(j, "brightness_percent", &out->value);
    if (reason == NULL && json_find(j, "ramp_time_s") != NULL) {
        reason = read_int(j, "ramp_time_s", &out->ramp_s);
    }
    return reason;
}

static const char *parse_config(const json_t *j, command_t *out)
{
    out->kind = CMD_CONFIG;
    if (!json_string(j, "name", out->name, sizeof out->name)) {
        return "missing_field";
    }
    return read_int(j, "value", &out->value);
}

static const char *parse_system(const json_t *j, command_t *out)
{
    static const char *const words[] = {"stop", "clear_faults"};
    int32_t action = 0;
    const char *reason = read_word(j, "action", words, 2, &action);
    out->kind = (action == 0) ? CMD_STOP : CMD_CLEAR_FAULTS;
    return reason;
}

static void parse_network(const json_t *j, command_t *out)
{
    char mqtt[8] = "";
    out->kind = CMD_NETWORK;
    (void)json_string(j, "mqtt", mqtt, sizeof mqtt);
    out->mqtt_up = strcmp(mqtt, "up") == 0;
    if (!json_int(j, "local_s", &out->local_s)) {
        out->local_s = -1;
    }
}

const char *messages_parse(const char *line, command_t *out)
{
    json_t j;
    char type[12];
    char target[12];

    *out = (command_t){0};
    if (!json_parse(&j, line, strlen(line))) {
        return "invalid_json";
    }
    out->has_id = json_uint(&j, "id", &out->id);

    if (!json_string(&j, "type", type, sizeof type)) {
        return "missing_field";
    }
    if (strcmp(type, "network") == 0) {
        parse_network(&j, out);
        return NULL;
    }
    if (strcmp(type, "command") != 0) {
        return "unknown_target";
    }

    if (!json_string(&j, "target", target, sizeof target)) {
        return "missing_field";
    }
    if (strcmp(target, "pump1") == 0) {
        return parse_pump(&j, out);
    }
    if (strcmp(target, "led1") == 0) {
        return parse_led(&j, 0, out);
    }
    if (strcmp(target, "led2") == 0) {
        return parse_led(&j, 1, out);
    }
    if (strcmp(target, "fan1") == 0) {
        out->kind = CMD_FAN;
        return read_int(&j, "speed_percent", &out->value);
    }
    if (strcmp(target, "mode") == 0) {
        out->kind = CMD_MODE;
        return read_word(&j, "value", mode_words, MODE_COUNT, &out->value);
    }
    if (strcmp(target, "config") == 0) {
        return parse_config(&j, out);
    }
    if (strcmp(target, "system") == 0) {
        return parse_system(&j, out);
    }
    return "unknown_target";
}

/* ---- Sending ---- */

/* Works like printf, but the result goes to send(). */
static bool send_format(send_line_t send, const char *format, ...)
{
    char line[LINE_MAX_LEN + 1];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof line, format, args);
    va_end(args);
    return send(line);
}

void messages_ack(char *buf, size_t size, bool has_id, uint32_t id, const char *reason)
{
    char id_text[20] = "";
    if (has_id) {
        snprintf(id_text, sizeof id_text, "\"id\":%lu,", (unsigned long)id);
    }
    if (reason == NULL) {
        snprintf(buf, size, "{\"type\":\"ack\",%s\"status\":\"accepted\"}", id_text);
    } else {
        snprintf(buf, size, "{\"type\":\"ack\",%s\"status\":\"rejected\",\"reason\":\"%s\"}",
                 id_text, reason);
    }
}

typedef struct {
    char text[16];
} decimal_t;

/* One decimal place, such as -0.5. The STM32's small C library cannot print %f. */
static decimal_t decimal(float value)
{
    decimal_t d;
    long tenths = lroundf(value * 10.0f);
    snprintf(d.text, sizeof d.text, "%s%ld.%ld", (tenths < 0) ? "-" : "", labs(tenths) / 10,
             labs(tenths) % 10);
    return d;
}

static bool send_value(send_line_t send, const char *name, float value, const char *unit, bool failed)
{
    if (failed) {
        return send_format(send, "{\"type\":\"sensor\",\"name\":\"%s\",\"status\":\"failed\"}", name);
    }
    return send_format(send, "{\"type\":\"sensor\",\"name\":\"%s\",\"value\":%s,\"unit\":\"%s\","
                             "\"status\":\"ok\"}", name, decimal(value).text, unit);
}

/* The raw value is always sent, because calibration needs it, and the sensor counts
 * as failed until it is calibrated. */
static bool send_soil(send_line_t send, const report_t *now, bool failed)
{
    if (failed) {
        return send_format(send, "{\"type\":\"sensor\",\"name\":\"soil_moisture/zone1\",\"raw\":%u,"
                                 "\"status\":\"failed\"}", now->in.soil_raw);
    }
    return send_format(send, "{\"type\":\"sensor\",\"name\":\"soil_moisture/zone1\",\"value\":%s,"
                             "\"unit\":\"%%\",\"raw\":%u,\"status\":\"ok\"}",
                       decimal(now->in.soil_pct).text, now->in.soil_raw);
}

static bool has(const report_t *r, int fault)
{
    return ((r->faults >> fault) & 1U) != 0U;
}

bool messages_sensors(const report_t *now, send_line_t send)
{
    const inputs_t *in = &now->in;
    bool air_failed = has(now, FAULT_AIR_SENSOR);

    return send_value(send, "air_temperature", in->air_c, "C", air_failed) &&
           send_value(send, "air_humidity", in->humidity_pct, "%", air_failed) &&
           send_value(send, "light_lux", in->lux, "lx", has(now, FAULT_LIGHT_SENSOR)) &&
           send_soil(send, now, has(now, FAULT_SOIL_SENSOR)) &&
           send_format(send, "{\"type\":\"sensor\",\"name\":\"water_level\",\"status\":\"%s\"}",
                       has(now, FAULT_LOW_WATER) ? "low" : "ok");
}

bool messages_heartbeat(const report_t *now, send_line_t send)
{
    return send_format(send, "{\"type\":\"heartbeat\",\"uptime_s\":%lu}", (unsigned long)now->uptime_s);
}

static bool send_faults(send_line_t send, uint32_t faults)
{
    char list[LINE_MAX_LEN] = "";
    size_t len = 0U;
    for (int i = 0; i < FAULT_COUNT; i++) {
        if (((faults >> i) & 1U) != 0U) {
            len += (size_t)snprintf(list + len, sizeof list - len, "%s\"%s\"", (len > 0U) ? "," : "",
                                    control_fault_name(i));
        }
    }
    return send_format(send, "{\"type\":\"faults\",\"active\":[%s]}", list);
}

bool messages_changes(const report_t *now, const report_t *last, bool all, send_line_t send)
{
    if ((all || now->out.pump != last->out.pump) &&
        !send_format(send, "{\"type\":\"actuator\",\"name\":\"pump1\",\"state\":\"%s\",\"status\":\"ok\"}",
                     now->out.pump ? "on" : "off")) {
        return false;
    }

    /* Whole percent only, so that a slow change is not a message every 20 ms. */
    for (int i = 0; i < 2; i++) {
        long pct = lroundf(now->out.led_pct[i]);
        if ((all || pct != lroundf(last->out.led_pct[i])) &&
            !send_format(send, "{\"type\":\"actuator\",\"name\":\"led%d\",\"brightness_percent\":%ld,"
                               "\"status\":\"ok\"}", i + 1, pct)) {
            return false;
        }
    }
    long fan = lroundf(now->out.fan_pct);
    if ((all || fan != lroundf(last->out.fan_pct)) &&
        !send_format(send, "{\"type\":\"actuator\",\"name\":\"fan1\",\"speed_percent\":%ld,"
                           "\"status\":\"ok\"}", fan)) {
        return false;
    }

    if ((all || now->faults != last->faults) && !send_faults(send, now->faults)) {
        return false;
    }
    if ((all || now->mode != last->mode || strcmp(now->state, last->state) != 0) &&
        !send_format(send, "{\"type\":\"status\",\"state\":\"%s\",\"mode\":\"%s\"}", now->state,
                     mode_words[now->mode])) {
        return false;
    }

    for (int i = 0; i < SETTING_COUNT; i++) {
        int32_t value = settings_get(&now->settings, i);
        if ((all || value != settings_get(&last->settings, i)) &&
            !send_format(send, "{\"type\":\"config\",\"name\":\"%s\",\"value\":%ld}", settings_name(i),
                         (long)value)) {
            return false;
        }
    }
    return true;
}
