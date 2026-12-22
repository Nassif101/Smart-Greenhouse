# STM32H743ZI Firmware & Learning Track

This directory contains:

1. **Shared bare-metal/RTOS platform (`platform/`)** — C startup code, linker script, CMSIS/HAL/LL libraries, FreeRTOS v11, and NUCLEO-H743ZI2 board helpers.
2. **Numbered educational lessons (`lessons/`)** — progressive standalone examples from raw register blinky to HAL/LL comparison and FreeRTOS queues.
3. **Smart Greenhouse Main Controller (`stm32h7_main_controller/`)** — the program that runs the greenhouse. See its [README](stm32h7_main_controller/README.md) and the [study pages](../docs/study/README.md).
4. **ESP32 communication board (`esp32_ethernet_comm_board/`)** — the network program. It has its own build tool, see its [README](esp32_ethernet_comm_board/README.md).
5. **Tests that run on the Mac (`tests/`)**, and a small JSON reader for both chips (`common/`).

---

## Hardware Target

- **Board:** ST NUCLEO-H743ZI2 (MB1364)
- **MCU:** STM32H743ZIT6 (Cortex-M7, 2 MB Flash, 1 MB RAM)
- **On-board pins:**
  - `LD1` Green LED: `PB0` (also `TIM3_CH3`, AF2)
  - `LD2` Yellow LED: `PE1`
  - `LD3` Red LED: `PB14`
  - `B1` User Button: `PC13` (active HIGH)
  - `ST-LINK/V3` Virtual COM Port: `USART3` on `PD8` (TX, AF7) / `PD9` (RX, AF7)

---

## Prerequisites (macOS)

Installed via Homebrew:

- `gcc-arm-embedded` (`arm-none-eabi-gcc`, `arm-none-eabi-gdb`, newlib-nano)
- `cmake` and `ninja`
- `open-ocd` and `stlink`
- `tio` (serial terminal for the ST-LINK VCP)

Recommended VS Code extensions (listed in `.vscode/extensions.json`):

- **Cortex-Debug** (`marus25.cortex-debug`)
- **CMake Tools** (`ms-vscode.cmake-tools`)
- **clangd** (`llvm-vs-code-extensions.vscode-clangd`)

---

## Building & Flashing

From `firmware/`:

```bash
# Configure (Debug preset: -Og -g3, exports compile_commands.json)
cmake --preset debug

# Build all lessons + greenhouse_main_controller
cmake --build --preset debug
```

Flash any target over the NUCLEO's built-in ST-LINK/V3 using OpenOCD:

```bash
cmake --build build/debug --target flash_lesson_01_blinky_baremetal
cmake --build build/debug --target flash_greenhouse_main_controller
```

Open the serial console (115200 8N1) for UART lessons and the greenhouse controller:

```bash
tio -b 115200 /dev/cu.usbmodem*
```

---

## Tests on the Mac

They check the control rules, messages and calculations, without a board. In the top folder of the repository:

```bash
cmake -S firmware/tests -B firmware/build/tests
cmake --build firmware/build/tests
ctest --test-dir firmware/build/tests --output-on-failure
```

---

## The Greenhouse in the Emulator

Runs the real STM32 program on the Mac, without a board. It needs [Renode](https://renode.io) in `~/Applications`. Build first, then use three terminals, all in the top folder of the repository:

```bash
firmware/tools/emulate.sh greenhouse_main_controller   # 1: the emulator, change the world here
tio /tmp/stm32-console                                 # 2: the USB console, shows the start
tio /tmp/stm32-link                                    # 3: the line to the ESP32, type commands here
```

For example, paste these into terminal 3, each followed by Enter. Every new command needs a new `id`:

```json
{"type":"command","id":1,"target":"mode","value":"manual"}
{"type":"command","id":2,"target":"pump1","state":"on","duration_s":9}
```

While the pump runs, empty the tank in terminal 1: `gpioPortE OnGPIO 4 true`. The emulator shows what the program does. It cannot show whether circuits, timing or real sensors work.

---

## Lessons Roadmap

| Target | Topic | Libraries Used |
|---|---|---|
| `lesson_01_blinky_baremetal` | Register-level GPIO (`RCC`, `MODER`, `BSRR`) at 64 MHz HSI | CMSIS only |
| `lesson_02_systick_button_exti` | SysTick 1 ms interrupt + `PC13` button EXTI interrupt | CMSIS + `stm32h7_time` |
| `lesson_03_clocks_pll_400mhz` | PWR LDO/VOS1 + Flash 2WS + 8 MHz HSE bypass + PLL1 -> 400 MHz | CMSIS + `stm32h7_board` |
| `lesson_04_uart_printf` | Register-level USART3 VCP + `printf()` + interactive console | CMSIS + `stm32h7_board` |
| `lesson_05_pwm_timer` | TIM3 CH3 hardware PWM on `PB0` (LD1 breathing) | CMSIS + `stm32h7_board` |
| `lesson_06_reg` / `_ll` / `_hal` | Same LED + UART task written with Registers, LL, and HAL | Compare code & binary size |
| `lesson_07_freertos_blinky` | Independent FreeRTOS tasks (`vTaskDelayUntil`, stack high-water mark) | FreeRTOS v11 |
| `lesson_08_freertos_queues_sync` | Button EXTI ISR -> `vTaskNotifyGiveFromISR` -> Queue -> Controller task | FreeRTOS v11 |
| `lesson_09_outputs` | Bench test: LED strips, fan and pump pin | The greenhouse's own driver |
| `lesson_10_analog` | Bench test: soil sensor, pump current and float switch | The greenhouse's own driver |
| `lesson_11_i2c_hal` | Bench test: SHT41 and VEML7700 | The greenhouse's own driver, HAL |
| `lesson_12_link_storage_watchdog` | Bench test: ESP32 link, saved settings and watchdog | The greenhouse's own drivers |

---

## Debugging in VS Code

1. Plug in the NUCLEO-H743ZI2 via the ST-LINK USB-C / Micro-USB connector (`CN1`).
2. Open the Run & Debug panel (`Cmd+Shift+D`).
3. Choose:
   - **Debug: Greenhouse Main Controller (FreeRTOS)** — includes FreeRTOS task awareness and live STM32H743 peripheral register inspection via `tools/svd/STM32H743.svd`.
   - **Debug: Pick Lesson Target** — prompts for any lesson ELF.
   - **Debug: Lesson 01 Bare-Metal (Stop at Reset_Handler)** — lets you step through `startup_stm32h7.c` before `main()` runs.

---

## Submodules

Dependencies in `firmware/third_party/` are pinned git submodules:

- `cmsis_core` (`v5.9.0_20250520`)
- `cmsis_device_h7` (`v1.10.8`)
- `stm32h7xx_hal_driver` (`v1.11.7`)
- `freertos_kernel` (`V11.3.3`)
- `jsmn` (`v1.1.0`)

On a fresh clone, run:

```bash
git submodule update --init --recursive
```
