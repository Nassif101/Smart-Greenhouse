# Study pages

One page per part of the software. Each one says what the part does, follows one value through the code, names the manual sections, and ends with something to try.

The pages follow the order in which the parts were built, and that is also a good order to read them in.

| Page | About | Needs a board? |
|---|---|---|
| [1. Outputs](01-outputs.md) | PWM timers and pins, with registers | To try it |
| [2. Analog inputs](02-analog.md) | ADC and float switch, with registers | To try it |
| [3. I²C sensors](03-i2c-hal.md) | The same kind of work with ST's HAL library | To try it |
| [4. Control rules](04-control-rules.md) | When to water, light and cool. Safety limits | No |
| [5. Link, storage, watchdog](05-link-storage-watchdog.md) | Interrupts, flash, surviving a reset | To try it |
| [6. Main program](06-main-program.md) | FreeRTOS tasks and queues | No, use the emulator |
| [7. ESP32 network program](07-esp32-network.md) | Ethernet and MQTT, with ESP-IDF | No |
| [8. Broker, dashboard, simulator](08-dashboard.md) | Node-RED flows | No |
| [9. Your own PCB](09-custom-pcb.md) | What changes in the code and in the schematic | No |

New to registers or FreeRTOS? Do [lessons 01 to 08](../../firmware/README.md#lessons-roadmap) first.

## Without a board

1. Start the [dashboard and simulator](../../software/README.md) and try the exercise on page 8. Then you know what the program should do.
2. Read page 4 and change a rule. The Mac tests show what your change affects.
3. Read page 6 and run the real program in the emulator.

## One command through everything

Follow one click on "Run the pump for 5 s". It passes through every layer:

| Step | Where | Page |
|---|---|---|
| Dashboard makes the command | Node-RED, flow *Commands* | 8 |
| ESP32 turns the topic into a line | `bridge_command` in `bridge.c` | 7 |
| STM32 receives the characters | `UART_IRQ_HANDLER` in `serial.c` | 5 |
| The line becomes a command | `messages_parse` in `messages.c` | 6 |
| Accepted or rejected | `control_command` in `control.c` | 4 |
| Pump on or off, 50 times per second | `control_step` in `control.c` | 4 |
| The pin changes | `outputs_pump` in `outputs.c` | 1 |

## When something puzzles you

- The tests in `firmware/tests/` show what each rule should do, with numbers.
- The [design](../superpowers/specs/2026-12-22-greenhouse-software-design.md) explains why it is built this way, and lists all settings, faults and messages.
- The [list of decisions](../superpowers/decisions.md) explains details that look odd at first.
