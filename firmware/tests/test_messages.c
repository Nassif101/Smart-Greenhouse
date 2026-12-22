/*
 * test_messages.c - Lines from the ESP32 become commands, reports become lines.
 */
#include "messages.h"
#include "serial.h"
#include "test.h"

static command_t c;

static const char *parse(const char *line)
{
    return messages_parse(line, &c);
}

/* Collects what the message functions send. */
static char sent_lines[30][LINE_MAX_LEN + 1];
static int sent_count;
static int fail_after = 1000;

static bool collect(const char *line)
{
    if (sent_count >= fail_after) {
        return false;
    }
    snprintf(sent_lines[sent_count], sizeof sent_lines[0], "%s", line);
    sent_count++;
    return true;
}

static bool sent(const char *line)
{
    for (int i = 0; i < sent_count; i++) {
        if (strcmp(sent_lines[i], line) == 0) {
            return true;
        }
    }
    return false;
}

static void test_commands(void)
{
    CHECK_STR(parse("{\"type\":\"command\",\"id\":55,\"target\":\"pump1\",\"state\":\"on\",\"duration_s\":10}"), NULL);
    CHECK(c.kind == CMD_PUMP && c.has_id && c.id == 55 && c.on && c.value == 10);
    CHECK_STR(parse("{\"type\":\"command\",\"id\":55,\"target\":\"pump1\",\"state\":\"off\"}"), NULL);
    CHECK(c.kind == CMD_PUMP && !c.on);

    CHECK_STR(parse("{\"type\":\"command\",\"id\":56,\"target\":\"led1\",\"brightness_percent\":60,\"ramp_time_s\":5}"), NULL);
    CHECK(c.kind == CMD_LED && c.led == 0 && c.value == 60 && c.ramp_s == 5);
    CHECK_STR(parse("{\"type\":\"command\",\"id\":56,\"target\":\"led2\",\"brightness_percent\":60}"), NULL);
    CHECK(c.kind == CMD_LED && c.led == 1 && c.ramp_s == 0);

    CHECK_STR(parse("{\"type\":\"command\",\"id\":57,\"target\":\"fan1\",\"speed_percent\":70}"), NULL);
    CHECK(c.kind == CMD_FAN && c.value == 70);

    CHECK_STR(parse("{\"type\":\"command\",\"id\":58,\"target\":\"mode\",\"value\":\"auto\"}"), NULL);
    CHECK(c.kind == CMD_MODE && c.value == MODE_AUTO);
    CHECK_STR(parse("{\"type\":\"command\",\"id\":58,\"target\":\"mode\",\"value\":\"manual\"}"), NULL);
    CHECK(c.kind == CMD_MODE && c.value == MODE_MANUAL);
    CHECK_STR(parse("{\"type\":\"command\",\"id\":58,\"target\":\"mode\",\"value\":\"idle\"}"), NULL);
    CHECK(c.kind == CMD_MODE && c.value == MODE_IDLE);

    CHECK_STR(parse("{\"type\":\"command\",\"id\":59,\"target\":\"config\",\"name\":\"soil_dry\",\"value\":35}"), NULL);
    CHECK(c.kind == CMD_CONFIG && c.value == 35);
    CHECK_STR(c.name, "soil_dry");
    CHECK_STR(parse("{\"type\":\"command\",\"id\":60,\"target\":\"system\",\"action\":\"stop\"}"), NULL);
    CHECK(c.kind == CMD_STOP);
    CHECK_STR(parse("{\"type\":\"command\",\"target\":\"system\",\"action\":\"stop\"}"), NULL);
    CHECK(c.kind == CMD_STOP && !c.has_id);
    CHECK_STR(parse("{\"type\":\"command\",\"id\":61,\"target\":\"system\",\"action\":\"clear_faults\"}"), NULL);
    CHECK(c.kind == CMD_CLEAR_FAULTS);

    CHECK_STR(parse("{\"type\":\"network\",\"ethernet\":\"up\",\"mqtt\":\"up\",\"local_s\":51234}"), NULL);
    CHECK(c.kind == CMD_NETWORK && c.mqtt_up && c.local_s == 51234);
    CHECK_STR(parse("{\"type\":\"network\",\"ethernet\":\"up\",\"mqtt\":\"down\"}"), NULL);
    CHECK(c.kind == CMD_NETWORK && !c.mqtt_up && c.local_s == -1);

    /* The order and extra spaces do not matter, and unknown keys are ignored. */
    CHECK_STR(parse(" { \"speed_percent\" : 70 , \"x\":{\"id\":1,\"y\":[2,3]}, \"id\" : 4294967295,"
                    "\"target\":\"fan1\",\"type\":\"command\" } \r\n"), NULL);
    CHECK(c.kind == CMD_FAN && c.value == 70 && c.has_id && c.id == 4294967295U);

    /* The first of two equal keys counts. The ESP32 relies on this: it puts the real
     * target first. A longer key is a different key. */
    CHECK_STR(parse("{\"type\":\"command\",\"target\":\"fan1\",\"id_x\":5,\"id\":6,\"speed_percent\":7,"
                    "\"speed_percent\":8,\"target\":\"pump1\",\"type\":\"network\"}"), NULL);
    CHECK(c.kind == CMD_FAN && c.id == 6 && c.value == 7);
}

