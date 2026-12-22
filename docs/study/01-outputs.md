# 1. Outputs

Code: [outputs.c](../../firmware/stm32h7_main_controller/Drivers/outputs.c), [board_pins.h](../../firmware/stm32h7_main_controller/Drivers/board_pins.h). Bench program: [lesson 09](../../firmware/lessons/09_outputs/main.c).

## What it does

It switches the pump on or off, and sets the two LED strips and the fan to a percentage using PWM: the pin is on for part of each period and off for the rest.

## The path of one value

`outputs_led(0, 25)` sets LED 1 to 25 %:

1. `pwm_compare(25, 1000)` gives 250, because one LED period is 1000 counts.
2. 250 goes into `TIM3->CCR1`.
3. TIM3 counts from 0 to 999 once per millisecond. PC6 is high while the count is below 250.

After that the timer works alone. The processor does nothing until the value changes.

## Things to notice

- The timer clock is 200 MHz, twice the 100 MHz of its bus, because the bus clock is divided down. Dividing by 200 (`PSC` = 199) gives one count per microsecond.
- The LEDs and fan use different timers, because channels of one timer share a frequency.
- `outputs_init` sets every output to "off" before it connects the pins. With a circuit where low means "on", the other order would start the pump for a moment.
- From reset until `outputs_init` has run, the chip does not drive these pins at all. Only a pull-down resistor on each driver input keeps the loads off during that time, which includes programming the chip.
- `pwm_compare` limits its input, so a wrong value can never give a strange signal.

## In the manual (RM0433)

- "General-purpose timers (TIM2/TIM3/TIM4/TIM5)", section "PWM mode"
- "General-purpose I/Os (GPIO)", register descriptions for `MODER`, `AFR` and `BSRR`

## Try it

Set `LED_PWM_HZ` to 20 and set an LED to 50 %. You can now see it flicker, because the pulses are slow enough for your eyes. Then try 10: the build stops with an explanation, because the timer can only count to 65536.
