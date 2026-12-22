# 7. ESP32 network program

Code: [main.c](../../firmware/esp32_ethernet_comm_board/main/main.c), [bridge.c](../../firmware/esp32_ethernet_comm_board/main/bridge.c), [link.c](../../firmware/esp32_ethernet_comm_board/main/link.c), [network.c](../../firmware/esp32_ethernet_comm_board/main/network.c), [mqtt.c](../../firmware/esp32_ethernet_comm_board/main/mqtt.c). Test: [test_bridge.c](../../firmware/tests/test_bridge.c).

## What it does

It translates in both directions: a line from the STM32 becomes an MQTT message, and an MQTT command becomes a line. It also tells the STM32 the time and whether the network works.

## The path of a command

1. The dashboard publishes `{"id":7,"state":"on","duration_s":5}` to the topic `greenhouse/commands/pump1/set`.
2. The broker passes it to everyone who subscribed to `greenhouse/commands/+/set`. The `+` stands for any one word.
3. The MQTT client's task calls `on_message`, which calls `on_command`.
4. `bridge_command` takes `pump1` from the topic and puts it in front: `{"type":"command","target":"pump1","id":7,...}`.
5. `link_write_line` sends the line. The STM32 decides and answers with an `ack` line.
6. `app_main` reads that line, `bridge_route` finds the topic `greenhouse/acks`, and `mqtt_publish` sends it.

## Things to notice

- **The first value of a key counts.** Our `type` and `target` come first in the line. So a payload that contains its own `target` cannot turn a pump command into something else.
- **Retained messages.** The broker keeps the last retained message of each topic. We use this for states: outputs, faults, mode and settings. A dashboard that connects later sees them at once. Commands must never be retained, or they would run again after every connection. `on_message` ignores those.
- **The last will.** When it connects, the ESP32 leaves a message with the broker: "offline". The broker publishes it if the ESP32 disappears without saying goodbye.
- **QoS 0 on purpose.** QoS 1 sounds safer, because the client repeats unconfirmed messages. But it also repeats them after a new connection. An old "pump on" could then arrive after the new "pump off".
- **After a new connection, everything is sent again.** The ESP32 tells the STM32 `"mqtt":"up"`, and the STM32 answers with a full report.
- **An error does not say where it happened.** The UART driver reports a damaged character, but not which one. So `link_read_line` throws away everything that has arrived so far. If a state was among it, the dashboard shows the old one until that state changes or MQTT connects again.
- **A command can arrive late.** If the network breaks, both sides need up to about 20 s to notice. A command from that time can still arrive when the network returns quickly.
- **HAL and registers, a third way.** ESP-IDF is Espressif's library. Its UART driver contains the ring buffers and the interrupt that you know from the STM32's `serial.c`.

## In the documentation

ESP-IDF Programming Guide for v6.1: "UART", "Ethernet", "ESP-NETIF". Component registry: `espressif/mqtt`. MQTT 3.1.1 standard: 3.1.2.5 "Will Flag", 3.3.1.3 "RETAIN", 4.3 "Quality of Service levels".

## Try it

In `test_bridge.c`, find the test "The payload cannot change it". Then change `bridge_command` so that our `type` and `target` come last instead of first. Which checks fail, and what would the STM32 have done?
