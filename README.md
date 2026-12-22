# Modular Smart Greenhouse Control System

A modular smart greenhouse automation system designed as a learning-focused engineering project covering STM32H7 embedded programming, PCB design, power electronics, motor control, LED driving, Ethernet communication, MQTT, Node-RED dashboards, environmental sensing, and Modbus RTU over RS485.

The goal of this project is not only to automate a greenhouse, but to build a scalable embedded control platform with a clean modular hardware and software architecture.

This project is intentionally over-engineered for learning purposes. Each major function is separated into its own hardware and software block so that the system can be designed, tested, debugged, and expanded in a structured way.

**State:** the software for version 1 is written and tested on a Mac and in an emulator. Nothing has run on real hardware yet.

| You want to | Go to |
| --- | --- |
| See it work without hardware | [Dashboard and simulator](software/README.md) |
| Study the code | [Study pages](docs/study/README.md) |
| Build and flash the STM32 | [Firmware](firmware/README.md) |
| Build and flash the ESP32 | [Communication board](firmware/esp32_ethernet_comm_board/README.md) |
| Test the finished greenhouse | [System checklist](docs/system_checklist.md) |
| Know why it is built this way | [Design](docs/superpowers/specs/2026-12-22-greenhouse-software-design.md) |

---

## Project Goals

The system is designed to control and monitor the main greenhouse subsystems:

* Automated watering
* LED grow lighting
* Air cooling and ventilation
* Environmental sensing
* Wired Ethernet communication
* MQTT messaging
* Node-RED dashboard
* Modular PCB design
* STM32H7 firmware development
* ESP32 Ethernet communication development
* Modbus RTU sensor communication
* Optional future camera monitoring

---

## Final Version 1 Hardware Scope

The first hardware version will include:

| Subsystem             | Version 1 Decision                    |
| --------------------- | ------------------------------------- |
| Main supply           | External 12 V DC power supply         |
| Main controller       | STM32H743ZIT6                         |
| Communication board   | ESP32-WROOM-32 + LAN8720 Ethernet PHY |
| Main-to-comm protocol | JSON-lines over UART                  |
| Sensor bus            | Modbus RTU over RS485                 |
| Pump channels         | 1 pump                                |
| LED channels          | 2 LED strips                          |
| Fan channels          | 1 fan                                 |
| Valve channels        | None in version 1                     |
| Camera                | Not included in version 1             |

---

## Main System Architecture

