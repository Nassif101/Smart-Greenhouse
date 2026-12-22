#!/bin/sh
# Connects the simulator to the broker, in place of the ESP32.
LOGIN="-h mosquitto -u esp32 -P $MQTT_ESP32_PASSWORD"
STATUS=greenhouse/system/network
OFFLINE='{"type":"network","status":"offline"}'

trap 'mosquitto_pub $LOGIN -t $STATUS -r -m "$OFFLINE"' EXIT
trap exit INT TERM

mosquitto_pub $LOGIN -t $STATUS -r -m '{"type":"network","status":"online","controller":"online"}' || exit
echo "The simulator is running. Stop it with Ctrl+C."

# The will is a message that the broker sends if this connection breaks off.
mosquitto_sub $LOGIN -v -R -t 'greenhouse/commands/+/set' \
    --will-topic $STATUS --will-retain --will-payload "$OFFLINE" | /greenhouse_sim |
while IFS="$(printf '\t')" read -r topic retain payload; do
    if [ "$retain" = 1 ]; then
        mosquitto_pub $LOGIN -t "$topic" -m "$payload" -r
    else
        mosquitto_pub $LOGIN -t "$topic" -m "$payload"
    fi
done &
wait        # unlike a program in the foreground, wait ends at once when a signal arrives
