# Greenhouse software design

Date: 2026-12-22. Status: approved by the owner on 2026-12-22.

## Purpose

Build all the software for the version 1 greenhouse: STM32 drivers and control logic, ESP32 network code, MQTT broker setup and the dashboard. The owner will study the code, so it must be small, direct and precise. When two designs work equally well, the one that is easier to read wins.

## Goals

- The STM32H743 runs the greenhouse by itself: watering, lighting and cooling.
- It keeps running safely when the ESP32, network, broker or dashboard is down.
- The dashboard shows live values and faults, and can send commands. Every command is accepted, or rejected with a reason.
- Each driver can be tested alone on the bench before it joins the main program.
- The control rules can be run and tested on a Mac with no hardware.

## Not in version 1

Camera, AI, valves, more than one watering zone, a database, Grafana, remote firmware updates, and custom PCB work.

## What would make this a failure

- Following one command, such as "pump on", means opening many files.
- A layer or option exists that nothing uses.
- The dashboard, broker or ESP32 can make the pump run when the STM32 considers it unsafe.

## Decided by the owner

- STM32H7 is the main controller. The ESP32 only handles communication.
- STM32 drivers use direct registers, except I²C, which uses ST's HAL library, so both styles can be studied.
- Claude writes everything, including the drivers and the network code.

## Approaches considered

| Approach | Trade-off | Result |
|---|---|---|
| Direct registers everywhere | Smallest and most visible, but I²C needs a lot of setup code | Not chosen |
| HAL everywhere | Least driver code, but hides how the chip works | Not chosen |
| Registers, with HAL for I²C | Two styles in one project, which is the point here | **Chosen by the owner** |

## Overview

```text
sensors --> STM32H743 (all decisions) --> pump, 2 LED strips, fan
                 |
                 | JSON lines, UART 115200 8N1
                 v
             ESP32 (passes messages) -- Ethernet --> Mosquitto <--> Node-RED
```

## Files

The README lists 35 source files. This design has 19. Existing board files (startup, clock, debug serial port, FreeRTOS setup) are reused. The current stub files in `App/` and `Services/` are replaced.

```text
firmware/stm32h7_main_controller/
  Core/main.c            start-up and the three tasks
  App/control.c          modes, faults, commands; calls the three files below
  App/watering.c         when to run the pump
  App/lighting.c         schedule and brightness
  App/cooling.c          fan speed
  App/messages.c         read and write JSON lines
  App/settings.c         adjustable values and their limits
  Drivers/board_pins.h   every pin, frequency and polarity, in one place
  Drivers/outputs.c      PWM timers and the pump pin   (registers)
  Drivers/analog.c       soil moisture, pump current   (registers)
  Drivers/serial.c       UART link to the ESP32        (registers)
  Drivers/storage.c      flash and backup registers    (registers)
  Drivers/watchdog.c     independent watchdog          (registers)
  Drivers/modbus.c       RS485 Modbus master           (registers, built last)
  Drivers/i2c_sensors.c  SHT41 and VEML7700            (HAL)

firmware/esp32_ethernet_comm_board/main/
  main.c                 start-up
  network.c              Ethernet and time of day
  mqtt.c                 broker connection, publish, subscribe
  link.c                 UART link to the STM32
  bridge.c               turns STM32 lines into topics, and commands into lines

firmware/common/json.h   small JSON reader used by both chips
firmware/tests/          rule tests that run on the Mac
firmware/lessons/09...   one bench program per driver
software/                docker-compose file, Mosquitto config, Node-RED flows, simulator
docs/study/              one short page per build step
```

Files in `App/` contain no hardware code. They receive readings and the elapsed time, and return output values. This is what allows them to run on the Mac.

## STM32 program

Three FreeRTOS tasks:

| Task | Period | Job |
|---|---|---|
| control (highest priority) | 20 ms | Read float switch, pump current and soil moisture, run the rules, set the outputs, feed the watchdog |
| sensors | 1 s | Read SHT41 and VEML7700, and store the latest values and their age |
| link | 20 ms | Receive commands, send messages, save settings |

