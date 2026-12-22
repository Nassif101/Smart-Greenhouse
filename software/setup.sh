#!/bin/sh
# Creates .env with random passwords. Run it once. An existing .env stays as it is.
cd "$(dirname "$0")" || exit 1
if [ -e .env ]; then
    echo ".env already exists, nothing changed."
    exit 0
fi
umask 077       # only you can read the file
cat > .env <<END
# Passwords for the greenhouse. Git ignores this file.
MQTT_ESP32_PASSWORD=$(openssl rand -hex 12)
MQTT_NODERED_PASSWORD=$(openssl rand -hex 12)
DASHBOARD_PASSWORD=$(openssl rand -hex 6)

# This computer's time zone, in the form that the ESP32 needs too
TIME_ZONE=$(tail -n 1 /etc/localtime)
END
echo "Created .env. The dashboard's password is in it."
