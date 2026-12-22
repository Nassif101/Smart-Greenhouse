# System Architecture

This document describes the final Version 1 architecture of the Modular Smart Greenhouse Control System.

## 1. Architecture Overview

The system is divided into five main hardware blocks:

1. Power Distribution Board
2. STM32H7 Main Control Board
3. Driver Board
4. ESP32 Ethernet Communication Board
5. Sensor Interface / RS485 Modbus RTU Bus

The system uses an external 12 V DC power supply. The power board distributes 12 V and generates regulated 5 V and 3.3 V rails.

The STM32H743ZIT6 main controller handles real-time control and safety. The ESP32 communication board handles Ethernet and MQTT.

## 2. High-Level Block Diagram

```text
+------------------------------------------------------+
|                External 12 V DC Power Supply         |
|                12 V, 12.5 A                          |
+---------------------------+--------------------------+
                            |
                            v
+------------------------------------------------------+
|                Power Distribution Board              |
|                                                      |
|  Input protection                                    |
|  Reverse polarity protection                         |
|  Fuse / eFuse protection                             |
|  TVS surge protection                                |
|  Current monitoring                                  |
|                                                      |
|  Outputs:                                            |
|  - 12 V rail                                         |
|  - 5 V rail                                          |
|  - 3.3 V rail                                        |
+---------------------------+--------------------------+
                            |
                            v
+------------------------------------------------------+
|                STM32H7 Main Control Board            |
|                                                      |
|  Real-time greenhouse logic                          |
|  Sensor reading                                      |
|  Pump control                                        |
|  LED control                                         |
|  Fan control                                         |
|  RS485 Modbus RTU master                             |
|  Fault handling                                      |
|  Safety state machine                                |
|  Watchdog                                            |
+------------+----------------+------------------------+
             |                |
             |                |
             v                v
+-------------------+   +------------------------------+
| Driver Board      |   | Communication Board           |
|                   |   |                              |
| 1 pump driver     |   | ESP32-WROOM-32                |
| 2 LED drivers     |   | LAN8720 Ethernet PHY          |
| 1 fan power stage |   | RJ45 Ethernet connector       |
| Current feedback  |   | MQTT client                   |
| Thermal feedback  |   | UART link to STM32H7          |
+-------------------+   +---------------+--------------+
                                         |
                                         |
                                         v
                                +----------------+
                                | MQTT Broker    |
                                | Mosquitto      |
                                +----------------+
                                         |
                                         v
                                +----------------+
                                | Node-RED       |
                                | Dashboard      |
                                +----------------+
```

## 3. Power Distribution Board

The power board receives the external 12 V supply and provides the required system rails.

### Inputs

```text
12 V DC, up to 12.5 A
```

### Outputs

| Output | Purpose |
|---|---|
| 12 V | Pump, LED drivers, fan |
| 5 V | Communication board, sensors, peripheral modules |
| 3.3 V | STM32H743ZIT6, logic, low-voltage sensors |

### Required Features

- Main input protection.
- Reverse polarity protection.
- Fuse or eFuse.
- TVS diode.
- 5 V buck converter based on TPS54302.
- 3.3 V buck converter based on TPS54302.
- Current monitoring.
- Power-good indicators.
- Test points.

### Provisional Input Protection Strategy

For the first PCB revision, a reasonable default strategy is:

- One replaceable main input fuse sized above steady-state load but below wiring fault limits.
- Reverse-polarity protection using a MOSFET ideal-diode style stage.
- A 12 V TVS diode across the input after the connector.
- Bulk capacitance close to the input connector and buck converters.
- Optional current-sense shunt on the main 12 V rail for bring-up and fault logging.

## 4. STM32H7 Main Control Board

The STM32H743ZIT6 is the real-time controller.

### Responsibilities

- Sensor acquisition.
- Modbus RTU polling over RS485 (after a sensor is chosen).
- Pump control.
- LED dimming and scheduling.
- Fan PWM control.
- Fault detection.
- Safety decision-making.
- Communication with ESP32 board over UART.
- Watchdog handling.
- Settings storage in flash.