- Only the control task changes outputs. All data passes between tasks through queues: commands, answers, sensor readings and reports.
- The control task feeds the watchdog only if the other two tasks have reported in within the last 5 s. The watchdog timeout is 2 s.
- HAL and FreeRTOS both want the SysTick timer. FreeRTOS keeps it, and HAL's time functions are overridden to use the FreeRTOS tick. All HAL calls have a timeout.
- The debug serial port over USB stays available for logs. A build option also moves the JSON link onto it, so commands can be typed from a Mac without the ESP32.

### Pins

These match a published pin table for the STM32H743ZI. Positions on the NUCLEO-H743ZI2 headers must be checked against ST's manual UM2407 at first wiring.

| Signal | Pin | Function |
|---|---|---|
| LED 1, LED 2 | PC6, PC7 | TIM3 channels 1 and 2, 1 kHz |
| Fan | PD12 | TIM4 channel 1, frequency set on the bench |
| Pump | PD13 | On/off output |
| I²C clock, data | PB8, PB9 | I2C1, 100 kHz |
| Soil moisture | PA3 | ADC1 input 15 |
| Pump current | PC0 | ADC1 input 10 |
| Float switch | PE4 | Input with pull-up |
| ESP32 link TX, RX | PD5, PD6 | USART2 |
| RS485 TX, RX, direction | PE8, PE7, PE9 | UART7 with hardware direction control |

The ESP32 side is described under "ESP32 program".

## Control rules

### Modes

`AUTO`, `MANUAL` and `IDLE` (all outputs off). The system starts in `AUTO`.

The README's state names are still reported, with two differences:

- `FAULT` is not a separate mode. A fault only stops the part it affects, and the rest continues in the current mode. The reported state is `INIT` during start-up, `SAFE_SHUTDOWN` if active, `FAULT` if a fault is blocking an output, and otherwise the mode.
- `SELF_TEST` is dropped, because a sensor that does not respond already shows up as a fault.

Mode rules:

- Pump, light and fan commands are accepted only in `MANUAL`.
- Entering `MANUAL` turns the pump off and leaves the lights and fan as they were.
- `MANUAL` returns to `AUTO` after 60 minutes without a command, so plants are not forgotten.
- `SAFE_SHUTDOWN` turns everything off. It is triggered by the dashboard's stop button, or by three unexpected resets (watchdog or supply dip) within 10 minutes plus two times `soak_s`, which is 30 minutes with the default settings. That catches a pump that pulls the supply down at every pulse, because pulses are `soak_s` apart. It ends with `clear_faults` or a full power cut, and then returns to `AUTO`. Pump, light and fan commands are rejected meanwhile, but mode and settings can be changed. So the owner can choose `IDLE` or a lower limit before `clear_faults` starts everything again.

### What survives a restart

The STM32's backup registers keep their content through a reset, but not through a full power cut. After every control step, and before the outputs change, they store: a pressed stop, latched faults, pump seconds used, time left in the 24-hour window and in the current soak, and the unexpected-reset count.

Without this, a pump that pulls the supply down could reset the STM32 and start again all day, each time with a fresh daily limit. After a full power cut the system starts clean in `AUTO`, so plants are looked after when power returns.

### Watering

1. When soil moisture falls below `soil_dry`, run the pump for `pulse_s`.
2. Wait `soak_s` for the water to spread, then read again.
3. Repeat until moisture reaches `soil_wet`.

Limits that apply in every mode:

- All pump time, automatic and manual, counts toward one limit, `pump_daily_s`, for each 24 hours.
- A manual run is at most 10 s, with at least 30 s between runs. A new run is rejected with `pump_busy` until then. "Pump off" is always accepted.

There is no automatic watering in the first 60 s after start-up.

### Lighting

Between `light_on` and `light_off`, the light sensor's reading is held near `light_target`: brightness moves by 1 % per second, up or down, and stays put when the reading is within 10 % of the target. Outside those hours the lights are off.

The time of day comes from the network through the ESP32. After start-up the lights stay off for 30 s while waiting for the time. If it is still unknown, the moment of start-up is treated as `light_on`, so plants still get a normal day.

