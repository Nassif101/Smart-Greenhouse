# STM32H7 main controller

The program that runs the greenhouse, on an STM32H743ZIT6 (for now on the NUCLEO-H743ZI2 board).

| Folder | Content |
|---|---|
| `Core/main.c` | Start-up and the three FreeRTOS tasks |
| `App/` | Rules and messages in plain C. No hardware, so the tests run them on a Mac |
| `Drivers/` | Everything that touches the chip. All pins are in `board_pins.h` |

Study pages: [docs/study](../../docs/study). They follow the order in which the parts were built.

State: runs in the emulator, not yet tested on hardware.

## Build options

| Option | Effect |
|---|---|
| `-DLINK_ON_USB=ON` | The JSON lines use the USB console instead of the pins for the ESP32 |
| `-DPUMP_CURRENT_FITTED=ON` | The pump current is measured and checked |

## Try it on the board, without an ESP32

```bash
cd firmware
cmake --preset debug -DLINK_ON_USB=ON
cmake --build --preset debug --target flash_greenhouse_main_controller
tio -b 115200 /dev/cu.usbmodem*
```

Type or paste a line, then press Enter. `tio` does not show what you type.

```json
{"type":"command","id":1,"target":"mode","value":"manual"}
{"type":"command","id":2,"target":"fan1","speed_percent":60}
{"type":"command","id":3,"target":"pump1","state":"on","duration_s":5}
{"type":"command","id":4,"target":"system","action":"stop"}
{"type":"command","id":5,"target":"system","action":"clear_faults"}
```

Use a new `id` each time. A repeated one gets the old answer and does nothing.

- Without a float switch, connect PE4 to GND. Otherwise the tank counts as empty, and the pump is rejected with `low_water_level`.
- After lesson 12, the first start reports damaged settings (`settings_invalid`), because the lesson uses the same place in flash. That is normal, and ends when you change a setting.

CMake remembers the options. Go back with `cmake --preset debug -DLINK_ON_USB=OFF`.