static void test_bad_commands(void)
{
    CHECK_STR(parse("{\"type\":\"command\",\"id\":1,\"target\":\"pump1\",\"state\":\"on\"}"), "missing_field");
    CHECK(c.has_id && c.id == 1);               /* the answer needs the id */
    CHECK_STR(parse("{\"type\":\"command\",\"id\":1,\"target\":\"pump1\"}"), "missing_field");
    CHECK_STR(parse("{\"type\":\"command\",\"id\":1,\"target\":\"pump1\",\"state\":\"maybe\"}"), "out_of_range");
    CHECK_STR(parse("{\"type\":\"command\",\"id\":1,\"target\":\"led1\"}"), "missing_field");
    CHECK_STR(parse("{\"type\":\"command\",\"id\":1,\"target\":\"led1\",\"brightness_percent\":5,\"ramp_time_s\":0.5}"), "out_of_range");
    CHECK_STR(parse("{\"type\":\"command\",\"id\":1,\"target\":\"fan1\"}"), "missing_field");
    CHECK_STR(parse("{\"type\":\"command\",\"id\":1,\"target\":\"mode\",\"value\":\"party\"}"), "out_of_range");
    CHECK_STR(parse("{\"type\":\"command\",\"id\":1,\"target\":\"mode\",\"value\":1}"), "out_of_range");
    CHECK_STR(parse("{\"type\":\"command\",\"id\":1,\"target\":\"mode\"}"), "missing_field");
    CHECK_STR(parse("{\"type\":\"command\",\"id\":1,\"target\":\"config\",\"value\":3}"), "missing_field");
    CHECK_STR(parse("{\"type\":\"command\",\"id\":1,\"target\":\"config\",\"name\":\"soil_dry\"}"), "missing_field");
    CHECK_STR(parse("{\"type\":\"command\",\"id\":1,\"target\":\"config\",\"name\":5,\"value\":3}"), "missing_field");
    CHECK_STR(parse("{\"type\":\"command\",\"id\":1,\"target\":\"system\",\"action\":\"explode\"}"), "out_of_range");
    CHECK_STR(parse("{\"type\":\"command\",\"id\":1,\"target\":\"pump9\"}"), "unknown_target");
    CHECK(c.id == 1);
    CHECK_STR(parse("{\"type\":\"command\",\"id\":1}"), "missing_field");
    CHECK_STR(parse("{\"id\":1}"), "missing_field");
    CHECK_STR(parse("{\"type\":\"other\",\"id\":1}"), "unknown_target");

    /* A name that is too long must not become a valid one when it is cut off. */
    CHECK_STR(parse("{\"type\":\"command\",\"id\":1,\"target\":\"pump1_and_a_very_long_tail\"}"), "unknown_target");
    CHECK_STR(parse("{\"type\":\"command\",\"id\":1,\"target\":\"config\",\"name\":\"soil_dry_and_a_very_long_tail\",\"value\":3}"), NULL);
    CHECK(strlen(c.name) == sizeof c.name - 1);

    static const char *const bad_numbers[] = {
        "7.5", "99999999999", "-99999999999", "99999999999999999999999", "2147483648",
        "7e1", "0x10", "7a", "-", "\"70\"", "true", "null", "[70]", "{}",
    };
    for (size_t i = 0; i < sizeof bad_numbers / sizeof bad_numbers[0]; i++) {
        char line[128];
        snprintf(line, sizeof line, "{\"type\":\"command\",\"id\":1,\"target\":\"fan1\",\"speed_percent\":%s}",
                 bad_numbers[i]);
        CHECK_STR(parse(line), "out_of_range");
    }
    CHECK_STR(parse("{\"type\":\"command\",\"id\":1,\"target\":\"fan1\",\"speed_percent\":-2147483648}"), NULL);
    CHECK(c.value == INT32_MIN);

    CHECK_STR(parse("{\"type\":\"command\",\"id\":-1,\"target\":\"fan1\",\"speed_percent\":7}"), NULL);
    CHECK(!c.has_id);
    CHECK_STR(parse("{\"type\":\"command\",\"id\":4294967296,\"target\":\"fan1\",\"speed_percent\":7}"), NULL);
    CHECK(!c.has_id);
}

