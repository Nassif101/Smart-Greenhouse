# 4. Control rules

Code: [watering.c](../../firmware/stm32h7_main_controller/App/watering.c), [lighting.c](../../firmware/stm32h7_main_controller/App/lighting.c), [cooling.c](../../firmware/stm32h7_main_controller/App/cooling.c), [settings.c](../../firmware/stm32h7_main_controller/App/settings.c). Test: [test_rules.c](../../firmware/tests/test_rules.c). No board needed.

## What it does

These files decide when to water, how bright the lights are and how fast the fan runs. They know nothing about pins or registers. They get numbers and return numbers, so the same code runs on the STM32 and in tests on the Mac.

## The path of one decision

1. The soil reads 30 %, which is below `soil_dry` (35 %).
2. `watering_step` changes from `IDLE` to `PULSE`, sets a 2 s countdown and returns true. The pump runs.
3. Every call takes `dt_ms` off the countdown. At zero the phase becomes `SOAK`, for 10 minutes.
4. After the soak it looks at the soil again. Below `soil_wet` (55 %) it starts the next pulse, otherwise it goes back to `IDLE`.

## Things to notice

- **Time is passed in.** No function reads a clock. A test can run an hour of greenhouse time in a few milliseconds.
- **Every switch has two limits.** Watering starts at 35 % and stops at 55 %. The fan starts at 26 °C and stops at 25 °C. With one limit, a small wobble in the reading would switch the pump or fan on and off all the time. This is called hysteresis.
- **State is in a structure.** `watering_t` holds everything that watering remembers. The functions have no hidden variables, so each test starts from a clean one.
- **Watering checks itself.** If three pulses add less than 2 points, the tank, hose or sensor has a problem. It stops instead of pumping on. A pulse that you cut short counts as well.
- **The lights change slowly.** The light sensor also sees our own lights. Fast changes would overshoot and flicker. With strong lamps and a very low `light_target`, you may still see the brightness move up and down by 1 or 2 %.

## Try it

In `settings.h`, change `CHECK_PULSES` from 3 to 2. Before you run the Mac tests, write down which checks in `test_rules.c` will fail and why. Then change it back.
