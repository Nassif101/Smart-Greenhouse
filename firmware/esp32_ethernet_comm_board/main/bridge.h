/*
 * bridge.h - Translates between the STM32's lines and MQTT messages.
 *
 *   line from the STM32 --> bridge_route()   --> topic; the line itself is the payload
 *   topic and payload   --> bridge_command() --> line for the STM32
 *
 * No hardware and no network in here, so the tests run on a Mac.
 */
#ifndef BRIDGE_H
#define BRIDGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    char topic[64];
    int qos;                /* 0: may get lost, 1: sent again until it has arrived */
    bool retain;            /* the broker keeps it for whoever connects later */
} route_t;

/* False if the line is not a message that belongs on MQTT. */
bool bridge_route(const char *line, route_t *r);

#define LINE_SIZE 257       /* the STM32 takes 256 characters, and one for the 0 at the end */

/* The topic is greenhouse/commands/<target>/set. The payload needs no 0 at the end. line
 * has LINE_SIZE characters. False if topic or payload is invalid, or the line too long. */
bool bridge_command(const char *topic, const char *payload, size_t len, char *line, size_t size);

/* The answer to a command that does not reach the STM32, in the form the STM32 uses. */
void bridge_reject(const char *payload, size_t len, const char *reason, char *line, size_t size);

/* Tells the STM32 about the network. local_s: seconds since midnight, -1 = not known. */
void bridge_network(char *line, size_t size, bool ethernet, bool mqtt, int32_t local_s);

#endif /* BRIDGE_H */