static void test_invalid_json(void)
{
    static const char *const bad[] = {
        "", "hello", "{", "}", "[]", "\"x\"", "5", "{\"type\":\"command\",\"id\":1,",
        "{\"type\" \"command\"}", "{\"type\"}", "{\"type\":}", "{\"type\":\"command\" \"id\":1}",
        "{\"type\":\"command\",\"id\":1}}", "{\"id\":1}{\"id\":2}", "{\"id\":1} x",
        "{\"id\":1]", "{1:2}", "{\"id\":1,2}", "{\"id\":1},", "{\"id\":1}\"x\":2",
        "{\"type\":command}",
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        const char *reason = parse(bad[i]);
        CHECK_STR(reason, "invalid_json");
        CHECK(!c.has_id);
        if (reason == NULL || strcmp(reason, "invalid_json") != 0) {
            printf("    for: %s\n", bad[i]);
        }
    }
    /* More values than the parser has room for. */
    char many[LINE_MAX_LEN + 1] = "{\"a\":[";
    for (int i = 0; i < 40; i++) {
        strcat(many, "1,");
    }
    strcat(many, "1]}");
    CHECK_STR(parse(many), "invalid_json");
}

static line_reader_t reader;

/* Feeds a text and returns the last result that was not LINE_NONE. */
static line_result_t feed(const char *text, size_t len)
{
    line_result_t last = LINE_NONE;
    for (size_t i = 0; i < len; i++) {
        line_result_t r = line_feed(&reader, text[i]);
        last = (r != LINE_NONE) ? r : last;
    }
    return last;
}

static void test_lines(void)
{
    CHECK(feed("hel", 3) == LINE_NONE);
    CHECK(feed("lo\n", 3) == LINE_READY);
    CHECK_STR(reader.text, "hello");
    CHECK(feed("\n\r\n\n", 4) == LINE_NONE);            /* empty lines */
    CHECK(feed("one\r", 4) == LINE_READY);              /* Enter in tio sends only this */
    CHECK_STR(reader.text, "one");
    CHECK(feed("\0\0x\ty\n", 6) == LINE_READY);         /* noise while a board starts */
    CHECK_STR(reader.text, "x y");                      /* 1<tab>0 must not become 10 */

    /* 300 characters that end in a stop command: its tail must not count as a command. */
    const char *stop = "{\"type\":\"command\",\"target\":\"system\",\"action\":\"stop\"}";
    char line[400];
    memset(line, 'x', sizeof line);
    memcpy(line + 300 - strlen(stop), stop, strlen(stop));
    CHECK(feed(line, 300) == LINE_NONE);
    CHECK(feed("\n", 1) == LINE_TOO_LONG);
    CHECK(feed("good\n", 5) == LINE_READY);
    CHECK_STR(reader.text, "good");

    memset(line, 'x', sizeof line);
    line[256] = '\n';
    CHECK(feed(line, 257) == LINE_READY && strlen(reader.text) == 256);
    line[256] = 'x';
    line[257] = '\n';
    CHECK(feed(line, 258) == LINE_TOO_LONG);

    /* serial.c puts a newline where a character was lost. Wherever that is, neither piece
     * may count as a command. */
    const char *whole = "{\"type\":\"command\",\"id\":59,\"target\":\"config\",\"name\":\"soak_s\",\"value\":600}";
    CHECK_STR(parse(whole), NULL);
    for (size_t cut = 0; cut < strlen(whole); cut++) {
        snprintf(line, sizeof line, "%s", whole);
        line[cut] = '\0';
        CHECK(parse(line) != NULL);
        CHECK(parse(line + cut + 1) != NULL);
    }
}

