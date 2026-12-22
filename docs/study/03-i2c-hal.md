# 3. I²C sensors with HAL

Code: [i2c_sensors.c](../../firmware/stm32h7_main_controller/Drivers/i2c_sensors.c), [i2c_sensors.h](../../firmware/stm32h7_main_controller/Drivers/i2c_sensors.h). Bench program: [lesson 11](../../firmware/lessons/11_i2c_hal/main.c).

## What it does

It reads air temperature and humidity (SHT41) and light (VEML7700). Both sensors share two wires, a clock and a data line. Each sensor answers only to its own address.

## The path of one value

1. `sht41_read` sends the command `0xFD` to address `0x44`.
2. It waits 10 ms while the sensor measures. FreeRTOS runs other tasks meanwhile.
3. It reads 6 bytes: temperature, checksum, humidity, checksum.
4. If both checksums match, the raw numbers become °C and %. Otherwise the reading is thrown away.

## HAL compared with registers

| | Registers (`outputs.c`, `analog.c`) | HAL (this file) |
|---|---|---|
| Setup | You write each bit | You fill in a structure and call `HAL_..._Init` |
| Waiting | Your own loop with a limit | Built in, with a timeout in ms |
| Errors | You check the flags | Each call returns `HAL_OK` or an error |
| To learn what happens | Read the reference manual | Read ST's source as well |

HAL saves the most work here, because one I²C transfer needs many steps and has many ways to fail.

## Things to notice

- **Two owners of one timer.** HAL and FreeRTOS both expect to use SysTick. Our own `HAL_GetTick` lets HAL read FreeRTOS's clock instead.
- **A stuck bus.** If the STM32 restarts during a transfer, a sensor can keep the data line low forever. `free_bus` sends clock pulses until the sensor lets go, nine at most.
- **Unplugging is normal.** A light sensor that lost power starts switched off, so the driver checks its settings before every reading. This is why lesson 11 prints `VEML7700 failed` once after power-up and once after you plug the sensor back in.
- **A sensor that is not linear.** Above about 1000 lux the VEML7700 reads too low: full sun, 100,000 lux, would show as about 22,000. `veml7700_lux` applies the maker's correction formula.

## In the manuals

- RM0433, "Inter-integrated circuit (I2C) interface": the part on master mode and the `TIMINGR` register
- The SHT41 and VEML7700 datasheets, for commands and the SHT41 formulas
- Vishay application note 84323, "Designing the VEML7700 Into an Application", for lux per count and the correction formula

## Try it

Stop in the debugger inside `HAL_I2C_Master_Transmit` and step through it. Find the line that writes `CR2` to start the transfer.
