# ESP32 communication board

Passes messages between the STM32 (serial line) and the MQTT broker (Ethernet). It makes no decisions. If it fails, the STM32 keeps running the greenhouse on its own.

Board: Olimex **ESP32-GATEWAY**, revision F or newer. The pins below were checked against Olimex's wiring list of revision I.

State: compiles, not yet tested on hardware.

| File | Content |
|---|---|
| `main/main.c` | The loop that connects everything |
| `main/bridge.c` | Which line belongs to which topic. No hardware, tested on the Mac |
| `main/link.c` | Serial line to the STM32 |
| `main/network.c` | Ethernet and the time |
| `main/mqtt.c` | Connection to the broker |

## Wiring

The 20-pin header is not soldered to the board when you buy it. Solder it first. Pin 1 is 3.3 V and pin 20 is 5 V. Compare with [Olimex's schematic](https://github.com/OLIMEX/ESP32-GATEWAY/tree/master/HARDWARE) of your revision before you connect anything.

| ESP32-GATEWAY | STM32 |
|---|---|
| Pin 13 (GPIO 32), sends | PD6 |
| Pin 11 (GPIO 16), receives | PD5 |
| Pin 2 or 19 (GND) | GND |

Both boards use 3.3 V signals. Each board keeps its own USB supply. Do not connect their 3.3 V or 5 V pins to each other.

## Install ESP-IDF, once

It needs Python 3.10 or newer (`python3 --version`). The Python that comes with macOS is older.

```bash
mkdir -p ~/esp && cd ~/esp
git clone --depth 1 -b v6.1.1 --recursive --shallow-submodules https://github.com/espressif/esp-idf.git
./esp-idf/install.sh esp32
```

## Build and flash

```bash
git submodule update --init --recursive   # once, in the project folder: fetches the JSON parser
. ~/esp/esp-idf/export.sh                 # in every new terminal
cd firmware/esp32_ethernet_comm_board
idf.py set-target esp32                   # only the first time
idf.py menuconfig                         # "Greenhouse": broker address, password, time zone
idf.py build
idf.py flash monitor                      # leave the monitor with Ctrl+]
```

In the menu, enter the address of the computer with the broker, the password `MQTT_ESP32_PASSWORD` from [software/.env](../../software/README.md), and your time zone. `tail -n 1 /etc/localtime` prints the time zone in the right form. With the wrong one, the lights switch at the wrong hour.

The settings are stored in the file `sdkconfig`, which git ignores.

The green LED is on while the ESP32 is connected to the broker.