static void test_ack(void)
{
    char b[LINE_MAX_LEN + 1];
    messages_ack(b, sizeof b, true, 55, NULL);
    CHECK_STR(b, "{\"type\":\"ack\",\"id\":55,\"status\":\"accepted\"}");
    messages_ack(b, sizeof b, true, 4294967295U, "low_water_level");
    CHECK_STR(b, "{\"type\":\"ack\",\"id\":4294967295,\"status\":\"rejected\",\"reason\":\"low_water_level\"}");
    messages_ack(b, sizeof b, false, 0, "invalid_json");
    CHECK_STR(b, "{\"type\":\"ack\",\"status\":\"rejected\",\"reason\":\"invalid_json\"}");
}

static report_t sample(void)
{
    report_t r = {.state = "AUTO_CONTROL", .mode = MODE_AUTO, .uptime_s = 3601};
    r.in = (inputs_t){.air_c = 24.7f, .humidity_pct = 61, .lux = 7900, .soil_pct = 48,
                      .soil_raw = 38000, .soil_ok = true, .water_present = true};
    r.out = (outputs_t){.led_pct = {60, 0}, .fan_pct = 40.1f};
    settings_defaults(&r.settings);
    return r;
}

static void test_sensors(void)
{
    report_t r = sample();
    sent_count = 0;
    CHECK(messages_sensors(&r, collect));
    CHECK(sent_count == 5);
    CHECK(sent("{\"type\":\"sensor\",\"name\":\"air_temperature\",\"value\":24.7,\"unit\":\"C\",\"status\":\"ok\"}"));
    CHECK(sent("{\"type\":\"sensor\",\"name\":\"air_humidity\",\"value\":61.0,\"unit\":\"%\",\"status\":\"ok\"}"));
    CHECK(sent("{\"type\":\"sensor\",\"name\":\"light_lux\",\"value\":7900.0,\"unit\":\"lx\",\"status\":\"ok\"}"));
    CHECK(sent("{\"type\":\"sensor\",\"name\":\"soil_moisture/zone1\",\"value\":48.0,\"unit\":\"%\",\"raw\":38000,\"status\":\"ok\"}"));
    CHECK(sent("{\"type\":\"sensor\",\"name\":\"water_level\",\"status\":\"ok\"}"));

    const struct { float value; const char *text; } values[] = {
        {-0.5f, "\"value\":-0.5,"}, {-0.04f, "\"value\":0.0,"}, {-10.26f, "\"value\":-10.3,"},
        {0.96f, "\"value\":1.0,"},  {9.94f, "\"value\":9.9,"},
    };
    for (size_t i = 0; i < sizeof values / sizeof values[0]; i++) {
        r.in.air_c = values[i].value;
        sent_count = 0;
        CHECK(messages_sensors(&r, collect));
        CHECK(strstr(sent_lines[0], values[i].text) != NULL);
    }
    r.in.lux = 212662464.0f;                    /* the most the light sensor can give */
    sent_count = 0;
    CHECK(messages_sensors(&r, collect));
    CHECK(sent("{\"type\":\"sensor\",\"name\":\"light_lux\",\"value\":212662464.0,\"unit\":\"lx\",\"status\":\"ok\"}"));

    r.faults = (1U << FAULT_AIR_SENSOR) | (1U << FAULT_LIGHT_SENSOR) | (1U << FAULT_SOIL_SENSOR) |
               (1U << FAULT_LOW_WATER);
    sent_count = 0;
    CHECK(messages_sensors(&r, collect));
    CHECK(sent("{\"type\":\"sensor\",\"name\":\"air_temperature\",\"status\":\"failed\"}"));
    CHECK(sent("{\"type\":\"sensor\",\"name\":\"air_humidity\",\"status\":\"failed\"}"));
    CHECK(sent("{\"type\":\"sensor\",\"name\":\"light_lux\",\"status\":\"failed\"}"));
    CHECK(sent("{\"type\":\"sensor\",\"name\":\"soil_moisture/zone1\",\"raw\":38000,\"status\":\"failed\"}"));
    CHECK(sent("{\"type\":\"sensor\",\"name\":\"water_level\",\"status\":\"low\"}"));

    /* Each fault marks only its own sensor. */
    const struct { int fault; const char *name; } own[] = {
        {FAULT_LIGHT_SENSOR, "light_lux"}, {FAULT_SOIL_SENSOR, "soil_moisture/zone1"},
        {FAULT_LOW_WATER, "water_level"},
    };
    for (size_t i = 0; i < sizeof own / sizeof own[0]; i++) {
        r.faults = 1U << own[i].fault;
        sent_count = 0;
        CHECK(messages_sensors(&r, collect));
        for (int k = 0; k < sent_count; k++) {
            bool ok = strstr(sent_lines[k], "\"status\":\"ok\"") != NULL;
            CHECK(ok == (strstr(sent_lines[k], own[i].name) == NULL));
        }
    }

    sent_count = 0;
    CHECK(messages_heartbeat(&r, collect));
    CHECK(sent_count == 1 && sent("{\"type\":\"heartbeat\",\"uptime_s\":3601}"));
}

