/*
 * test_bridge.c - Lines from the STM32 get their MQTT topic, MQTT commands become lines.
 * The other side of each line is the STM32's own code, so both programs must agree.
 */
#include "bridge.h"
#include "json.h"
#include "messages.h"
#include "test.h"

static route_t r;
static char line[LINE_MAX_LEN + 1];

static bool command(const char *topic, const char *payload)
{
    return bridge_command(topic, payload, strlen(payload), line, sizeof line);
}

/* The value that the STM32 will find for this key in the line. */
static bool first_value(const char *key, const char *expected)
{
    json_t j;
    char value[40];
    return json_parse(&j, line, strlen(line)) && json_string(&j, key, value, sizeof value) &&
           strcmp(value, expected) == 0;
}

static bool route_is(const char *from_stm32, const char *topic, int qos, bool retain)
{
    return bridge_route(from_stm32, &r) && strcmp(r.topic, topic) == 0 && r.qos == qos &&
           r.retain == retain;
}

static void test_routes(void)
{
    CHECK(route_is("{\"type\":\"sensor\",\"name\":\"air_temperature\",\"value\":24.7,\"unit\":\"C\",\"status\":\"ok\"}",
                   "greenhouse/sensors/air_temperature", 0, false));
    CHECK(route_is("{\"type\":\"sensor\",\"name\":\"soil_moisture/zone1\",\"raw\":0,\"status\":\"failed\"}",
                   "greenhouse/sensors/soil_moisture/zone1", 0, false));
    CHECK(route_is("{\"type\":\"actuator\",\"name\":\"pump1\",\"state\":\"off\",\"status\":\"ok\"}",
                   "greenhouse/actuators/pump1", 1, true));
    CHECK(route_is("{\"type\":\"faults\",\"active\":[\"low_water_level\"]}",
                   "greenhouse/system/faults", 1, true));
    CHECK(route_is("{\"type\":\"status\",\"state\":\"IDLE\",\"mode\":\"idle\"}",
                   "greenhouse/system/status", 1, true));
    CHECK(route_is("{\"type\":\"heartbeat\",\"uptime_s\":2}", "greenhouse/system/heartbeat", 0, false));
    CHECK(route_is("{\"type\":\"config\",\"name\":\"soil_dry\",\"value\":35}",
                   "greenhouse/config/soil_dry", 1, true));
    CHECK(route_is("{\"type\":\"ack\",\"id\":55,\"status\":\"accepted\"}", "greenhouse/acks", 1, false));

    CHECK(!bridge_route("{\"type\":\"other\"}", &r));
    CHECK(!bridge_route("{\"name\":\"pump1\"}", &r));
    CHECK(!bridge_route("=== Smart greenhouse ===", &r));
    CHECK(!bridge_route("", &r));
    CHECK(!bridge_route("{\"type\":\"sensor\"}", &r));
    CHECK(!bridge_route("{\"type\":\"sensor\",\"name\":\"\"}", &r));
    /* "#" and "+" have a meaning in MQTT topics. */
    CHECK(!bridge_route("{\"type\":\"sensor\",\"name\":\"a/#\"}", &r));
    CHECK(!bridge_route("{\"type\":\"sensor\",\"name\":\"+\"}", &r));
    /* A name that does not fit is refused, not cut off. */
    CHECK(!bridge_route("{\"type\":\"config\",\"name\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}", &r));
}

static int lines, retained;

static bool count_routes(const char *from_stm32)
{
    CHECK(bridge_route(from_stm32, &r));
    lines++;
    retained += r.retain;
    return true;
}

/* Every line that the STM32 can send has a topic. */
static void test_stm32_lines(void)
{
    report_t report = {.state = "AUTO_CONTROL", .faults = (1U << FAULT_COUNT) - 1U};
    settings_defaults(&report.settings);

    CHECK(messages_changes(&report, &report, true, count_routes));
    CHECK(lines == 4 + 1 + 1 + SETTING_COUNT && retained == lines);
    lines = retained = 0;
    CHECK(messages_sensors(&report, count_routes));
    CHECK(messages_heartbeat(&report, count_routes));
    CHECK(lines == 5 + 1 && retained == 0);

    char ack[LINE_MAX_LEN + 1];
    messages_ack(ack, sizeof ack, true, 7, "low_water_level");
    CHECK(route_is(ack, "greenhouse/acks", 1, false));
}