```text
+------------------------------------------------------+
|                External 12 V DC Power Supply         |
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
|  Fan / cooling control                               |
|  RS485 Modbus RTU master                             |
|  Fault handling                                      |
|  Safety state machine                                |
|  Watchdog                                            |
|  Configuration storage                               |
+------------+----------------+------------------------+
             |                |
             |                |
             v                v
+-------------------+   +------------------------------+
| Driver Board      |   | Communication Board           |
|                   |   |                              |
| 1 pump driver     |   | ESP32-WROOM-32                |
| 2 LED drivers     |   | LAN8720 Ethernet PHY          |
| 1 fan driver      |   | RJ45 Ethernet connector       |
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

---

## System Philosophy

The system separates real-time control from networking and dashboard logic.

The STM32H7 main controller is responsible for:

* Reading sensors
* Running control logic
* Controlling actuators
* Handling safety
* Detecting faults
* Executing local autonomous operation
* Validating all commands before actuation

The ESP32 communication board is responsible for:

* Ethernet connectivity
* MQTT publishing
* MQTT command receiving
* Translating MQTT messages to internal UART messages
* Reporting network status
* Handling reconnect logic
* Telling the STM32H7 the time of day

The dashboard/server layer is responsible for:

* Visualization
* Manual user commands and settings
* Charts of the last 24 hours
* Optional future data logging, image or AI processing

It contains no automation rules.

The STM32H7 must remain able to operate safely even if Ethernet, MQTT, Node-RED, or the PC/server goes offline.

---

# Hardware Modules

---

## 1. Power Distribution Board

The power board receives 12 V DC from an external power supply and generates all required system rails.

### Responsibilities

* Accept external 12 V DC input
* Generate regulated 5 V and 3.3 V rails
* Distribute the raw 12 V rail to actuators and driver circuits
* Protect against reverse polarity
* Protect against overcurrent
* Protect against voltage spikes
* Provide fusing or eFuse protection
* Monitor current consumption
* Distribute power to all system boards

### Planned Rails

| Rail  | Purpose                                                  |
| ----- | -------------------------------------------------------- |
| 12 V  | Pump, LED driver input, fan, actuator power              |
| 5 V   | Sensors, communication board input, peripheral modules   |
| 3.3 V | STM32H7, ESP32 logic, digital sensors, low-voltage logic |

### Recommended Protection

The power board should include:

* Main fuse or eFuse
* Reverse polarity protection
* TVS diode on the 12 V input
* Bulk input capacitance
* Buck converter for 5 V
* 3.3 V regulator
* Current monitoring
* Power-good indicators
* Test points for all rails

---

## 2. STM32H7 Main Control Board

The STM32H7 main board is the real-time control brain of the greenhouse.

### Responsibilities

* Run greenhouse control firmware
* Read local sensors
* Communicate with RS485 Modbus RTU sensor nodes
* Generate PWM signals
* Control pump, LED, and fan outputs through the driver board
* Receive commands from the communication board
* Validate all commands before execution
* Detect and handle faults
* Execute safe shutdown behavior
* Store the settings in its flash
* Run watchdog supervision

### Main Board Interfaces

| Interface | Purpose                                                  |
| --------- | -------------------------------------------------------- |
| PWM       | LED strips and fan                                       |
| ADC       | Soil moisture, pump current                              |
| I²C       | Air sensor (SHT41) and light sensor (VEML7700)           |
| UART      | Link to the ESP32 board, and a console for debugging     |
| GPIO      | Pump on/off, float switch                                |
| RS485     | Modbus RTU sensor bus (after a Modbus sensor is chosen)  |
| SWD       | Programming and debugging                                |

All pins are in [board_pins.h](firmware/stm32h7_main_controller/Drivers/board_pins.h).

### Firmware Style

| Layer       | Content                                                                 |
| ----------- | ----------------------------------------------------------------------- |
| `Core/`     | Start-up and three FreeRTOS tasks that move the data                    |
| `App/`      | All decisions, in plain C without hardware, so that they run on a Mac   |
| `Drivers/`  | One file per piece of hardware                                          |

The drivers use the chip's registers directly. Only the I²C driver uses ST's HAL library, so that both styles can be compared.

---

## 3. Driver Board

The driver board contains the power electronics used to drive greenhouse actuators.

### Version 1 Driver Channels

| Channel   | Quantity | Driver Type                                      |
| --------- | -------: | ------------------------------------------------ |
| Pump      |        1 | MOSFET motor driver or dedicated DC motor driver |
| LED strip |        2 | Constant-current LED driver                      |
| Fan       |        1 | MOSFET PWM driver                                |
| Valve     |        0 | Not included in version 1                        |

### Responsibilities

* Drive one water pump
* Drive two LED strips
* Drive one fan
* Measure actuator current where needed
* Monitor thermal conditions
* Report driver faults to the STM32H7 main board

### Protection Features

The driver board should include:

* Flyback protection for inductive loads
* Gate resistors
* A pull-down resistor (about 10 kΩ) on the input of each gate driver. It keeps the loads off while the STM32H7 starts or is being programmed
* A pull-down resistor (10 to 100 kΩ) on each MOSFET gate, in addition
* Current sensing
* Thermal sensing near LED drivers (not read by the version 1 software)
* Fuse or eFuse protection
* Screw terminals
* Status LEDs
* Test points

The driver board should not make autonomous control decisions. It receives commands from the STM32H7 main controller and returns feedback or fault signals.

---

## 4. Communication Board

The communication board connects the greenhouse controller to the local network and MQTT broker.

Version 1 uses:

```text
ESP32-WROOM-32 + LAN8720 Ethernet PHY
```

The ESP32 uses its native Ethernet MAC with an external LAN8720 PHY and RJ45 connector.

The prototype uses a finished board with the same two chips, the **Olimex ESP32-GATEWAY, revision F or newer**. The custom board comes later. An ESP32-S3 does not work here, because it has no Ethernet MAC.

A later version may replace the ESP32 communication board with an STM32-based Ethernet communication board using a native STM32 Ethernet MAC and external PHY.

---

### Communication Board Responsibilities

* Provide wired Ethernet connectivity
* Connect to the MQTT broker
* Publish greenhouse data to MQTT topics
* Subscribe to MQTT command topics
* Forward valid commands to the STM32H7 main board
* Receive status, sensor, and fault messages from the STM32H7 main board
* Report communication status
* Handle Ethernet reconnect logic
* Handle MQTT reconnect logic
* Get the time from the internet and pass it on to the STM32H7

---

### ESP32 Ethernet Communication Board Hardware

Main components:

* ESP32-WROOM-32 module
* LAN8720 Ethernet PHY
* RJ45 connector with integrated magnetics or external magnetics
* Ethernet clock source according to the selected LAN8720 design
* 3.3 V regulator
* UART connector to STM32H7 main board
* USB-UART or programming header for ESP32 flashing
* EN/reset button
* BOOT button
* Status LEDs
* ESD protection on Ethernet lines
* Test points for Ethernet, UART, and power rails

### ESP32 Board Interfaces

| Interface | Purpose                                   |
| --------- | ----------------------------------------- |
| RMII      | ESP32 MAC to LAN8720 PHY                  |
| UART      | Communication with STM32H7 main board     |
| GPIO      | PHY power, status LED                     |
| USB-UART  | Programming and debug                     |
| 3.3 V     | ESP32 and PHY supply                      |

---

## 5. Main Board to Communication Board Protocol

The STM32H7 main board and ESP32 communication board communicate over UART.

Version 1 protocol:

```text
JSON-lines over UART
```

Each message is one JSON object followed by a newline.

### Main-to-Comm Messages

```json
{"type":"sensor","name":"air_temperature","value":24.7,"unit":"C","status":"ok"}
{"type":"actuator","name":"pump1","state":"off","status":"ok"}
{"type":"faults","active":["low_water_level"]}
{"type":"status","state":"AUTO_CONTROL","mode":"auto"}
{"type":"heartbeat","uptime_s":3600}
{"type":"config","name":"soil_dry","value":35}
```

---

### Comm-to-Main Messages

```json
{"type":"command","target":"pump1","id":55,"state":"on","duration_s":10}
{"type":"command","target":"led1","id":56,"brightness_percent":60,"ramp_time_s":5}
{"type":"command","target":"mode","id":57,"value":"auto"}
{"type":"network","mqtt":"up","local_s":51234}
```

`local_s` is the time of day in seconds since midnight.

---

### Command Acknowledgement

The STM32H7 acknowledges every command.

Accepted command:

```json
{"type":"ack","id":55,"status":"accepted"}
```

Rejected command:

```json
{"type":"ack","id":55,"status":"rejected","reason":"low_water_level"}
```

The communication board forwards acknowledgements to MQTT so Node-RED can display whether a command was accepted or rejected.

---

## 6. Sensor Interface and RS485 Modbus RTU Bus

The sensor interface connects local and remote greenhouse sensors to the STM32H7 main board.

### Supported Sensor Interfaces

* Analog inputs
* I²C
* Digital inputs
* RS485 Modbus RTU (after a Modbus sensor is chosen)

### Planned Sensors

| Sensor              | Purpose                                  | Version 1               |
| ------------------- | ---------------------------------------- | ----------------------- |
| Air temperature     | Cooling                                  | SHT41, I²C              |
| Air humidity        | Cooling                                  | SHT41, I²C              |
| Soil moisture       | Watering control                         | DFRobot SEN0193, analog |
| Light intensity     | Lighting control                         | VEML7700, I²C           |
| Water tank level    | Pump safety                              | Float switch            |
| Soil temperature    | Root zone monitoring                     | Not yet                 |
| Flow sensor         | Pump and irrigation feedback             | Not yet                 |
| Optional CO₂ sensor | Future ventilation optimization          | Not yet                 |
| Optional pH sensor  | Future nutrient monitoring               | Not yet                 |
| Optional EC sensor  | Future nutrient concentration monitoring | Not yet                 |

### RS485 Bus

Remote sensor boards communicate with the STM32H7 main board using Modbus RTU over RS485.

RS485 connector example:

```text
A
B
GND
+12V or +5V
```

RS485 design notes:

* Use twisted pair wiring for A/B
* Use daisy-chain topology
* Avoid star topology
* Add 120 ohm termination at both ends of the bus
* Add bias resistors where needed
* Add TVS protection for long cables
* Use Modbus RTU addressing for remote sensor nodes

RS485 does not require Ethernet. A regular 4-pin connector, screw terminal, JST, or industrial connector is enough.

---

# Software Architecture

---

## STM32H7 Main Firmware

The STM32H7 firmware is responsible for real-time greenhouse operation.

### Firmware Modules

```text
firmware/stm32h7_main_controller/
├── Core/
│   └── main.c           Start-up and the three FreeRTOS tasks
├── App/
│   ├── control.c        Modes, commands, faults and safety limits
│   ├── watering.c       When the pump runs
│   ├── lighting.c       Light hours and brightness
│   ├── cooling.c        Fan speed
│   ├── messages.c       Reads and writes the JSON lines
│   └── settings.c       Adjustable values and their limits
└── Drivers/
    ├── board_pins.h     Every pin, frequency and polarity
    ├── outputs.c        PWM timers and the pump pin
    ├── analog.c         Soil moisture, pump current and float switch
    ├── i2c_sensors.c    SHT41 and VEML7700, with HAL
    ├── serial.c         Link to the ESP32
    ├── storage.c        Settings in flash, backup registers
    └── watchdog.c       Restarts the chip if the program hangs