static void test_changes(void)
{
    report_t last = sample(), now = sample();
    sent_count = 0;
    CHECK(messages_changes(&now, &last, false, collect));
    CHECK(sent_count == 0);
    now.out.fan_pct = 40.3f;                    /* still 40 % */
    now.in.air_c = 30;                          /* sensors have their own timing */
    CHECK(messages_changes(&now, &last, false, collect));
    CHECK(sent_count == 0);

    CHECK(messages_changes(&now, &last, true, collect));
    CHECK(sent_count == 21);                    /* 4 actuators, faults, status, 15 settings */
    CHECK(sent("{\"type\":\"actuator\",\"name\":\"pump1\",\"state\":\"off\",\"status\":\"ok\"}"));
    CHECK(sent("{\"type\":\"actuator\",\"name\":\"led1\",\"brightness_percent\":60,\"status\":\"ok\"}"));
    CHECK(sent("{\"type\":\"actuator\",\"name\":\"led2\",\"brightness_percent\":0,\"status\":\"ok\"}"));
    CHECK(sent("{\"type\":\"actuator\",\"name\":\"fan1\",\"speed_percent\":40,\"status\":\"ok\"}"));
    CHECK(sent("{\"type\":\"faults\",\"active\":[]}"));
    CHECK(sent("{\"type\":\"status\",\"state\":\"AUTO_CONTROL\",\"mode\":\"auto\"}"));
    CHECK(sent("{\"type\":\"config\",\"name\":\"soil_dry\",\"value\":35}"));
    CHECK(sent("{\"type\":\"config\",\"name\":\"humidity_max\",\"value\":80}"));

    /* Each change is one line. */
    now = sample();
    now.out.pump = true;
    now.out.led_pct[1] = 7;
    now.faults = (1U << FAULT_LOW_WATER) | (1U << FAULT_COMM_TIMEOUT);
    now.mode = MODE_MANUAL;
    now.settings.fan_min = 45;
    sent_count = 0;
    CHECK(messages_changes(&now, &last, false, collect));
    CHECK(sent_count == 5);
    CHECK(sent("{\"type\":\"actuator\",\"name\":\"pump1\",\"state\":\"on\",\"status\":\"ok\"}"));
    CHECK(sent("{\"type\":\"actuator\",\"name\":\"led2\",\"brightness_percent\":7,\"status\":\"ok\"}"));
    CHECK(sent("{\"type\":\"faults\",\"active\":[\"low_water_level\",\"comm_timeout\"]}"));
    CHECK(sent("{\"type\":\"status\",\"state\":\"AUTO_CONTROL\",\"mode\":\"manual\"}"));
    CHECK(sent("{\"type\":\"config\",\"name\":\"fan_min\",\"value\":45}"));

    last = now;
    now.state = "SAFE_SHUTDOWN";
    now.mode = MODE_IDLE;
    sent_count = 0;
    CHECK(messages_changes(&now, &last, false, collect));
    CHECK(sent_count == 1 && sent("{\"type\":\"status\",\"state\":\"SAFE_SHUTDOWN\",\"mode\":\"idle\"}"));
    last = now;
    now.state = "IDLE";
    sent_count = 0;
    CHECK(messages_changes(&now, &last, false, collect));
    CHECK(sent_count == 1 && sent("{\"type\":\"status\",\"state\":\"IDLE\",\"mode\":\"idle\"}"));

    /* The longest line there is: all faults at once. It must arrive whole. */
    last = now;
    now.faults = (1U << FAULT_COUNT) - 1U;
    sent_count = 0;
    CHECK(messages_changes(&now, &last, false, collect));
    CHECK(sent_count == 1 && strlen(sent_lines[0]) > 200);
    CHECK(strstr(sent_lines[0], "\"unexpected_reset\",\"settings_invalid\"]}") != NULL);

    /* One change of each kind: one line, or false if there is no room for it. */
    report_t changes[7];
    for (int i = 0; i < 7; i++) {
        changes[i] = sample();
    }
    changes[0].out.pump = true;
    changes[1].out.led_pct[0] = 61;
    changes[2].out.led_pct[1] = 1;
    changes[3].out.fan_pct = 41;
    changes[4].faults = 1;
    changes[5].mode = MODE_IDLE;
    changes[6].settings.soak_s = 700;
    last = sample();
    for (int i = 0; i < 7; i++) {
        sent_count = 0;
        fail_after = 1000;
        CHECK(messages_changes(&changes[i], &last, false, collect) && sent_count == 1);
        sent_count = 0;
        fail_after = 0;
        CHECK(!messages_changes(&changes[i], &last, false, collect));
    }

    /* No room in the middle: stop, and say so. */
    sent_count = 0;
    fail_after = 3;
    CHECK(!messages_changes(&now, &last, true, collect));
    CHECK(sent_count == 3);
    sent_count = 0;
    CHECK(!messages_sensors(&now, collect));
    fail_after = 0;
    sent_count = 0;
    CHECK(!messages_heartbeat(&now, collect));
    fail_after = 1000;
}

