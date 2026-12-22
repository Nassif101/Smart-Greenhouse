#!/bin/sh
# Turns the passwords from .env into the broker's password file, then starts the broker.
mosquitto_passwd -c -b /tmp/passwd esp32 "$MQTT_ESP32_PASSWORD"
mosquitto_passwd -b /tmp/passwd nodered "$MQTT_NODERED_PASSWORD"
exec mosquitto -c /mosquitto/config/mosquitto.conf