### Cooling

- Below `fan_on_temp` the fan is off. From there it rises in a straight line from `fan_min` to 100 % at `fan_full_temp`. It switches off again 1 °C below `fan_on_temp`.
- Humidity above `humidity_max` runs the fan at 40 % or more, until humidity is 5 points lower.
- The fan starts at 100 % for 1 s, because a 2-wire fan may not start at low power.

### Faults

| Fault | Detected when | Response | Clears |
|---|---|---|---|
| `low_water_level` | Float switch open for 2 s | Pump off | Closed for 10 s |
| `pump_overcurrent` | Over 3 A for 100 ms, ignoring the first 500 ms | Pump off | `clear_faults` |
| `pump_daily_limit` | `pump_daily_s` used up | Pump off | New 24-hour window |
| `watering_ineffective` | Three pulses raise moisture by less than 2 points | Automatic watering stops | `clear_faults` |
| `soil_sensor_failed` | Reading outside the possible range | Automatic watering stops | By itself |
| `air_sensor_failed` | No good reading for 10 s | Fan at 50 % in `AUTO`, at least 50 % in `MANUAL` | By itself |
| `light_sensor_failed` | No good reading for 10 s | Lights at `light_fallback` during light hours | By itself |
| `high_temperature` | Air at 40 °C or more | Lights off and fan at 100 %, in `AUTO` and `MANUAL` | A good reading below 37 °C |
| `comm_timeout` | Nothing from the ESP32 for 10 s | Warning only | By itself |
| `unexpected_reset` | Last restart was caused by the watchdog or a supply dip | Warning only | `clear_faults` |
| `settings_invalid` | Saved settings fail their checksum | Defaults are used | Next save |

The float switch is wired so that a cut wire reads as low water.

### Settings

All of these can be changed from the dashboard. The STM32 checks the range, saves the value in the last 128 KB sector of its flash with a checksum, and reports it back. Each save uses the next free part of the sector, so a power cut during a save leaves the previous settings intact. The exception is the one save in 1024 that has to erase the sector first, which takes one to two seconds. The linker file is changed so that code cannot use that sector.

| Setting | Default | Range |
|---|---:|---|
| `soil_dry` / `soil_wet` | 35 / 55 % | 0-100, dry at least 5 below wet |
| `soil_raw_dry` / `soil_raw_wet` | set by calibration | raw ADC values |
| `pulse_s` / `soak_s` | 2 / 600 s | 1-10 / 60-3600 |
| `pump_daily_s` | 60 s | 5-600, more than three times `pulse_s` |
| `light_on` / `light_off` | 06:00 / 22:00 | minutes after midnight |
| `light_target` | 8000 lux | 0-50000 |
| `light_fallback` | 70 % | 0-100 |
| `fan_on_temp` / `fan_full_temp` | 26 / 32 °C | 10-45, on at least 1 below full |
| `fan_min` | 30 % | 20-100 |
| `humidity_max` | 80 % | 30-100 |

These defaults are starting points. The pump in the parts list is large for a 40 × 40 cm box, so measure its flow before setting pulse times. Until the soil sensor is calibrated, `soil_sensor_failed` stays active and automatic watering does not run.

The manual run limits, the 3 A limit and the 37 and 40 °C limits are constants in the code, not settings.

## Messages

Each message is one JSON object on one line, at most 256 characters. A longer or invalid line is discarded up to its end and never partly executed. When the receiver notices a lost or damaged character, it cuts the line there, so that both pieces are invalid. Damage that the UART does not notice stays possible, because the link has no checksum.

### STM32 to ESP32

The ESP32 picks the topic from `type` and `name`, then publishes the line unchanged. All topics start with `greenhouse/`.

| `type` | Sent | Topic | Retained |
|---|---|---|---|
| `sensor` | Every 5 s | `sensors/<name>` | No |
| `actuator` | On change | `actuators/<name>` | Yes |
| `faults` | On change, with the full list | `system/faults` | Yes |
| `status` | On change | `system/status` | Yes |
| `heartbeat` | Every 2 s | `system/heartbeat` | No |
| `config` | On change | `config/<name>` | Yes |
| `ack` | Once per command | `acks` | No |