```

### STM32H7 Responsibilities

The STM32H7 main controller handles:

* Sensor sampling
* Control logic
* Actuator command generation
* Fault detection
* Safety shutdown
* Local automation
* Manual command validation
* Settings
* Watchdog supervision

The STM32H7 must not depend on the dashboard for safe operation.

---

## ESP32 Communication Board Firmware

The ESP32 communication board firmware acts as a bridge between the STM32H7 main board and the MQTT broker.

### Firmware Modules

```text
firmware/esp32_ethernet_comm_board/main/
├── main.c               The loop that connects everything
├── bridge.c             Which line belongs to which topic
├── link.c               Serial line to the STM32H7
├── network.c            Ethernet and the time
└── mqtt.c               Connection to the broker
```

### ESP32 Responsibilities

The ESP32 communication board handles:

* Ethernet initialization
* Getting an address from the router (DHCP)
* MQTT broker connection
* MQTT reconnect handling
* Publishing STM32H7 data to MQTT topics
* Receiving dashboard commands from MQTT
* Translating MQTT commands into JSON-line UART messages
* Sending commands to the STM32H7 main board
* Reporting network and MQTT status

---

## MQTT Architecture

The greenhouse system uses MQTT for communication with the dashboard and server layer.

### Typical Network Setup

```text
Greenhouse Communication Board
        |
        | Ethernet
        v