The software structure is described in the [README](../README.md#software-architecture).

### Important Rule

The STM32H7 must remain the authority for all actuator decisions.

Node-RED and MQTT may request actions, but the STM32H7 decides whether an action is safe.

## 5. Driver Board

The driver board controls the actuators.

### Version 1 Channels

| Actuator | Quantity | Notes |
|---|---:|---|
| Pump | 1 | 12 V, max 2.2 A, driver designed for at least 4 A |
| LED strips | 2 | Constant-current loads, about 8.38 V at 1.05 A, about 8.8 W per channel |
| Fan | 1 | 12 V 2-wire DC fan, about 120 mm x 120 mm, about 0.55 A, exact model TBD |
| Valves | 0 | Not included in version 1 |

### Driver Board Features

- Pump driver, currently planned around MAX4427CSA+T and AOD4184A.
- Two constant-current LED driver channels, with TI LM3429 currently planned as the LED driver candidate.
- 2-wire fan PWM power stage, currently planned around MAX4427CSA+T and AOD4184A.
- Current sensing where useful.
- LED thermal monitoring (not read by the version 1 software).
- Flyback protection for inductive loads.
- Pump current feedback to STM32H7.
- A pull-down resistor (about 10 kΩ) on the input of each gate driver. It keeps the loads off while the STM32H7 starts or is being programmed.
- Screw terminal or locking connectors.
- Test points.
- Status LEDs.

## 6. ESP32 Ethernet Communication Board

The communication board handles networking and MQTT.

### Version 1 Hardware

```text
ESP32-WROOM-32 + LAN8720 Ethernet PHY
```

This is planned as a custom communication board. The prototype uses a finished board with the same two chips, the Olimex ESP32-GATEWAY, revision F or newer.

### Responsibilities

- Ethernet initialization.
- Address from the router (DHCP).
- Time of day from the internet.
- MQTT broker connection.
- MQTT publish/subscribe.
- Reconnect handling.
- JSON-lines UART communication with STM32H7.
- Forwarding STM32H7 data to MQTT.
- Forwarding MQTT commands to STM32H7.
- Reporting network and broker status.

### Hardware Blocks

- ESP32-WROOM-32.
- LAN8720 Ethernet PHY.
- TLV75533PDBVR 3.3 V LDO.
- RJ45 connector with magnetics.
- 5 V input from power board.
- UART connector to STM32H7.
- EN/reset button.
- BOOT button.
- Programming/debug header.
- Status LEDs.
- ESD protection.

## 7. Main-to-Comm Protocol

The STM32H7 and ESP32 communicate using JSON-lines over UART.

Each message is:

```text
one JSON object + newline
```

### Example Sensor Message

```json
{"type":"sensor","name":"air_temperature","value":24.7,"unit":"C","status":"ok"}
```

### Example Command Message

```json
{"type":"command","target":"pump1","id":55,"state":"on","duration_s":10}
```

### Example Acknowledgement

```json
{"type":"ack","id":55,"status":"accepted"}
```

### Example Rejection

```json
{"type":"ack","id":55,"status":"rejected","reason":"low_water_level"}
```

## 8. MQTT Architecture

The ESP32 communication board is the MQTT client.

### Data Path

```text
STM32H7
  |
  | UART JSON-lines
  v
ESP32 Communication Board
  |
  | MQTT over Ethernet
  v
Mosquitto Broker
  |
  v
Node-RED Dashboard
```

### Command Path

```text
Node-RED Dashboard
  |
  v
Mosquitto Broker
  |
  v
ESP32 Communication Board
  |
  | UART JSON-lines
  v
STM32H7
```

## 9. MQTT Topics

All topics start with `greenhouse/`:

| Group | Content |
|---|---|
| `sensors/` | One topic per sensor |
| `actuators/` | What each output does |
| `system/` | State, faults, heartbeat and network |
| `config/` | One topic per setting |
| `acks` | Answers to commands |
| `commands/<target>/set` | Commands. Targets are `pump1`, `led1`, `led2`, `fan1`, `mode`, `config` and `system` |

The full list with payloads is in the [README](../README.md#mqtt-topics-and-payloads).

## 10. Sensor Interface and Modbus RTU

Remote sensors use Modbus RTU over RS485. The software for this follows once a sensor is chosen.

Initial RS485 transceiver candidate:

```text
SN65LBC176QDRG4
```

### Initial Local Sensors

- SHT41A-AW1B-R2 for air temperature and humidity.
- DFRobot SEN0193 capacitive moisture sensor.
- VEML7700 light sensor.
- Float switch in the water tank.
- Additional analog inputs should be left available for future prototype sensors.

### RS485 Connector

```text
A
B
GND
+12V or +5V
```

### Bus Rules

- Use twisted pair for A/B.
- Use daisy-chain topology.
- Avoid star topology.
- Add 120 ohm termination at both ends.
- Add bias resistors where needed.
- Add TVS protection for long cables.
- Assign unique Modbus slave addresses.

## 11. Node-RED Role

Node-RED runs on a PC, mini PC, server, Raspberry Pi, or Docker container in the same network.

Node-RED is used for:

- Dashboard visualization.
- Manual control widgets.
- Fault display.
- Command acknowledgement display.
- Settings.
- Optional data logging.

It contains no automation rules.

Node-RED does not replace STM32H7 safety logic.

## 12. Future Expansion

Possible future expansions:

- Camera monitoring.
- PC/server-based OpenCV or AI analysis.
- Database logging with InfluxDB.
- Grafana visualization.
- Valve channels.
- Multi-zone watering.
- STM32 Ethernet communication board.
- CAN-based modular expansion.
