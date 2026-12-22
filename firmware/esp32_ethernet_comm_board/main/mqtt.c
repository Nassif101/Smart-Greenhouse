/*
 * mqtt.c - Uses Espressif's MQTT client, which runs in a task of its own.
 *
 * Everything is published with QoS 0. With QoS 1, the client would repeat unconfirmed
 * messages after a new connection, and so replace new states by old ones.
 */
#include "mqtt.h"

#include <stdio.h>

#include "esp_check.h"
#include "esp_log.h"
#include "mqtt_client.h"

static esp_mqtt_client_handle_t client;
static mqtt_command_cb command_cb;
static volatile bool connected;

static void on_message(const esp_mqtt_event_t *event)
{
    /* The broker would send a retained command again after every connection. And only
     * messages that are much too long arrive in parts. */
    char topic[64];
    if (event->retain || event->data_len != event->total_data_len ||
        event->topic_len >= (int)sizeof topic) {
        ESP_LOGW("mqtt", "command ignored: retained or too long");
        return;
    }
    snprintf(topic, sizeof topic, "%.*s", event->topic_len, event->topic);
    command_cb(topic, event->data, (size_t)event->data_len);
}

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    (void)base;
    switch (id) {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI("mqtt", "connected");
        esp_mqtt_client_subscribe(client, "greenhouse/commands/+/set", 1);
        connected = true;
        break;
    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGW("mqtt", "not connected");
        connected = false;
        break;
    case MQTT_EVENT_DATA:
        on_message(data);
        break;
    default:
        break;
    }
}

void mqtt_start(mqtt_command_cb on_command)
{
    command_cb = on_command;

    /* If the ESP32 falls silent for 1.5 times "keepalive", the broker itself publishes
     * the "last will". By default, each connection starts without old messages. */
    const esp_mqtt_client_config_t config = {
        .broker.address.uri = CONFIG_GREENHOUSE_BROKER_URI,
        .credentials.username = CONFIG_GREENHOUSE_MQTT_USER,
        .credentials.authentication.password = CONFIG_GREENHOUSE_MQTT_PASSWORD,
        .session.keepalive = 15,
        .session.last_will = {
            .topic = MQTT_NETWORK_TOPIC,
            .msg = "{\"type\":\"network\",\"status\":\"offline\"}",
            .retain = true,
        },
    };
    client = esp_mqtt_client_init(&config);
    ESP_ERROR_CHECK(esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, on_event, NULL));
    ESP_ERROR_CHECK(esp_mqtt_client_start(client));
}

bool mqtt_up(void)
{
    return connected;
}

void mqtt_publish(const char *line, const route_t *r)
{
    if (connected) {
        esp_mqtt_client_publish(client, r->topic, line, 0, 0, r->retain);  /* length 0: up to the \0 */
    }
}
