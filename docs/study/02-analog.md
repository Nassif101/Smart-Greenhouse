# 2. Analog inputs and float switch

Code: [analog.c](../../firmware/stm32h7_main_controller/Drivers/analog.c), [analog.h](../../firmware/stm32h7_main_controller/Drivers/analog.h). Bench program: [lesson 10](../../firmware/lessons/10_analog/main.c).

## What it does

It measures two voltages, soil moisture and pump current, and reads the float switch in the water tank.

## The path of one value

1. The soil sensor gives a voltage, for example 1.9 V. Dry soil gives a higher voltage than wet soil.
2. `analog_soil_raw` converts it 16 times and returns the average, here about 37700 (65535 would be 3.3 V).
3. `analog_soil_percent` compares it with the values you measured in dry and wet soil, and returns a percentage.

## Things to notice

- **Every wait has a limit.** A broken ADC costs at most about a millisecond per reading, so the rest of the greenhouse keeps running.
- **Failures lean to the safe side.** A failed soil reading becomes 0, which counts as "sensor unplugged" and stops automatic watering. A failed current reading becomes 99 A, which stops the pump. A cut float switch wire reads as "low water".
- **One gap to know about:** if the wire of a fitted pump current sensor breaks, the reading can be anything, including a harmless-looking 0. When you choose that sensor, add a resistor that pulls the pin high, so that a broken wire reads as too much current.
- **The believable range is 0.3 to 3.1 V.** The 100 kΩ resistor to ground makes an unplugged sensor read about 0 V instead of a random value.
- The ADC must be woken, calibrated and enabled in a fixed order. Calibration measures the ADC's own errors, so that it can subtract them.

## In the manual (RM0433)

"Analog-to-digital converters (ADC)": the parts on deep power-down, the voltage regulator, calibration, and single conversion mode.

## Try it

Remove the 100 kΩ resistor, unplug the sensor, and watch the raw value while you move your hand near the wire. Then put the resistor back.