static void test_commands(void)
{
    command_t c;

    CHECK(command("greenhouse/commands/pump1/set", "{\"id\":55,\"state\":\"on\",\"duration_s\":10}"));
    CHECK_STR(line, "{\"type\":\"command\",\"target\":\"pump1\",\"id\":55,\"state\":\"on\",\"duration_s\":10}");
    CHECK_STR(messages_parse(line, &c), NULL);
    CHECK(c.kind == CMD_PUMP && c.id == 55 && c.on && c.value == 10);

    /* The topic decides the target. The payload cannot change it. */
    CHECK(command("greenhouse/commands/pump1/set",
                  "{\"target\":\"system\",\"type\":\"network\",\"id\":1,\"state\":\"off\",\"action\":\"stop\"}"));
    CHECK(first_value("target", "pump1") && first_value("type", "command"));
    CHECK_STR(messages_parse(line, &c), NULL);
    CHECK(c.kind == CMD_PUMP && !c.on);

    /* It must stay one line, whatever the sender's line ends are. */
    CHECK(command("greenhouse/commands/fan1/set", " \r\n{\r\n\t\"id\": 2,\n  \"speed_percent\": 70\r}\n"));
    for (size_t i = 0; i < strlen(line); i++) {
        CHECK((unsigned char)line[i] >= ' ');
    }
    CHECK_STR(messages_parse(line, &c), NULL);
    CHECK(c.kind == CMD_FAN && c.id == 2 && c.value == 70);

    CHECK(command("greenhouse/commands/fan1/set", "{\"note\":\"20 \xC2\xB0\"}"));   /* a degree sign */
    CHECK(first_value("note", "20 \xC2\xB0"));

    /* The STM32 knows best which targets exist. */
    CHECK(command("greenhouse/commands/Pump-1/set", "{\"id\":3}"));
    CHECK_STR(messages_parse(line, &c), "unknown_target");
}

static void test_bad_commands(void)
{
    const char *good = "{\"id\":1,\"state\":\"off\"}";
    CHECK(command("greenhouse/commands/pump1/set", good));
    CHECK(!command("greenhouse/commands/pump1", good));
    CHECK(!command("greenhouse/commands/pump1/get", good));
    CHECK(!command("greenhouse/commands/pump1/set/x", good));
    CHECK(!command("greenhouse/commands/a/b/set", good));
    CHECK(!command("greenhouse/commands//set", good));
    CHECK(!command("greenhouse/commands/pu\"mp/set", good));
    CHECK(!command("Greenhouse/commands/pump1/set", good));

    CHECK(!command("greenhouse/commands/pump1/set", ""));
    CHECK(!command("greenhouse/commands/pump1/set", "on"));
    CHECK(!command("greenhouse/commands/pump1/set", "{}"));
    CHECK(!command("greenhouse/commands/pump1/set", "{\"id\":1"));
    CHECK(!command("greenhouse/commands/pump1/set", "{\"id\":1}{\"id\":2}"));

    /* MQTT payloads have a length and no 0 at the end. Nothing after it may be read. */
    CHECK(bridge_command("greenhouse/commands/mode/set", "{\"id\":12}345", 9, line, sizeof line));
    CHECK_STR(line, "{\"type\":\"command\",\"target\":\"mode\",\"id\":12}");

    /* The STM32 takes 256 characters. With one more, the command must be refused. */
    char payload[300];
    const size_t added = strlen("{\"type\":\"command\",\"target\":\"mode\",") - 1;
    for (size_t len = 250 - added; len <= 260 - added; len++) {
        memset(payload, ' ', sizeof payload);
        memcpy(payload, "{\"id\":3", 7);
        payload[len - 1] = '}';
        bool fits = len + added <= LINE_MAX_LEN;
        CHECK(bridge_command("greenhouse/commands/mode/set", payload, len, line, sizeof line) == fits);
        CHECK(!fits || strlen(line) == len + added);
    }
}

static void test_reject(void)
{
    char ack[LINE_MAX_LEN + 1];
    bridge_reject("{\"id\":9}345", 8, "controller_offline", line, sizeof line);
    CHECK_STR(line, "{\"type\":\"ack\",\"id\":9,\"status\":\"rejected\",\"reason\":\"controller_offline\"}");
    messages_ack(ack, sizeof ack, true, 9, "controller_offline");
    CHECK_STR(line, ack);                                   /* same form as from the STM32 */
    bridge_reject("{\"id\":4000000000}", 17, "invalid_json", line, sizeof line);
    messages_ack(ack, sizeof ack, true, 4000000000U, "invalid_json");
    CHECK_STR(line, ack);

    bridge_reject("on", 2, "invalid_json", line, sizeof line);
    CHECK_STR(line, "{\"type\":\"ack\",\"status\":\"rejected\",\"reason\":\"invalid_json\"}");
    messages_ack(ack, sizeof ack, false, 0, "invalid_json");
    CHECK_STR(line, ack);
    CHECK(route_is(line, "greenhouse/acks", 1, false));
}

static void test_network(void)
{
    command_t c;
    bridge_network(line, sizeof line, true, true, 51234);
    CHECK_STR(line, "{\"type\":\"network\",\"ethernet\":\"up\",\"mqtt\":\"up\",\"local_s\":51234}");
    CHECK_STR(messages_parse(line, &c), NULL);
    CHECK(c.kind == CMD_NETWORK && c.mqtt_up && c.local_s == 51234);

    bridge_network(line, sizeof line, true, false, -1);     /* the time is not known yet */
    CHECK_STR(line, "{\"type\":\"network\",\"ethernet\":\"up\",\"mqtt\":\"down\"}");
    CHECK_STR(messages_parse(line, &c), NULL);
    CHECK(c.kind == CMD_NETWORK && !c.mqtt_up && c.local_s == -1);

    bridge_network(line, sizeof line, false, false, 0);     /* midnight is a known time */
    CHECK_STR(line, "{\"type\":\"network\",\"ethernet\":\"down\",\"mqtt\":\"down\",\"local_s\":0}");
}

int main(void)
{
    test_routes();
    test_stm32_lines();
    test_commands();
    test_bad_commands();
    test_reject();
    test_network();
    TEST_END();
}