static size_t sent_bytes;

static bool count_bytes(const char *line)
{
    sent_bytes += strlen(line) + 1;
    return true;
}

/* The link task starts a full report only when the buffer is empty. Then everything it
 * can send in one pass must fit, or it would start again and again. */
static void test_everything_fits(void)
{
    report_t r = {.state = "MANUAL_CONTROL", .mode = MODE_MANUAL, .faults = (1U << FAULT_COUNT) - 1U,
                  .out = {.pump = false, .led_pct = {100, 100}, .fan_pct = 100},
                  .in = {.air_c = -10.5f, .humidity_pct = 99.9f, .lux = 100000.0f, .soil_pct = 100,
                         .soil_raw = 65535, .soil_ok = true},
                  .uptime_s = UINT32_MAX};
    settings_defaults(&r.settings);
    CHECK(messages_changes(&r, &r, true, count_bytes));
    CHECK(messages_sensors(&r, count_bytes));
    CHECK(messages_heartbeat(&r, count_bytes));
    for (int i = 0; i < 16; i++) {
        char line[LINE_MAX_LEN + 1];
        messages_ack(line, sizeof line, true, UINT32_MAX, "watering_ineffective");
        count_bytes(line);
    }
    CHECK(sent_bytes > 1000 && sent_bytes < SERIAL_TX_SIZE);
    printf("a full report has %zu bytes\n", sent_bytes);
}

int main(void)
{
    test_everything_fits();
    test_commands();
    test_bad_commands();
    test_invalid_json();
    test_lines();
    test_ack();
    test_sensors();
    test_changes();
    TEST_END();
}
