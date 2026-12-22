/*
 * main.c - Passes messages between the STM32 and MQTT. Makes no decisions.
 *
 *   STM32 --> link_read_line() --> bridge_route() --> mqtt_publish() --> broker
 *   broker --> on_command() --> bridge_command() --> link_write_line() --> STM32
 *
 * The first line runs in app_main's loop, the second in the MQTT client's task.
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "bridge.h"
#include "driver/gpio.h"
#include "esp_check.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "link.h"
#include "mqtt.h"
#include "network.h"

#define LED_PIN               33        /* on the board, on = connected to the broker */
#define CONTROLLER_SILENT_MS  10000     /* the STM32 sends something every 2 s */
#define NETWORK_PERIOD_MS     5000

static volatile bool controller_online;

static int64_t now_ms(void)
{
    return esp_timer_get_time() / 1000;
}

static bool publish(const char *line)
{
    route_t route;
    if (!bridge_route(line, &route)) {
        return false;
    }
    mqtt_publish(line, &route);
    return true;
}

static void on_command(const char *topic, const char *payload, size_t len)
{
    char line[LINE_SIZE];
    if (controller_online && bridge_command(topic, payload, len, line, sizeof line)) {
        link_write_line(line);          /* the STM32 answers */
        return;
    }
    bridge_reject(payload, len, controller_online ? "invalid_json" : "controller_offline",
                  line, sizeof line);
    publish(line);
}

static void publish_status(void)
{
    static const route_t route = {.topic = MQTT_NETWORK_TOPIC, .retain = true};
    char line[LINE_SIZE];
    snprintf(line, sizeof line, "{\"type\":\"network\",\"status\":\"online\",\"controller\":\"%s\"}",
             controller_online ? "online" : "offline");
    mqtt_publish(line, &route);
}

void app_main(void)
{
    ESP_ERROR_CHECK(gpio_set_direction(LED_PIN, GPIO_MODE_OUTPUT));
    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));    /* restarts the ESP32 if this loop hangs */
    link_start();
    network_start();
    mqtt_start(on_command);

    bool ethernet = false, mqtt = false;        /* what the STM32 was told last */
    int64_t last_line_ms = -CONTROLLER_SILENT_MS;
    int64_t last_network_ms = -NETWORK_PERIOD_MS;

    for (;;) {
        const char *line = link_read_line();    /* waits up to 20 ms */
        if (line != NULL && publish(line)) {
            last_line_ms = now_ms();
        }

        bool was_online = controller_online;
        controller_online = now_ms() - last_line_ms < CONTROLLER_SILENT_MS;

        bool ethernet_now = network_up();
        bool mqtt_now = mqtt_up();
        if (controller_online != was_online || (mqtt_now && !mqtt)) {
            publish_status();
        }
        if (ethernet_now != ethernet || mqtt_now != mqtt ||
            now_ms() - last_network_ms >= NETWORK_PERIOD_MS) {
            char network[LINE_SIZE];
            bridge_network(network, sizeof network, ethernet_now, mqtt_now, network_local_s());
            link_write_line(network);
            ethernet = ethernet_now;
            mqtt = mqtt_now;
            last_network_ms = now_ms();
        }

        gpio_set_level(LED_PIN, mqtt_now);
        esp_task_wdt_reset();
    }
}