All of these use QoS 0. TCP already delivers everything in order while the connection lasts, and after a new connection the STM32 sends all retained messages again. With QoS 1, the MQTT client would repeat old messages after that, and the dashboard could show an old state.

```json
{"type":"sensor","name":"air_temperature","value":24.7,"unit":"C","status":"ok"}
{"type":"faults","active":["low_water_level"]}
{"type":"ack","id":55,"status":"rejected","reason":"low_water_level"}
```

Sensor names are `air_temperature`, `air_humidity`, `soil_moisture/zone1`, `light_lux` and `water_level` (`ok` or `low`). A failed sensor is sent with `"status":"failed"` and without a value. The soil message always carries the `raw` ADC value too, because calibration needs it before the percentage is known. The STM32 sends every retained message again when the ESP32 reports that MQTT has connected, and after its own restart.

### ESP32 to STM32

| Message | Content |
|---|---|
| `command` | From `commands/<target>/set`; the ESP32 adds `type` and `target` |
| `network` | MQTT status, plus `local_s` (seconds since local midnight) once known. Sent every 5 s and on change |

```json
{"type":"command","id":55,"target":"pump1","state":"on","duration_s":10}
{"type":"command","id":56,"target":"led1","brightness_percent":60,"ramp_time_s":5}
{"type":"command","id":57,"target":"fan1","speed_percent":70}
{"type":"command","id":58,"target":"mode","value":"manual"}
{"type":"command","id":59,"target":"config","name":"soil_dry","value":35}
{"type":"command","id":60,"target":"system","action":"stop"}
{"type":"network","mqtt":"up","local_s":51234}
```

`system` actions are `stop` and `clear_faults`. Every command needs an `id`, a whole number that fits in 32 bits. The STM32 remembers the last 8 ids. A repeated `id` is acknowledged again but not run again, because MQTT can deliver a message twice. The dashboard starts its ids from the current Unix time, so they do not repeat after a restart. `stop` always runs, even with a repeated or missing `id`.

Rejection reasons are `invalid_json`, `unknown_target`, `missing_field`, `out_of_range`, `not_in_manual`, `pump_busy`, `safe_shutdown`, `controller_offline`, `controller_busy`, or the name of the fault that blocks the action.

### Changes from the README

- Acknowledgements and settings get topics, which the README does not define.
- Actuator topics lose their last part (`actuators/pump1`, not `actuators/pump1/state`).
- Faults are sent as one full list. With one retained message per fault on a single topic, only the last fault would be kept.

## ESP32 program

Board: **Olimex ESP32-GATEWAY, hardware revision F or newer**. It has an ESP32-WROOM-32E, a LAN8720-type Ethernet chip, a network socket and a USB programming port on one board, so it matches the planned custom board and needs no Ethernet wiring.

An ESP32-S3 cannot be used here. It has no built-in Ethernet controller, so it cannot drive a LAN8720.

| Signal | ESP32 pin |
|---|---|
| Link to STM32, TX | GPIO 32 (extension pin 13) |
| Link from STM32, RX | GPIO 16 (extension pin 11) |
| Status LED (on the board) | GPIO 33 |
| Ethernet MDC, MDIO | GPIO 23, 18, address 0 |
| Ethernet clock | 50 MHz output on GPIO 17 |
| Ethernet chip power | GPIO 5 |

TX goes to the STM32's RX (PD6), RX to its TX (PD5), and the grounds must be connected. Both boards use 3.3 V signals. Check these pins against the schematic for the delivered revision before wiring.

Written in C with the current stable ESP-IDF, with the version pinned. The LAN87xx Ethernet driver and the MQTT client come from Espressif's component registry.

- It makes no control decisions and stores no commands. If the STM32 has been silent for 10 s, commands are rejected with `controller_offline`.
- It reconnects to Ethernet and MQTT by itself. The MQTT session is not kept, so commands sent while it was offline are not run later.
- `system/network` is retained and has a last-will message, so the dashboard shows when the ESP32 disappears.
- Broker address, login and time zone are set with ESP-IDF's configuration menu and are not committed to git.

