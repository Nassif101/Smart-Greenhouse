#include "bridge.h"

#include <stdio.h>
#include <string.h>

#include "json.h"

#define NAME_CHARACTERS "abcdefghijklmnopqrstuvwxyz0123456789_"

static const struct {
    const char *type;
    const char *topic;      /* with a "/" at the end, the message's name follows */
    int qos;
    bool retain;
} routes[] = {
    {"sensor",    "sensors/",         0, false},
    {"actuator",  "actuators/",       1, true},
    {"faults",    "system/faults",    1, true},
    {"status",    "system/status",    1, true},
    {"heartbeat", "system/heartbeat", 0, false},
    {"config",    "config/",          1, true},
    {"ack",       "acks",             1, false},
};

bool bridge_route(const char *line, route_t *r)
{
    json_t j;
    char type[12];
    char name[sizeof r->topic] = "";

    if (!json_parse(&j, line, strlen(line)) || !json_string(&j, "type", type, sizeof type)) {
        return false;
    }
    for (size_t i = 0; i < sizeof routes / sizeof routes[0]; i++) {
        if (strcmp(type, routes[i].type) != 0) {
            continue;
        }
        if (routes[i].topic[strlen(routes[i].topic) - 1] == '/' &&
            (!json_string(&j, "name", name, sizeof name) || name[0] == '\0' ||
             name[strspn(name, NAME_CHARACTERS "/")] != '\0')) {
            return false;
        }
        r->qos = routes[i].qos;
        r->retain = routes[i].retain;
        int len = snprintf(r->topic, sizeof r->topic, "greenhouse/%s%s", routes[i].topic, name);
        return len < (int)sizeof r->topic;
    }
    return false;
}

bool bridge_command(const char *topic, const char *payload, size_t len, char *line, size_t size)
{
    static const char prefix[] = "greenhouse/commands/";
    const size_t prefix_len = sizeof prefix - 1;

    if (strncmp(topic, prefix, prefix_len) != 0) {
        return false;
    }
    const char *target = topic + prefix_len;
    size_t target_len = strspn(target, NAME_CHARACTERS);
    if (target_len == 0 || strcmp(target + target_len, "/set") != 0) {
        return false;
    }

    json_t j;
    if (!json_parse(&j, payload, len) || j.count == 1) {    /* 1 token: an empty object */
        return false;
    }

    /* Our type and target go right behind the "{". The STM32 uses the first value of a
     * key, so a type or target in the payload has no effect. */
    int start = j.tok[0].start + 1;
    int written = snprintf(line, size, "{\"type\":\"command\",\"target\":\"%.*s\",%.*s",
                           (int)target_len, target, j.tok[0].end - start, payload + start);
    if (written >= (int)size) {
        return false;
    }
    for (char *c = line; *c != '\0'; c++) {
        if ((unsigned char)*c < ' ') {
            *c = ' ';       /* a line end in the payload must not end our line */
        }
    }
    return true;
}

void bridge_reject(const char *payload, size_t len, const char *reason, char *line, size_t size)
{
    json_t j;
    uint32_t id;
    char id_text[20] = "";

    if (json_parse(&j, payload, len) && json_uint(&j, "id", &id)) {
        snprintf(id_text, sizeof id_text, "\"id\":%lu,", (unsigned long)id);
    }
    snprintf(line, size, "{\"type\":\"ack\",%s\"status\":\"rejected\",\"reason\":\"%s\"}", id_text, reason);
}

void bridge_network(char *line, size_t size, bool ethernet, bool mqtt, int32_t local_s)
{
    char time_text[24] = "";
    if (local_s >= 0) {
        snprintf(time_text, sizeof time_text, ",\"local_s\":%ld", (long)local_s);
    }
    snprintf(line, size, "{\"type\":\"network\",\"ethernet\":\"%s\",\"mqtt\":\"%s\"%s}",
             ethernet ? "up" : "down", mqtt ? "up" : "down", time_text);
}