MQTT Broker
        |
        v
Node-RED Dashboard
```

Broker (Mosquitto) and dashboard (Node-RED) run in Docker on the same computer, started with one command. That can be a PC, a server or a Raspberry Pi.

---

## MQTT Topics and Payloads

All topics start with `greenhouse/`. The ESP32 publishes each line from the STM32H7 unchanged, so a payload also contains `type` and often `name`.

### From the Greenhouse

| Topic                                                                       | Sent         | Retained |
| --------------------------------------------------------------------------- | ------------ | -------- |
| `sensors/air_temperature`, `sensors/air_humidity`, `sensors/light_lux`      | Every 5 s    | No       |
| `sensors/soil_moisture/zone1`, `sensors/water_level`                        | Every 5 s    | No       |
| `actuators/pump1`, `actuators/led1`, `actuators/led2`, `actuators/fan1`     | On change    | Yes      |
| `system/status`, `system/faults`                                            | On change    | Yes      |
| `system/heartbeat`                                                          | Every 2 s    | No       |
| `system/network`                                                            | On change    | Yes      |
| `config/<name>`, one per setting                                            | On change    | Yes      |
| `acks`                                                                      | Per command  | No       |

```json
{"type":"sensor","name":"soil_moisture/zone1","value":48.0,"unit":"%","raw":38560,"status":"ok"}
{"type":"sensor","name":"air_temperature","status":"failed"}
{"type":"actuator","name":"led1","brightness_percent":60,"status":"ok"}
{"type":"actuator","name":"fan1","speed_percent":50,"status":"ok"}
{"type":"network","status":"online","controller":"online"}
{"type":"ack","id":55,"status":"rejected","reason":"low_water_level"}
```

`system/faults` always holds the full list of active faults. If the ESP32 disappears, the broker itself publishes `"status":"offline"` to `system/network`.

### Commands

| Topic                                      | Payload                                                          |
| ------------------------------------------ | ---------------------------------------------------------------- |
| `commands/pump1/set`                       | `{"id":1,"state":"on","duration_s":5}` or `{"id":2,"state":"off"}` |
| `commands/led1/set`, `commands/led2/set`   | `{"id":3,"brightness_percent":60,"ramp_time_s":5}`               |
| `commands/fan1/set`                        | `{"id":4,"speed_percent":70}`                                    |
| `commands/mode/set`                        | `{"id":5,"value":"manual"}`, `"auto"` or `"idle"`                |
| `commands/config/set`                      | `{"id":6,"name":"soil_dry","value":35}`                          |
| `commands/system/set`                      | `{"id":7,"action":"stop"}` or `"clear_faults"`                   |

* Pump, light and fan commands only work in manual mode.
* Every command needs a new `id`. A repeated one gets the same answer again, but does not run again.
* Never publish a command as retained. The ESP32 ignores retained commands, because an old one could otherwise run after every reconnection.
* Everything is published with QoS 0. The [design](docs/superpowers/specs/2026-12-22-greenhouse-software-design.md#messages) explains why, and lists all settings and rejection reasons.

---

## Node-RED Workflow

Node-RED is the dashboard. It connects to the MQTT broker and:

* Shows sensor values, charts, outputs and faults
* Sends commands, and shows whether they were accepted
* Changes the settings

![The dashboard](docs/images/dashboard.png)

Node-RED should not replace the STM32H7 safety logic. It may request actuator actions, but the STM32H7 decides whether those actions are safe.

---

## System State Machine

The user chooses the mode: automatic, manual or idle. The STM32H7 reports one of these states:

| State          | Description                                                                      |
| -------------- | -------------------------------------------------------------------------------- |
| INIT           | Starting                                                                         |
| AUTO_CONTROL   | Automatic watering, lighting and cooling                                         |
| MANUAL_CONTROL | Commands from the dashboard. Returns to automatic after 60 minutes without one   |
| IDLE           | All outputs off                                                                  |
| FAULT          | A fault stops the part it affects. The rest continues in the current mode        |
| SAFE_SHUTDOWN  | All outputs off, after the stop button or three unexpected resets in a short time. Ends with *Clear faults* or a full power cut |

---

## Fault Handling

| Fault                  | Response                                                     | Ends                        |
| ---------------------- | ------------------------------------------------------------ | --------------------------- |
| `low_water_level`      | Pump off                                                     | By itself                   |
| `pump_overcurrent`     | Pump off (once a current sensor is fitted)                   | *Clear faults* button       |
| `pump_daily_limit`     | Pump off                                                     | When the 24 hours are over  |
| `watering_ineffective` | Automatic watering stops, because the soil does not get wetter | *Clear faults* button     |
| `soil_sensor_failed`   | Automatic watering stops                                     | By itself                   |
| `air_sensor_failed`    | Fan at 50 % or more                                          | By itself                   |
| `light_sensor_failed`  | Lights at a fixed brightness during light hours              | By itself                   |
| `high_temperature`     | Lights off, fan at 100 %                                     | By itself, below 37 °C      |
| `comm_timeout`         | None. The greenhouse continues on its own                    | By itself                   |
| `unexpected_reset`     | Shown as a warning. The third in a short time stops everything | *Clear faults* button     |
| `settings_invalid`     | Default settings are used                                    | When a setting is changed   |

An invalid command is rejected with a reason. The [system checklist](docs/system_checklist.md) shows how to cause most of these faults.

Not detected in version 1, because there is no sensor for it: LED driver overtemperature, fan failure, missing water flow and power rail faults.

The communication board and dashboard show faults, but the STM32H7 main controller makes all safety decisions.

---

## Optional Future Camera and AI Architecture

Camera and AI are not included in version 1.

A future version may use PC/server-based image analysis.

```text
Camera
   |
   v