## Broker and dashboard

Mosquitto and Node-RED run in Docker on the owner's Mac, started with one command. Both need a password, and passwords stay out of git. The dashboard uses `@flowfuse/node-red-dashboard`.

```text
+----------------------------------------------------------+
| AUTO_CONTROL     Controller online     [ STOP ]          |
| Faults: none                           [ Clear faults ]  |
+------------------+------------------+--------------------+
| Air 24.7 C       | Soil 48 %        | Light 7900 lux     |
| Humidity 61 %    | Water level ok   | 24 h charts        |
+------------------+------------------+--------------------+
| Mode  ( Auto | Manual | Idle )                           |
| Pump  [ Run 5 s ]     Fan  ----o---- 40 %                |
| LED 1 ------o-- 60 %  LED 2 ------o-- 60 %               |
| Last command: accepted                                   |
+----------------------------------------------------------+
| Settings: one field per setting, with a Save button      |
+----------------------------------------------------------+
```

Node-RED only displays values and sends commands. It contains no automation rules. If no acknowledgement arrives within 3 s, it shows "no reply".

## Testing

- **On the Mac:** tests for every control rule, fault, message and setting, plus sensor and Modbus calculations.
- **On the bench:** each driver has a small lesson program that uses the real driver file, with written steps and the expected result. The owner runs these, because they need the hardware.
- **Whole system:** a checklist covering network loss, a pulled sensor, an open float switch, a stopped task (watchdog), a reset during watering, a restart at night and a repeated command.

A driver counts as finished only after its bench test passes on the real board. Until then it is described as "compiles, not yet tested on hardware".

## Build order

Each step ends with a working result and a short study page.

1. Outputs: lights, fan and pump pin
2. Analog inputs and float switch
3. I²C sensors with HAL
4. Control rules, with tests on the Mac
5. Messages, serial link and saved settings
6. Full STM32 program with watchdog
7. ESP32: Ethernet, MQTT, link and time
8. Broker and dashboard
9. Modbus over RS485, once a Modbus sensor is chosen (separate plan)
10. Update the README and other docs to match

## Hardware this design depends on

- **Float switch:** not on the parts list. Without it the pump never runs.
- **Pump current sensor:** not selected yet. Until it is fitted, `PUMP_CURRENT_FITTED` in `board_pins.h` stays 0, which turns the overcurrent check off, and the start-up message says so. The fuse is then the only overcurrent protection.
- **Soil sensor pull-down:** a resistor of about 100 kΩ from the soil input to ground. Without it, an unplugged sensor can look like dry soil and start watering.
- **Outputs off at reset:** the STM32 does not drive its pins while it is starting or being programmed, so the driver board must hold the loads off. Put a pull-down resistor (about 10 kΩ) on the input of each gate driver. One on the MOSFET gate alone is not enough, because the gate driver is stronger.
- **Debugging:** outputs keep their last state while the program is paused at a breakpoint, so unplug the pump first.
- **2-wire fan:** the docs say 2-wire, and the README also says 3-wire and 4-wire. This design uses 2-wire. A stopped fan can then only be noticed through `high_temperature`.

These README faults cannot be detected with the current parts: LED driver overtemperature, power rail faults, and direct fan failure or missing water flow. `watering_ineffective` partly covers missing flow.

## Needed from the owner before wiring

- Before step 1: the schematic of the owner's own pump, light and fan circuits. The code assumes a high signal means "on" for all four outputs. If a circuit inverts the signal, its polarity is changed in `board_pins.h`. Until a circuit is ready, its output is tested with an LED or a meter.
- Before step 7: the ESP32-GATEWAY. The README marks Ethernet as working, but that code is not in the repository, so step 7 starts with a separate Ethernet test.

## Left to the builder

Register values and I²C timing, queue and stack sizes, the JSON parser (a small one without dynamic memory, such as jsmn), number formatting, test layout, and exact dashboard styling.
