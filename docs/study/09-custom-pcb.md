# 9. Your own PCB

Code: [board_pins.h](../../firmware/stm32h7_main_controller/Drivers/board_pins.h), [board_clock.c](../../firmware/platform/board/board_clock.c), [network.c](../../firmware/esp32_ethernet_comm_board/main/network.c).

## What stays the same

Use the same chip, STM32H743ZIT6, and the same pins. Then the rules, messages, drivers, tests, broker and dashboard stay as they are. The core voltage setting stays too, because this chip has only one regulator, the LDO.

## What changes on the STM32

| On the NUCLEO | On your PCB | In the code |
|---|---|---|
| The programmer supplies an 8 MHz clock signal | 8 MHz crystal | `board_clock.c`: delete the line with `RCC_CR_HSEBYP`. Keep it if you use an oscillator chip |
| | Another frequency, a multiple of 4 MHz | `DIVM1` = MHz / 4 in `board_clock.c`, and `HSE_VALUE` in `platform/CMakeLists.txt` |
| Programmer on the board | Header with 3.3 V, GND, PA13 (SWDIO), PA14 (SWCLK) and NRST, for an external ST-LINK | Nothing |
| Console over the same USB cable | Header with PD8, PD9 and GND, for a 3.3 V USB serial adapter | Nothing |
| Loads switch on with a high signal | Your circuits | `..._ACTIVE_HIGH` in `board_pins.h` |
| No pump current sensor | Sensor fitted | `PUMP_AMPS_PER_VOLT` and `PUMP_CURRENT_FITTED` in `board_pins.h` |

A pin on another port or timer also needs its clock and AF number changed in the driver.

## What the software needs from the schematic

This is not the full list of parts. Follow the reference design in AN4938 for the rest.

- **About 10 kΩ on each driver input**, pulling to "off". Until the program runs, nothing else holds the loads off.
- **100 kΩ from PA3 to ground**, and about 4.7 kΩ from PB8 and PB9 to 3.3 V, if the sensor modules do not have them. With a pump current sensor, also about 100 kΩ from PC0 to 3.3 V.
- **VREF+ to VDDA.** Without it the ADC measures nonsense.
- **VBAT to 3.3 V with 100 nF, and no battery.** The program knows a supply dip by its backup registers, which normally forget everything in a power cut. With a battery, every power cut would count as an unexpected reset.
- **Both VCAP pins connected together, each with 2.2 µF.** PDR_ON to 3.3 V. BOOT0 to ground through 10 kΩ. 100 nF at each VDD pin, plus 4.7 µF.

## The ESP32 board

Olimex publishes the schematic of the ESP32-GATEWAY. If you copy its Ethernet part, `network.c` stays the same. Otherwise check the pins at its top, and `clock_mode` if the LAN8720 gets its 50 MHz from its own oscillator (`EMAC_CLK_EXT_IN`, GPIO 0). GPIO 0 also decides how the ESP32 starts, so that oscillator must be off until it has started. The link's pins are in `link.c`, the LED's in `main.c`.

## The first start, without pump and lights

1. Lesson 01 needs no crystal. If PB0 blinks, supply and programmer work.
2. Lesson 03 needs the crystal. If it does not blink, the program waits in `board_clock.c` for `HSERDY`.
3. Lesson 04 tests the console, lessons 09 to 12 the drivers. Then follow the [checklist](../system_checklist.md).

## In the manuals

ST AN4938, "Getting started with STM32H74xI/G and STM32H75xI/G MCU hardware development": power supply scheme, clocks, boot, debug. RM0433: "HSE oscillator". ST also publishes the schematic of the NUCLEO (MB1364).

## Try it

Which two numbers change for a 24 MHz crystal? And why does 25 MHz need more than that? The comments in `board_clock.c` help.