PC / Server
   |
   v
OpenCV / AI model
   |
   v
MQTT results
   |
   v
Node-RED Dashboard
```

Possible future features:

* Periodic image capture
* Timelapse generation
* Leaf color analysis
* Growth tracking
* Pest detection
* Disease detection
* Water stress estimation

Embedded AI may be explored later, but it is not part of the first hardware revision.

---

# Development Phases

---

## Phase 0: Requirements and Planning

* [x] Define greenhouse size: 40 × 40 × 60 cm
* [x] Select external power supply: 12 V, 12.5 A
* [x] Select main controller: STM32H7
* [x] Select communication board: ESP32-WROOM-32 + LAN8720
* [x] Select main-to-comm protocol: JSON-lines over UART
* [x] Select sensor bus: Modbus RTU over RS485
* [x] Define actuator count: 1 pump, 2 LED strips, 1 fan, no valves
* [x] Define pump voltage/current: 12 V, max 2.2 A
* [x] Define fan type: 12 V 2-wire fan
* [x] Define communication board power approach: 5 V input with onboard 3.3 V regulator
* [x] Create initial power budget
* [x] Define safety requirements
* [x] Define system state machine
* [x] Measure LED strip forward voltage
* [x] Define LED strip target current
* [x] Define LED strip maximum power
* [ ] Select exact 2-wire fan
* [x] Select exact STM32H7 part or development board
* [x] Select exact RS485 transceiver
* [x] Select exact 5 V and 3.3 V regulators
* [x] Create initial BOM
* [ ] Create final schematic block diagram


---

## Phase 1: Basic STM32H7 Prototype

The lessons in [firmware/lessons](firmware/README.md#lessons-roadmap) are the test programs.

* [x] Select STM32H7 development board: NUCLEO-H743ZI2
* [ ] Test outputs with LEDs or a meter (lesson 09)
* [ ] Test ADC readings and float switch (lesson 10), calibrate the soil sensor
* [ ] Test I²C sensors (lesson 11)
* [ ] Test link, storage and watchdog (lesson 12)
* [ ] Test JSON-lines over the USB console
* [ ] Test pump driver
* [ ] Test LED driver prototype
* [ ] Test fan driver, choose PWM frequency and slowest speed

---

## Phase 2: ESP32 Ethernet Communication Prototype

* [x] Select a board with ESP32-WROOM-32 and LAN8720: Olimex ESP32-GATEWAY
* [x] Write the program: Ethernet, time, MQTT, UART link, reconnecting
* [ ] Buy the board
* [ ] Bring up ESP32 Ethernet
* [ ] Connect to the MQTT broker
* [ ] Connect the UART link to the STM32H7
* [ ] See sensor data and send a command from the dashboard

---

## Phase 3: Node-RED and MQTT Dashboard

Tested with the simulator.

* [x] Set up Mosquitto and Node-RED in Docker
* [x] Show sensors, charts, outputs, state and faults
* [x] Control mode, pump, LED 1, LED 2 and fan
* [x] Show whether a command was accepted
* [x] Change the settings
* [x] Write a simulator that runs the real control rules
* [ ] Optional: add database logging
* [ ] Optional: add Grafana dashboard

---

## Phase 4: STM32H7 Firmware

Ticked means written, and tested on a Mac or in the emulator. The tests on the board are in Phase 1 and Phase 6.

* [x] Drivers: outputs, ADC, I²C sensors, UART, storage, watchdog
* [x] Rules: watering, lighting, cooling
* [x] Modes, commands, faults and safety limits
* [x] Settings, stored in flash
* [x] JSON-lines protocol
* [x] Main program with three FreeRTOS tasks
* [ ] RS485 driver and Modbus RTU master, once a sensor is chosen

---

## Phase 5: PCB Design

What the software needs from the boards: [study page 9](docs/study/09-custom-pcb.md).

* [ ] Power board schematic
* [ ] Power board layout
* [ ] STM32H7 main board schematic
* [ ] STM32H7 main board layout
* [ ] Driver board schematic
* [ ] Driver board layout
* [ ] ESP32-WROOM-32 + LAN8720 communication board schematic
* [ ] ESP32-WROOM-32 + LAN8720 communication board layout
* [ ] Sensor interface schematic
* [ ] Sensor interface layout
* [ ] Add debug headers
* [ ] Add test points
* [ ] Add connector labels
* [ ] Run ERC checks
* [ ] Run DRC checks
* [ ] Order prototype PCBs

---

## Phase 6: Integration Testing

Steps and expected results: [system checklist](docs/system_checklist.md).

* [ ] Test power rails
* [ ] Test STM32H7 boot and debug
* [ ] Test sensor readings
* [ ] Test pump output
* [ ] Test LED1 output
* [ ] Test LED2 output
* [ ] Test fan output
* [ ] Test RS485 Modbus RTU communication
* [ ] Test ESP32 Ethernet communication
* [ ] Test MQTT publishing
* [ ] Test MQTT command receiving
* [ ] Test Node-RED dashboard
* [ ] Test manual control
* [ ] Test automatic watering
* [ ] Test lighting schedule
* [ ] Test cooling logic
* [ ] Test fault handling
* [ ] Test watchdog recovery

---

## Phase 7: Future Camera and Analysis

* [ ] Decide camera type
* [ ] Capture periodic images
* [ ] Store timestamped images
* [ ] Display latest image in dashboard
* [ ] Generate timelapse
* [ ] Run basic OpenCV analysis
* [ ] Publish analysis results over MQTT
* [ ] Explore AI model inference on PC/server

---

## Phase 8: Future STM32 Ethernet Communication Board

* [ ] Select STM32 with native Ethernet MAC
* [ ] Select Ethernet PHY
* [ ] Design STM32 Ethernet comm board
* [ ] Port MQTT gateway firmware
* [ ] Test STM32 Ethernet bring-up
* [ ] Test MQTT connection
* [ ] Validate compatibility with existing STM32H7 main board protocol
* [ ] Compare ESP32 and STM32 communication implementations

---

# Repository Structure

```text
├── docs/
│   ├── study/                        One page per part of the software. Start here
│   ├── superpowers/                  Design and build plan
│   ├── system_checklist.md           Tests for the finished greenhouse
│   ├── requirements.md
│   ├── system_architecture.md
│   ├── initial_bom.md
│   └── power_budget.md
├── firmware/
│   ├── stm32h7_main_controller/      The greenhouse program
│   ├── esp32_ethernet_comm_board/    The network program
│   ├── common/                       JSON reader for both chips
│   ├── lessons/                      Small programs, one topic each
│   ├── platform/                     Start-up code, clock, FreeRTOS setup
│   ├── tests/                        Tests that run on a Mac
│   ├── tools/                        Emulator, debugger configuration
│   └── third_party/                  Libraries (git submodules)
└── software/
    ├── mosquitto/                    MQTT broker
    ├── node_red/                     Dashboard
    └── simulator/                    A greenhouse without hardware
