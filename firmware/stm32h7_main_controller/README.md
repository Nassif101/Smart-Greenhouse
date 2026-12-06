# STM32H7 Main Controller Firmware

Real-time greenhouse controller running FreeRTOS on the `STM32H743ZIT6` (currently targeting the `NUCLEO-H743ZI2` prototype board).

## Architecture

- `Core/main.c` — Brings up the 400 MHz clock tree, USART3 VCP, and FreeRTOS tasks (`control`, `sensors`, `comm`, `heartbeat`).
- `App/` — Greenhouse state machine (`INIT`, `SELF_TEST`, `IDLE`, `AUTO_CONTROL`, `MANUAL_CONTROL`, `FAULT`, `SAFE_SHUTDOWN`), central `safety_manager`, and actuator managers (`watering`, `lighting`, `cooling`).
- `Services/` — Mutex-protected JSON-lines `logger` and UART `command_parser`.
- `Drivers/` — Peripheral and sensor drivers to be implemented in Phase 1 (SHT41, VEML7700, SEN0193 ADC, TIM PWM, RS485 Modbus RTU, IWDG).

## Quick Test on NUCLEO-H743ZI2

```bash
cd firmware
cmake --build build/debug --target flash_greenhouse_main_controller
tio -b 115200 /dev/cu.usbmodem*
```

You should see LD1 Green blinking every 2 s and JSON-lines heartbeats printed over serial. Sending `{"type":"command","target":"mode","value":"manual"}` followed by Enter switches the state machine to `MANUAL_CONTROL` and replies with an `ack`.
