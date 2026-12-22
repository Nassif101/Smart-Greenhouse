/*
 * mqtt.h - The connection to the MQTT broker.
 */
#ifndef MQTT_H
#define MQTT_H

#include <stdbool.h>
#include <stddef.h>

#include "bridge.h"

/* Tells the dashboard whether the ESP32 and the STM32 are there. */
#define MQTT_NETWORK_TOPIC "greenhouse/system/network"

/* Runs in the MQTT client's own task. */
typedef void (*mqtt_command_cb)(const char *topic, const char *payload, size_t len);

/* Connects, and connects again whenever the connection is lost. */
void mqtt_start(mqtt_command_cb on_command);

bool mqtt_up(void);

/* Without a connection, the message is dropped. Once connected again, the STM32 repeats
 * everything except acks. */
void mqtt_publish(const char *line, const route_t *r);

#endif /* MQTT_H */