```

---

# Learning Objectives

This project is designed to build practical experience in:

* STM32H7 firmware development
* Bare-metal embedded programming
* Timer and PWM control
* ADC and sensor reading
* UART, I²C, SPI, and RS485 communication
* Modbus RTU
* ESP32 Ethernet development
* LAN8720 Ethernet PHY integration
* MQTT communication
* Node-RED dashboard development
* Power electronics
* Motor driver design
* Constant-current LED driver design
* PCB schematic and layout design
* Fault handling and safety logic
* Modular embedded system architecture
* System integration and testing

---

# Future Improvements

* Multi-zone irrigation
* Valve support
* Advanced lighting profiles
* CO₂ monitoring and control
* Nutrient dosing
* pH and EC sensing
* InfluxDB and Grafana integration
* Home Assistant integration
* Camera-based plant health monitoring
* AI-based pest/disease detection
* Predictive watering model
* Remote firmware updates
* CAN-based modular expansion
* Future STM32 Ethernet communication board

---

# Current Project Status

The version 1 software is written. Next come the bench tests of the drivers (Phase 1) and the ESP32 board (Phase 2).

| Part                       | State                                                               |
| -------------------------- | ------------------------------------------------------------------- |
| STM32H7 program            | Runs in the emulator. Not yet tested on hardware                    |
| ESP32 program              | Compiles. Message handling tested on a Mac. Not yet tested on hardware |
| Broker and dashboard       | Work with the simulator                                             |
| Modbus over RS485          | Not written. It needs a chosen sensor                               |
| Power, driver and other PCBs | Not designed yet                                                  |
