# Greenhouse Software Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build the STM32 firmware, ESP32 network firmware, broker setup and dashboard for the version 1 greenhouse.

**Architecture:** The STM32H743 makes every decision in plain C files that also compile on a Mac, with thin drivers around them. The ESP32 passes JSON lines between a UART and MQTT. Mosquitto and Node-RED run in Docker and only display and send commands.

**Tech Stack:** C11, CMSIS registers, ST HAL (I²C only), FreeRTOS 11.3.3, jsmn 1.1.0, ESP-IDF 6.1.1, `espressif/lan87xx` 1.1.0, `espressif/mqtt` 1.2.0, `eclipse-mosquitto:2.0.23`, `nodered/node-red:5.0.12`, `@flowfuse/node-red-dashboard` 1.41.0.

**Spec:** `docs/superpowers/specs/2026-12-22-greenhouse-software-design.md`

## Global Constraints

- The owner will study this code. Prefer the shorter, more direct version. No layer, option or helper that nothing uses.
- `App/` files include no hardware or FreeRTOS headers.
- Calculations inside drivers are `static inline` functions in the driver's header, and that header includes no chip header, so Mac tests can use them.
- STM32 drivers use direct registers. Only `i2c_sensors.c` uses HAL.
- Every pin, PWM frequency, polarity and electrical limit is in `Drivers/board_pins.h`.
- Each register block has a comment naming the reference manual (RM0433) section it follows.
- All timing in `App/` uses elapsed milliseconds (`dt_ms`) and countdowns, never absolute time. This avoids the 49-day millisecond overflow.
- A driver not yet tried on the board is reported as "compiles, not yet tested on hardware".
- Passwords, `sdkconfig` and `.env` are never committed.
- Commits carry no Claude attribution or co-author line. Do not push unless the owner asks.
- Work on a branch named `greenhouse-software`, created from `STM32-training`.
- Each task's study page is at most one screen: what it does, the path a value takes through the code, which manual sections to read, and one thing to try.

## Review Focus

1. **Power is cut while settings are being saved.** The STM32 must start with defaults and `settings_invalid`, not crash on every start. (Task 8)
2. **Light hours cross midnight**, such as 20:00 to 08:00. The lights must be on at 23:00 and 07:59. (Task 5)
3. **A command payload carries its own `target` or `type`.** The topic decides the target, so a pump message can never become something else. (Task 10)
4. **Two linked settings are raised together**, such as dry 35→60 and wet 55→80. Both must be accepted. (Task 12)
5. **Temperatures between -1 and 0 °C.** They must be sent as `-0.5`, not `0.5`. (Task 7)

## Commands used throughout

```bash
# Mac tests (run from the repository root)
cmake -S firmware/tests -B firmware/build/tests && cmake --build firmware/build/tests && ctest --test-dir firmware/build/tests --output-on-failure
# STM32 build
cd firmware && cmake --preset debug && cmake --build --preset debug
# Flash one target, then open the console
cmake --build build/debug --target flash_<name> && tio -b 115200 /dev/cu.usbmodem*
```

---

# Part A: STM32

### Task 1: Outputs driver and test project

**Files:**
- Create: `firmware/stm32h7_main_controller/Drivers/board_pins.h`, `Drivers/outputs.h`, `Drivers/outputs.c`
- Create: `firmware/tests/CMakeLists.txt`, `firmware/tests/test.h`, `firmware/tests/test_outputs.c`
- Create: `firmware/lessons/09_outputs/main.c`, `docs/study/01-outputs.md`
- Modify: `firmware/lessons/CMakeLists.txt`

**Interfaces:**
- Produces:
  - `void outputs_init(void);` `void outputs_led(int channel, float percent);` (channel 0 or 1) `void outputs_fan(float percent);` `void outputs_pump(bool on);` `void outputs_all_off(void);`
  - `static inline uint32_t pwm_compare(float percent, uint32_t period)`
  - `test.h`: macros `CHECK(cond)`, `CHECK_NEAR(a, b, eps)`, `CHECK_STR(a, b)` and `TEST_END()`, which returns non-zero if any check failed
  - `tests/CMakeLists.txt`: function `greenhouse_test(name sources...)`, building with the Mac compiler, `-Wall -Wextra -fsanitize=address,undefined`

- [ ] **Step 1: Write the test project and `test_outputs.c`**

```c
CHECK(pwm_compare(0.0f, 1000) == 0);
CHECK(pwm_compare(50.0f, 1000) == 500);
CHECK(pwm_compare(100.0f, 1000) == 1000);
CHECK(pwm_compare(120.0f, 1000) == 1000);
CHECK(pwm_compare(-5.0f, 1000) == 0);
CHECK(pwm_compare(NAN, 1000) == 0);
```

- [ ] **Step 2: Run the Mac tests.** Expected: build fails, `outputs.h` not found.
- [ ] **Step 3: Write `board_pins.h`** with the spec's pin table, `LED_PWM_HZ 1000`, `FAN_PWM_HZ 100`, `LED_ACTIVE_HIGH 1`, `FAN_ACTIVE_HIGH 1`, `PUMP_ACTIVE_HIGH 1`, `PUMP_CURRENT_FITTED 0`, `PUMP_AMPS_PER_VOLT 1.0f`.
- [ ] **Step 4: Write `outputs.c`.** TIM3 channels 1 and 2 on PC6 and PC7, TIM4 channel 1 on PD12 (all AF2), counter at 1 MHz from the 200 MHz timer clock, as in lesson 5. PD13 is a plain output. Set every output to its off level before switching its pin from input to output.
- [ ] **Step 5: Run the Mac tests.** Expected: `test_outputs` passes.
- [ ] **Step 6: Write `lesson_09_outputs`:** keys `1`, `2`, `f` step LED 1, LED 2 and the fan through 0, 25, 50, 100 %; `p` runs the pump for 1 s; `0` turns everything off. Print each change.
- [ ] **Step 7: Build the STM32 project.** Expected: `lesson_09_outputs.elf` with no warnings.
- [ ] **Step 8: Write the study page and commit** `add output driver, bench lesson and Mac test project`.
- [ ] **Step 9 (owner, on the bench):** run the lesson with an LED or meter on each pin. PD12, PC6 and PC7 follow the percentages, PD13 is high for 1 s, and all are off after reset. Then try the fan at 30, 100 and 25000 Hz and keep the best `FAN_PWM_HZ`.

### Task 2: Analog inputs and float switch

**Files:**
- Create: `Drivers/analog.h`, `Drivers/analog.c`, `firmware/tests/test_analog.c`, `firmware/lessons/10_analog/main.c`, `docs/study/02-analog.md`
- Modify: `firmware/lessons/CMakeLists.txt`, `firmware/tests/CMakeLists.txt`

**Interfaces:**
- Produces:
  - `void analog_init(void);` `uint16_t analog_soil_raw(void);` (average of 16) `float analog_pump_amps(void);` `bool analog_water_present(void);` (true when PE4 reads low, switch closed)
  - `static inline bool analog_soil_percent(uint16_t raw, int32_t raw_dry, int32_t raw_wet, float *percent)`: false when the reading cannot be trusted
- These functions are called from one task only, because they share ADC1.

- [ ] **Step 1: Write `test_analog.c`**

```c
float p;
CHECK(analog_soil_percent(50000, 50000, 25000, &p) && p == 0.0f);
CHECK(analog_soil_percent(25000, 50000, 25000, &p) && p == 100.0f);
CHECK(analog_soil_percent(37500, 50000, 25000, &p)); CHECK_NEAR(p, 50.0f, 0.01f);
CHECK(analog_soil_percent(52000, 50000, 25000, &p) && p == 0.0f);   /* drier than calibration */
CHECK(!analog_soil_percent(100, 50000, 25000, &p));                 /* unplugged: pulled to ground */
CHECK(!analog_soil_percent(65000, 50000, 25000, &p));               /* shorted to supply */
CHECK(!analog_soil_percent(37500, 0, 0, &p));                       /* not calibrated */
CHECK(!analog_soil_percent(37500, 37600, 37500, &p));               /* calibration points too close */
```

- [ ] **Step 2: Run the Mac tests.** Expected: build fails, `analog.h` not found.
- [ ] **Step 3: Write the driver.** Trusted raw range is 6000 to 61500 (0.3 to 3.1 V), and the two calibration points must differ by at least 1000. ADC1 is 16-bit, single conversion, clocked from `per_ck` (64 MHz HSI) divided by 4. Follow the RM0433 start-up order: leave deep power-down, start the regulator, calibrate, enable. Every wait loop has a limit, so a failed ADC returns 0 instead of hanging. With `PUMP_CURRENT_FITTED` at 0, `analog_pump_amps()` returns 0.
- [ ] **Step 4: Run the Mac tests.** Expected: pass.
- [ ] **Step 5: Write `lesson_10_analog`:** once per second print soil raw value and volts, pump amps, and `water: present` or `water: low`. Build with no warnings.
- [ ] **Step 6: Write the study page and commit** `add analog and float switch driver`.
- [ ] **Step 7 (owner):** PA3 at GND reads about 0 and at 3.3 V about 65535. PE4 open prints `low`, and to GND prints `present`. Note the raw values of the sensor in dry and in wet soil.

### Task 3: I²C sensors with HAL

**Files:**
- Create: `Drivers/i2c_sensors.h`, `Drivers/i2c_sensors.c`, `firmware/tests/test_i2c_sensors.c`, `firmware/lessons/11_i2c_hal/main.c`, `docs/study/03-i2c-hal.md`
- Modify: `firmware/lessons/CMakeLists.txt`, `firmware/tests/CMakeLists.txt`

**Interfaces:**
- Produces:
  - `void i2c_sensors_init(void);` `bool sht41_read(float *temp_c, float *humidity_pct);` `bool veml7700_read(float *lux);` `bool i2c_probe(uint8_t address);`
  - Inline: `uint8_t sht41_crc(const uint8_t two_bytes[2])`, `float sht41_temp_c(uint16_t raw)`, `float sht41_humidity(uint16_t raw)`, `float veml7700_lux(uint16_t raw)`
- `i2c_sensors_init()` and the reads are called from a FreeRTOS task, never before the scheduler starts, because HAL timeouts need a running tick.

- [ ] **Step 1: Write `test_i2c_sensors.c`**

```c
const uint8_t example[2] = {0xBE, 0xEF};
CHECK(sht41_crc(example) == 0x92);
CHECK_NEAR(sht41_temp_c(26214), 25.0f, 0.01f);
CHECK_NEAR(sht41_humidity(26214), 44.0f, 0.01f);
CHECK(sht41_humidity(0) == 0.0f);          /* formula gives -6, limited to 0 */
CHECK(sht41_humidity(65535) == 100.0f);    /* formula gives 119, limited to 100 */
CHECK_NEAR(veml7700_lux(1000), 2451.6f, 0.5f);   /* 2150.4 before correction */
```

- [ ] **Step 2: Run the Mac tests.** Expected: build fails, `i2c_sensors.h` not found.
- [ ] **Step 3: Write the driver.**
  - I2C1 on PB8 and PB9 (AF4, open drain), `Timing = 0x90C22731` for 100 kHz from the 100 MHz bus clock, pins set in `HAL_I2C_MspInit`.
  - SHT41 at address 0x44: send `0xFD`, wait 10 ms, read 6 bytes, check both checksums.
  - VEML7700 at address 0x10: write `0x1300` to register 0 (gain 1/8, 25 ms), read register 4, 2.1504 lux per count, then the correction formula from Vishay application note 84323.
  - Override `HAL_GetTick()` to return `xTaskGetTickCount()`, and `HAL_InitTick()` to do nothing. Every HAL call has a 50 ms timeout.
  - After three failed reads in a row, de-initialise and initialise I2C1 again.
- [ ] **Step 4: Run the Mac tests.** Expected: pass.
- [ ] **Step 5: Write `lesson_11_i2c_hal`** (one FreeRTOS task, links `stm32h7_hal` and `freertos_kernel`): list the addresses that answer, then print temperature, humidity and lux each second, or `failed`. Build with no warnings.
- [ ] **Step 6: Write the study page and commit** `add I2C sensor driver using HAL`. The page compares HAL with the register drivers and explains the correction formula for bright light.
- [ ] **Step 7 (owner):** the scan lists 0x10 and 0x44. Breath on the SHT41 raises humidity. Unplugging a sensor prints `failed`, and plugging it back recovers without a reset.

### Task 4: Settings

**Files:**
- Create: `App/settings.h`, `App/settings.c`, `firmware/tests/test_settings.c`
- Modify: `firmware/tests/CMakeLists.txt`

**Interfaces:**
- Produces:
  - `settings_t`: one `int32_t` per setting, named exactly as in the spec: `soil_dry, soil_wet, soil_raw_dry, soil_raw_wet, pulse_s, soak_s, pump_daily_s, light_on, light_off, light_target, light_fallback, fan_on_temp, fan_full_temp, fan_min, humidity_max`
  - `#define SETTING_COUNT 15`
  - `void settings_defaults(settings_t *s);` `bool settings_valid(const settings_t *s);`
  - `const char *settings_set(settings_t *s, const char *name, int32_t value);` returns NULL if accepted, otherwise `"unknown_target"` or `"out_of_range"`, and leaves `s` unchanged
  - `const char *settings_name(int i);` `int32_t settings_get(const settings_t *s, int i);`

- [ ] **Step 1: Write `test_settings.c`**

```c
settings_t s; settings_defaults(&s);
CHECK(settings_valid(&s));
CHECK(s.soil_dry == 35 && s.soil_wet == 55 && s.pulse_s == 2 && s.soak_s == 600);
CHECK(s.pump_daily_s == 60 && s.light_on == 360 && s.light_off == 1320 && s.light_target == 8000);
CHECK(s.light_fallback == 70 && s.fan_on_temp == 26 && s.fan_full_temp == 32);
CHECK(s.fan_min == 30 && s.humidity_max == 80 && s.soil_raw_dry == 0 && s.soil_raw_wet == 0);
CHECK(settings_set(&s, "soil_dry", 40) == NULL && s.soil_dry == 40);
CHECK_STR(settings_set(&s, "soil_dry", 51), "out_of_range");      /* needs 5 below wet */
CHECK(s.soil_dry == 40);
CHECK_STR(settings_set(&s, "fan_on_temp", 32), "out_of_range");   /* needs 1 below full */
CHECK_STR(settings_set(&s, "pulse_s", 11), "out_of_range");
CHECK_STR(settings_set(&s, "nonsense", 1), "unknown_target");
for (int i = 0; i < SETTING_COUNT; i++) CHECK(settings_set(&s, settings_name(i), settings_get(&s, i)) == NULL);
```

- [ ] **Step 2: Run the Mac tests.** Expected: build fails, `settings.h` not found.
- [ ] **Step 3: Write `settings.c`** around one constant table of `{name, offsetof, default, min, max}` with the spec's values. Light times are 0 to 1439, raw calibration values 0 to 65535. `settings_valid` checks the ranges and both pair rules, and `settings_set` tries the change on a copy.
- [ ] **Step 4: Run the Mac tests.** Expected: pass.
- [ ] **Step 5: Commit** `add settings table with limits`.

### Task 5: Watering, lighting and cooling rules

**Files:**
- Create: `App/watering.{h,c}`, `App/lighting.{h,c}`, `App/cooling.{h,c}`, `firmware/tests/test_rules.c`, `docs/study/04-control-rules.md`
- Modify: `firmware/tests/CMakeLists.txt`

**Interfaces:**
- Consumes: `settings_t`
- Produces:

```c
typedef enum { WATER_IDLE, WATER_PULSE, WATER_SOAK } water_phase_t;
typedef struct { water_phase_t phase; uint32_t left_ms; int pulses; float start_pct; bool ineffective; } watering_t;
bool  watering_step(watering_t *w, const settings_t *s, float soil_pct, bool allowed, uint32_t dt_ms); /* true = pump on */
void  watering_stop(watering_t *w, const settings_t *s);      /* end a pulse now and start the soak */

bool  lighting_is_day(const settings_t *s, int32_t day_ms);   /* day_ms = milliseconds since midnight */
float lighting_auto(float now_pct, const settings_t *s, bool lux_ok, float lux, uint32_t dt_ms);
float lighting_ramp(float now_pct, float target_pct, float pct_per_s, uint32_t dt_ms);

typedef struct { bool temp_on, humid_on, running; uint32_t kick_ms; } cooling_t;
float cooling_auto(cooling_t *c, const settings_t *s, float temp_c, float humidity_pct);
float cooling_kick(cooling_t *c, float wanted_pct, uint32_t dt_ms);   /* 100 % for the first second */
```

- [ ] **Step 1: Write `test_rules.c`** with default settings. `water(ms, soil)` steps in 20 ms and returns the milliseconds the pump was on.

```c
/* watering */
CHECK(water(3600000, 40) == 0);                       /* above soil_dry: nothing */
CHECK(water(2000, 30) == 2000);                       /* first pulse */
CHECK(water(599000, 30) == 0);                        /* soaking */
CHECK(water(4000, 50) == 2000);                       /* not yet at soil_wet: next pulse */
CHECK(water(1300000, 56) == 0 && w.phase == WATER_IDLE);
CHECK(water(1300000, 50) == 0);                       /* between dry and wet: does not start */
/* fresh watering_t, soil stuck at 30 */
CHECK(water(1900000, 30) == 6000 && w.ineffective);   /* three pulses, then stops */
/* fresh watering_t, during a pulse */
CHECK(!watering_step(&w, &s, 30, false, 20) && w.phase == WATER_SOAK);

/* lighting */
#define AT(h, m) (((h) * 60 + (m)) * 60000)
CHECK(!lighting_is_day(&s, AT(5,59)) && lighting_is_day(&s, AT(6,0)));
CHECK(lighting_is_day(&s, AT(21,59)) && !lighting_is_day(&s, AT(22,0)));
s.light_on = 1200; s.light_off = 480;                 /* 20:00 to 08:00 */
CHECK(lighting_is_day(&s, AT(23,0)) && lighting_is_day(&s, AT(7,59)) && !lighting_is_day(&s, AT(12,0)));
s.light_off = s.light_on; CHECK(!lighting_is_day(&s, AT(20,0)));
CHECK_NEAR(lighting_auto(50, &s, true, 5000, 1000), 51, 0.01f);
CHECK_NEAR(lighting_auto(50, &s, true, 8500, 1000), 50, 0.01f);   /* within 10 % */
CHECK_NEAR(lighting_auto(50, &s, true, 9000, 1000), 49, 0.01f);
CHECK_NEAR(lighting_auto(50, &s, false, 0, 1000), 51, 0.01f);     /* towards light_fallback */
CHECK(lighting_auto(100, &s, true, 0, 1000) == 100);
CHECK_NEAR(lighting_ramp(0, 60, 12, 1000), 12, 0.01f);
CHECK(lighting_ramp(59, 60, 12, 1000) == 60);

/* cooling, humidity 50 unless given */
CHECK(cooling_auto(&c, &s, 25.9f, 50) == 0);
CHECK_NEAR(cooling_auto(&c, &s, 26, 50), 30, 0.1f);
CHECK_NEAR(cooling_auto(&c, &s, 29, 50), 65, 0.1f);
CHECK(cooling_auto(&c, &s, 40, 50) == 100);
CHECK_NEAR(cooling_auto(&c, &s, 25.5f, 50), 30, 0.1f);  /* stays on until 1 C below */
CHECK(cooling_auto(&c, &s, 24.9f, 50) == 0);
CHECK(cooling_auto(&c, &s, 20, 81) == 40 && cooling_auto(&c, &s, 20, 76) == 40);
CHECK(cooling_auto(&c, &s, 20, 75) == 0);
CHECK_NEAR(cooling_auto(&c, &s, 29, 90), 65, 0.1f);     /* the higher demand wins */
CHECK(cooling_kick(&c, 30, 20) == 100);                 /* starting */
/* after 1000 ms of steps */ CHECK(cooling_kick(&c, 30, 20) == 30);
CHECK(cooling_kick(&c, 0, 20) == 0 && cooling_kick(&c, 30, 20) == 100);
```

- [ ] **Step 2: Run the Mac tests.** Expected: build fails, headers not found.
- [ ] **Step 3: Write the three files.** The soak countdown runs even when watering is not allowed. `ineffective` is decided when the third soak ends: less than 2 points gained since `start_pct`. Otherwise the count restarts from the current reading.
- [ ] **Step 4: Run the Mac tests.** Expected: pass.
- [ ] **Step 5: Write the study page and commit** `add watering, lighting and cooling rules`.

### Task 6: Control: modes, faults and commands

**Files:**
- Create: `App/control.h`, `App/control.c`, `firmware/tests/test_control.c`
- Modify: `firmware/tests/CMakeLists.txt`, `docs/study/04-control-rules.md`

**Interfaces:**
- Consumes: everything produced by Tasks 4 and 5
- Produces:

```c
typedef struct {
    float air_c, humidity_pct, lux, soil_pct, pump_amps;
    uint16_t soil_raw;
    uint32_t air_age_ms, lux_age_ms;      /* time since the last good reading */
    bool soil_ok, water_present;
} inputs_t;
typedef struct { bool pump; float led_pct[2]; float fan_pct; } outputs_t;

typedef enum { MODE_AUTO, MODE_MANUAL, MODE_IDLE } run_mode_t;
typedef enum { CMD_PUMP, CMD_LED, CMD_FAN, CMD_MODE, CMD_CONFIG, CMD_STOP, CMD_CLEAR_FAULTS, CMD_NETWORK } cmd_kind_t;
typedef struct {
    cmd_kind_t kind;
    bool has_id; uint32_t id;
    int led;               /* 0 or 1 */
    bool on;               /* pump */
    int32_t value;         /* seconds, percent, run_mode_t or setting value */
    int32_t ramp_s;
    char name[20];         /* setting name */
    bool mqtt_up; int32_t local_s;   /* network message; local_s is -1 when unknown */
} command_t;

typedef struct {           /* survives a reset; all times are what is left */
    uint32_t stopped, faults, pump_used_ms, window_left_ms, soak_left_ms, resets, resets_left_ms;
} control_backup_t;

typedef struct {           /* everything the outside world may be told */
    const char *state; run_mode_t mode; uint32_t faults;
    outputs_t out; inputs_t in; settings_t settings;
    uint32_t resend;       /* goes up when all retained messages must be sent again */
    uint32_t uptime_s;
} report_t;

#define FAULT_COUNT 11     /* bit order = order of the spec's fault table */
const char *control_fault_name(int bit);

void control_init(control_t *c, const settings_t *s, bool settings_bad, const control_backup_t *backup /* NULL after power-on */, bool unexpected_reset);
const char *control_command(control_t *c, const command_t *cmd);   /* NULL = accepted, otherwise the reason */
void control_step(control_t *c, const inputs_t *in, uint32_t dt_ms, outputs_t *out);
void control_get_backup(const control_t *c, control_backup_t *b);
void control_get_report(const control_t *c, report_t *r);
```

- [ ] **Step 1: Write `test_control.c`.** Helpers: `start()` resets to defaults with calibrated soil at 45 %, water present, 22 °C, 50 % humidity and 8000 lux. `run(ms)` steps in 20 ms and adds up `pump_ms`. `cmd(kind, value)` sends a command with the next id. `net(local_s)` sends a network message. One function per line group below.

```c
/* modes */
run(1000); CHECK_STR(state(), "AUTO_CONTROL");
CHECK_STR(cmd(CMD_FAN, 50), "not_in_manual");
CHECK(!cmd(CMD_MODE, MODE_MANUAL)); CHECK(!cmd(CMD_FAN, 50)); run(2000); CHECK(out.fan_pct == 50);
run(59 * 60000); CHECK_STR(state(), "MANUAL_CONTROL"); run(2 * 60000); CHECK_STR(state(), "AUTO_CONTROL");
CHECK(!cmd(CMD_MODE, MODE_IDLE)); run(20); CHECK(out.fan_pct == 0 && out.led_pct[0] == 0 && !out.pump);

/* manual pump */
CHECK(!pump_on(5)); run(20000); CHECK(pump_ms == 5000);
CHECK_STR(pump_on(5), "pump_busy"); run(16000); CHECK(!pump_on(5));
CHECK(!pump_off()); run(20); CHECK(!out.pump);
CHECK_STR(pump_on(11), "out_of_range"); CHECK_STR(pump_on(0), "out_of_range");
CHECK(!pump_off_in_auto());                                   /* always accepted, ends an automatic pulse */

/* daily limit covers automatic and manual time together */
/* manual 10 s runs every 40 s for one hour */ CHECK(pump_ms == 60000);
CHECK_STR(pump_on(5), "pump_daily_limit"); run(24 * 3600000); CHECK(!pump_on(5));

/* automatic watering waits 60 s after start-up */
in.soil_pct = 30; run(59000); CHECK(pump_ms == 0); run(3000); CHECK(pump_ms == 2000);

/* pump faults */
in.water_present = false; run(1900); CHECK(!has("low_water_level")); run(200); CHECK(has("low_water_level"));
CHECK_STR(pump_on(5), "low_water_level"); in.water_present = true; run(9900); CHECK(has("low_water_level")); run(200); CHECK(!has("low_water_level"));
/* 3.5 A from the moment the pump starts */ CHECK(pump_ms >= 500 && pump_ms <= 640 && has("pump_overcurrent"));
CHECK_STR(pump_on(5), "pump_overcurrent"); CHECK(!cmd(CMD_CLEAR_FAULTS, 0)); run(30000); CHECK(!pump_on(5));
in.soil_ok = false; /* auto, soil 30 % */ run(120000); CHECK(pump_ms == 0 && has("soil_sensor_failed"));
/* soil stuck at 30 % for one hour */ CHECK(has("watering_ineffective") && pump_ms == 6000);

/* heat and sensor loss */
in.air_c = 40; run(20); CHECK(out.fan_pct == 100 && out.led_pct[0] == 0 && has("high_temperature")); CHECK_STR(state(), "FAULT");
in.air_age_ms = 20000; run(20); CHECK(out.fan_pct == 100);    /* sensor lost while hot: stays hot */
in.air_age_ms = 0; in.air_c = 37; run(20); CHECK(has("high_temperature")); in.air_c = 36.9f; run(20); CHECK(!has("high_temperature"));
/* fresh start, air_age_ms = 10020 */ run(2000); CHECK(out.fan_pct == 50 && has("air_sensor_failed"));
/* same in MANUAL with fan set to 0 */ CHECK(out.fan_pct == 50);

/* time of day */
run(29000); CHECK(out.led_pct[0] == 0); run(10000); in.lux = 0; run(1000); CHECK(out.led_pct[0] > 0);  /* unknown: start-up = light_on */
net(3600); run(20); CHECK(out.led_pct[0] == 0);                                                     /* it is really 01:00 */
/* fresh start at 01:00, known at once, no light for one minute */ CHECK(max_led == 0);

/* stop, ids, link */
CHECK(!cmd(CMD_STOP, 0)); run(20); CHECK_STR(state(), "SAFE_SHUTDOWN"); CHECK(out.fan_pct == 0);
CHECK_STR(cmd(CMD_FAN, 50), "safe_shutdown"); CHECK(!cmd(CMD_CLEAR_FAULTS, 0)); CHECK_STR(state(), "AUTO_CONTROL");
/* same id twice: pump_on(5) id 7, wait 60 s, id 7 again */ CHECK(reason == NULL && pump_ms == 5000);
/* CMD_STOP with an id already used, and without any id */ CHECK_STR(state(), "SAFE_SHUTDOWN");
/* any other command without an id */ CHECK_STR(reason, "missing_field");
run(10100); CHECK(has("comm_timeout")); net(-1); run(20); CHECK(!has("comm_timeout"));
/* mqtt_up false to true, and the first network message, each raise report.resend by 1 */

/* restarts: take the backup, init again with it */
/* stopped before        */ CHECK_STR(state(), "SAFE_SHUTDOWN");
/* overcurrent before    */ CHECK(has("pump_overcurrent"));
/* 55 s of pump time used, then 10 s asked */ CHECK(pump_ms == 5000);
/* reset during a pulse  */ CHECK(b.soak_left_ms == 600000);
/* three unexpected resets within 30 min */ CHECK_STR(state(), "SAFE_SHUTDOWN");
/* three spread over 32 minutes         */ CHECK_STR(state(), "AUTO_CONTROL");
/* settings_bad = true   */ CHECK(has("settings_invalid")); CHECK(!config("soil_dry", 40)); CHECK(!has("settings_invalid"));
```

- [ ] **Step 2: Run the Mac tests.** Expected: build fails, `control.h` not found.
- [ ] **Step 3: Write `control.c`** in this order, one short function each: timers, faults, automatic outputs, manual outputs, safety limits last. The safety limits are the only place that can turn an output off against the mode's wish, so they can be read in one place.
  - `SAFE_SHUTDOWN` rejects pump on, light and fan commands. Mode and settings can still be changed, so that clear does not have to start everything again.
  - The last 8 ids are kept with their reasons, so a repeated id gets the same answer.
  - Command values: percentages 0 to 100, ramp 0 to 3600 s.
  - In `MANUAL`, the lights and fan keep their last automatic values until changed.
- [ ] **Step 4: Run the Mac tests.** Expected: pass.
- [ ] **Step 5: Add the order of the safety limits to the study page and commit** `add control logic with modes, faults and commands`.

### Task 7: Messages

**Files:**
- Create: `firmware/common/json.h`, `App/messages.h`, `App/messages.c`, `firmware/tests/test_messages.c`
- Add submodule: `firmware/third_party/jsmn` at tag `v1.1.0` from `https://github.com/zserge/jsmn`
- Modify: `firmware/tests/CMakeLists.txt`

**Interfaces:**
- Consumes: `command_t`, `report_t`, `settings_name`, `settings_get`, `control_fault_name`
- Produces:

```c
/* json.h, shared with the ESP32 */
typedef struct { const char *text; jsmntok_t tok[32]; int count; } json_t;
bool json_parse(json_t *j, const char *text, size_t len);          /* true only for one complete object */
bool json_string(const json_t *j, const char *key, char *out, size_t size);
bool json_int(const json_t *j, const char *key, int32_t *out);     /* whole numbers only */
bool json_uint(const json_t *j, const char *key, uint32_t *out);

/* messages.h */
#define LINE_MAX_LEN 256
typedef enum { LINE_NONE, LINE_READY, LINE_TOO_LONG } line_result_t;
typedef struct { char text[LINE_MAX_LEN + 1]; size_t len; bool skipping; } line_reader_t;
line_result_t line_feed(line_reader_t *r, char ch);
const char *messages_parse(const char *line, command_t *out);      /* NULL = fine, otherwise the reason; fills the id if there is one */
void messages_ack(char *buf, size_t size, bool has_id, uint32_t id, const char *reason);
typedef bool (*send_line_t)(const char *line);
bool messages_changes(const report_t *now, const report_t *last, bool all, send_line_t send);  /* false = a line did not fit */
bool messages_sensors(const report_t *now, send_line_t send);
bool messages_heartbeat(const report_t *now, send_line_t send);
```

- [ ] **Step 1: Write `test_messages.c`**

```c
/* parsing: every example command in the spec, plus */
CHECK(!messages_parse("{\"type\":\"command\",\"id\":55,\"target\":\"pump1\",\"state\":\"on\",\"duration_s\":10}", &c));
CHECK(c.kind == CMD_PUMP && c.has_id && c.id == 55 && c.on && c.value == 10);
CHECK(!messages_parse("{\"type\":\"network\",\"mqtt\":\"up\"}", &c)); CHECK(c.mqtt_up && c.local_s == -1);
CHECK_STR(messages_parse("{\"type\":\"command\",\"id\":1,\"target\":\"pump1\",\"state\":\"on\"}", &c), "missing_field");
CHECK_STR(messages_parse("{\"type\":\"command\",\"id\":1,\"target\":\"pump9\"}", &c), "unknown_target"); CHECK(c.id == 1);
CHECK_STR(messages_parse("{\"type\":\"command\",\"id\":1,", &c), "invalid_json");
CHECK_STR(messages_parse("hello", &c), "invalid_json");
CHECK_STR(messages_parse("{\"type\":\"command\",\"id\":1,\"target\":\"fan1\",\"speed_percent\":7.5}", &c), "out_of_range");
CHECK_STR(messages_parse("{\"type\":\"command\",\"id\":1,\"target\":\"fan1\",\"speed_percent\":99999999999}", &c), "out_of_range");

/* lines: 300 characters ending in a valid stop command, then a newline, then a good line */
CHECK(result == LINE_TOO_LONG);          /* its tail was not taken as a command */
CHECK(next_result == LINE_READY);

/* writing */
messages_ack(b, sizeof b, true, 55, NULL);  CHECK_STR(b, "{\"type\":\"ack\",\"id\":55,\"status\":\"accepted\"}");
messages_ack(b, sizeof b, true, 55, "low_water_level");
CHECK_STR(b, "{\"type\":\"ack\",\"id\":55,\"status\":\"rejected\",\"reason\":\"low_water_level\"}");
CHECK(sent("{\"type\":\"sensor\",\"name\":\"air_temperature\",\"value\":24.7,\"unit\":\"C\",\"status\":\"ok\"}"));
/* air_c = -0.5 */ CHECK(sent_contains("\"value\":-0.5"));
/* air_age_ms = 10020 */ CHECK(sent("{\"type\":\"sensor\",\"name\":\"air_temperature\",\"status\":\"failed\"}"));
CHECK(sent("{\"type\":\"sensor\",\"name\":\"soil_moisture/zone1\",\"value\":48.0,\"unit\":\"%\",\"raw\":38000,\"status\":\"ok\"}"));
CHECK(sent("{\"type\":\"sensor\",\"name\":\"water_level\",\"status\":\"low\"}"));
CHECK(sent("{\"type\":\"actuator\",\"name\":\"led1\",\"brightness_percent\":60,\"status\":\"ok\"}"));
CHECK(sent("{\"type\":\"faults\",\"active\":[\"low_water_level\",\"comm_timeout\"]}"));
CHECK(sent("{\"type\":\"status\",\"state\":\"AUTO_CONTROL\",\"mode\":\"auto\"}"));
/* nothing changed: 0 lines. Fan 40.1 to 40.3 %: 0 lines. all = true: 21 lines (4 actuators, faults, status, 15 settings) */
```

- [ ] **Step 2: Run the Mac tests.** Expected: build fails, `messages.h` not found.
- [ ] **Step 3: Write `json.h` and `messages.c`.** `json_string` and the number functions return the first matching key at the top level. Write decimals with integer arithmetic to one place, because the small C library on the STM32 does not print `%f`.
- [ ] **Step 4: Run the Mac tests.** Expected: pass.
- [ ] **Step 5: Commit** `add JSON line messages`.

### Task 8: Serial, storage and watchdog drivers

**Files:**
- Create: `Drivers/serial.{h,c}`, `Drivers/storage.{h,c}`, `Drivers/watchdog.{h,c}`, `firmware/tests/test_storage.c`, `firmware/lessons/12_link_storage_watchdog/main.c`, `docs/study/05-link-storage-watchdog.md`
- Modify: `firmware/platform/linker/stm32h743zi_flash.ld` (FLASH length 2048K to 1920K), `firmware/lessons/CMakeLists.txt`, `firmware/tests/CMakeLists.txt`

**Interfaces:**
- Produces:

```c
void serial_init(void);                      /* USART2 at 115200, or USART3 when LINK_ON_USB is 1 */
bool serial_read(char *ch);
bool serial_write_line(const char *line);    /* adds the newline; false if the whole line does not fit */

typedef enum { STORAGE_OK, STORAGE_EMPTY, STORAGE_BAD } storage_result_t;
storage_result_t storage_load(void *data, size_t size);
bool storage_save(const void *data, size_t size);          /* call storage_load once first; up to 2.2 s when the sector is full; link task only */
bool storage_backup_load(void *data, size_t size);         /* false after a power cut; at most STORAGE_MAX_SIZE (116) bytes */
void storage_backup_save(const void *data, size_t size);
static inline uint32_t storage_checksum(const void *data, size_t size);   /* CRC-32 */

void watchdog_start(void);                   /* 2 s; pauses while a debugger holds the CPU */
void watchdog_feed(void);
bool watchdog_unexpected_reset(bool backup_ok);   /* watchdog or supply dip; reads the flags once, then clears them */
```

- [ ] **Step 1: Write `test_storage.c`:** `CHECK(storage_checksum("123456789", 9) == 0xCBF43926u);` and that changing one byte changes the result.
- [ ] **Step 2: Run the Mac tests.** Expected: build fails, `storage.h` not found.
- [ ] **Step 3: Write `serial.c`:** receive and transmit interrupts with ring buffers of 512 and 4096 bytes, interrupt priority 6. After a lost or damaged character, a newline is stored in place of the next one.
- [ ] **Step 4: Write `storage.c`.**
  - Settings records from `0x081E0000` (bank 2, sector 7): 1024 slots of 128 bytes, each with magic, size, checksum and data. A save uses the next free slot; the sector is erased only when all are used. The newest good slot counts. No used slot means `STORAGE_EMPTY`.
  - A power cut during a write can leave a flash word that causes a bus fault when read. Read the record with `FAULTMASK` set and `SCB_CCR_BFHFNMIGN` on, then return `STORAGE_BAD` if the double-error flag for bank 2 is set.
  - Backup data goes in `RTC->BKP0R` onwards, with a magic word and checksum.
- [ ] **Step 5: Write `watchdog.c`:** IWDG1, prescaler 16, reload 3999. Unexpected means the watchdog flag, the brown-out flag without the power-on flag, or a power-on with good backup registers (a short supply dip), in `RCC->RSR`.
- [ ] **Step 6: Run the Mac tests and build the STM32 project.** Expected: tests pass and FLASH size shows 1920 KB.
- [ ] **Step 7: Write `lesson_12_link_storage_watchdog`:** at start print the reset cause, stored counter and backup counter. Keys: `s` saves the counter, `r` saves it 1000 times, `h` hangs, `l` sends a line on USART2 and prints what comes back.
- [ ] **Step 8: Write the study page and commit** `add serial, storage and watchdog drivers`.
- [ ] **Step 9 (owner):** `s` then a power cycle keeps the counter. `h` restarts within about 2 s and reports an unexpected reset. With PD5 wired to PD6, `l` prints the same line. The backup counter survives reset but not unplugging. Cut the power about ten times while `r` is running: it always starts again with one of the last two numbers, unless the cut hit the erase. `h` twice, then the reset button: unexpected, unexpected, normal.

### Task 9: Full STM32 program

**Files:**
- Rewrite: `firmware/stm32h7_main_controller/Core/main.c`, `CMakeLists.txt`, `README.md`
- Delete: the old `App/greenhouse_controller.*`, `safety_manager.*`, `watering_manager.*`, `lighting_manager.*`, `cooling_manager.*`, `Services/`, `Drivers/README.md`
- Create: `docs/study/06-main-program.md`

**Interfaces:**
- Consumes: every driver and `App/` function above
- Produces: target `greenhouse_main_controller`, and CMake option `LINK_ON_USB` (default OFF). `PUMP_CURRENT_FITTED` is set in `board_pins.h` only

- [ ] **Step 1: Write `main.c`.**
  - Start-up: outputs off first, then clock, reset cause, settings, backup, `control_init`, tasks, watchdog. Debug log prints the result, and `pump current check: off` when it is not fitted.
  - `control` task, priority 3, 20 ms: drain the command queue into `control_command` and push each answer to the answers queue; read the switch, pump current and, once per second, soil; step; save the backup; set outputs; put the report into a queue with one place (`xQueueOverwrite`); feed the watchdog if both other tasks reported in within 5 s.
  - `sensors` task, priority 2, 1 s: SHT41 and VEML7700, and the age of the last good reading.
  - `link` task, priority 2, 20 ms: read characters, parse, queue commands; send acks, changes, sensors every 5 s and heartbeat every 2 s; save settings when they differ from the stored copy and have not changed for 3 s. If the command queue is full, answer `controller_busy`.
  - The stack overflow, malloc, assert and hard fault handlers call `outputs_all_off()` and wait for the watchdog.
- [ ] **Step 2: Build with defaults, then with `-DLINK_ON_USB=ON` and `PUMP_CURRENT_FITTED 1`** in a second build folder. Expected: both build without warnings, and all lessons still build.
- [ ] **Step 3: Run the Mac tests.** Expected: all pass.
- [ ] **Step 4: Check that `App/` is hardware-free.** Run `grep -rnE '#include.*(stm32|FreeRTOS|task\.h|board_)' firmware/stm32h7_main_controller/App`. Expected: no output.
- [ ] **Step 5: Write the study page**, following "pump on for 5 s" from serial character to pin, and commit `add full STM32 program`.
- [ ] **Step 6 (owner), with the `LINK_ON_USB` build:** type a mode, pump and fan command in `tio` and see the acks. An open float switch rejects the pump. Press reset during a pump run: the pump stops. `stop`, then reset: still `SAFE_SHUTDOWN`.

---

# Part B: ESP32

### Task 10: Bridge logic

**Files:**
- Create: `firmware/esp32_ethernet_comm_board/main/bridge.h`, `main/bridge.c`, `firmware/tests/test_bridge.c`
- Modify: `firmware/tests/CMakeLists.txt`

**Interfaces:**
- Consumes: `json.h`
- Produces:

```c
typedef struct { char topic[64]; bool retain; } route_t;
bool bridge_route(const char *line, route_t *r);              /* line from the STM32; false = ignore it */
bool bridge_command(const char *topic, const char *payload, size_t len, char *line, size_t size);  /* false = invalid */
void bridge_reject(const char *payload, size_t len, const char *reason, char *line, size_t size);  /* an ack with the id if readable */
void bridge_network(char *line, size_t size, bool mqtt, int32_t local_s);
```

- [ ] **Step 1: Write `test_bridge.c`**

```c
/* routes: one check per row of the spec's table */
CHECK(bridge_route(SENSOR_AIR_TEMP, &r)); CHECK_STR(r.topic, "greenhouse/sensors/air_temperature"); CHECK(!r.retain);
CHECK(bridge_route(FAULTS, &r)); CHECK_STR(r.topic, "greenhouse/system/faults"); CHECK(r.retain);
CHECK(bridge_route(ACK, &r)); CHECK_STR(r.topic, "greenhouse/acks"); CHECK(!r.retain);
CHECK(!bridge_route("{\"type\":\"other\"}", &r)); CHECK(!bridge_route("boot text", &r));
CHECK(!bridge_route("{\"type\":\"sensor\",\"name\":\"a/#\"}", &r));      /* only a-z, 0-9, _ and / */

/* commands */
CHECK(command("greenhouse/commands/pump1/set", "{\"id\":55,\"state\":\"on\",\"duration_s\":10}"));
CHECK_STR(line, "{\"type\":\"command\",\"target\":\"pump1\",\"id\":55,\"state\":\"on\",\"duration_s\":10}");
CHECK(command("greenhouse/commands/pump1/set", "{\"target\":\"system\",\"type\":\"network\",\"id\":1}"));
CHECK(first_value(line, "target", "pump1") && first_value(line, "type", "command"));   /* the topic wins */
CHECK(command("greenhouse/commands/fan1/set", "{\n  \"id\": 2,\n  \"speed_percent\": 70\n}")); CHECK(!strchr(line, '\n'));
CHECK(!command("greenhouse/commands/pump1/set", "{}")); CHECK(!command("greenhouse/commands/pump1/set", "on"));
/* a payload that makes the line longer than 256 characters */ CHECK(!result);
bridge_reject("{\"id\":9}", 8, "controller_offline", b, sizeof b);
CHECK_STR(b, "{\"type\":\"ack\",\"id\":9,\"status\":\"rejected\",\"reason\":\"controller_offline\"}");
/* bridge_network output is accepted by messages_parse, with and without a known time */
```

- [ ] **Step 2: Run the Mac tests.** Expected: build fails, `bridge.h` not found.
- [ ] **Step 3: Write `bridge.c`:** a six-row table of `type`, topic prefix and retain, plus the fixed topics. Build a command by placing `"type"` and `"target"` first inside the payload object.
- [ ] **Step 4: Run the Mac tests.** Expected: pass.
- [ ] **Step 5: Commit** `add ESP32 bridge logic`.

### Task 11: ESP32 program

**Files:**
- Create in `firmware/esp32_ethernet_comm_board/`: `CMakeLists.txt`, `sdkconfig.defaults`, `README.md`, `main/CMakeLists.txt`, `main/idf_component.yml`, `main/Kconfig.projbuild`, `main/main.c`, `main/network.{h,c}`, `main/mqtt.{h,c}`, `main/link.{h,c}`
- Create: `docs/study/07-esp32-network.md`
- Modify: `.gitignore` (add `firmware/esp32_ethernet_comm_board/build/`, `managed_components/`, `sdkconfig`)

**Interfaces:**
- Consumes: `bridge.h`
- Produces:

```c
void    network_start(void);  int32_t network_local_s(void);  /* -1 until the clock is set */
typedef void (*mqtt_command_cb)(const char *topic, const char *payload, size_t len);
void    mqtt_start(mqtt_command_cb on_command);  bool mqtt_up(void);  void mqtt_publish(const char *line, const route_t *r);
void    link_start(void);  const char *link_read_line(void);  void link_write_line(const char *line);  /* NULL = no line within 20 ms */
```

- [ ] **Step 1: Install ESP-IDF 6.1.1** in `~/esp/esp-idf`, outside the repository, for the `esp32` target only.
- [ ] **Step 2: Write `network.c`.** LAN87xx driver, address 0, MDC 23, MDIO 18, power pin GPIO 5, 50 MHz clock output on GPIO 17, DHCP, reconnect by the driver. Time from `pool.ntp.org`, with the time zone from the configuration menu (default `CET-1CEST,M3.5.0,M10.5.0/3`).
- [ ] **Step 3: Write `mqtt.c`.** Clean session, automatic reconnect, subscribe to `greenhouse/commands/+/set` with QoS 1. The last will on `greenhouse/system/network` is `{"type":"network","status":"offline"}`, retained; on connection publish `"status":"online"`. Publish only while connected, everything with QoS 0 (the spec says why). Keepalive 15 s. Ignore messages that arrive in several parts and commands the broker stored (retained).
- [ ] **Step 4: Write `link.c` and `main.c`.** UART2 at 115200 on GPIO 32 (TX) and 16 (RX). Main loop: route each STM32 line to MQTT, send the network message every 5 s and on change. If no STM32 line arrived for 10 s, publish `"controller":"offline"` in the network topic and reject commands with `controller_offline`. The LED on GPIO 33 is on when MQTT is connected. A watchdog restarts the ESP32 if the main loop stops for 30 s.
- [ ] **Step 5: Build.** Run `idf.py set-target esp32 && idf.py build`. Expected: `Project build complete`, no warnings from our files.
- [ ] **Step 6: Write the study page and README** (settings menu, flashing, wiring table) and commit `add ESP32 network program`.
- [ ] **Step 7 (owner, when the board arrives):** check the pins against its schematic first. Then Ethernet alone: the log shows an IP address, and unplugging and replugging the cable recovers. Then wire the STM32: TX to PD6, RX to PD5, GND to GND.

---

# Part C: Broker, dashboard and finish

### Task 12: Broker, dashboard and simulator

**Files:**
- Create in `software/`: `docker-compose.yml`, `setup.sh`, `README.md`, `mosquitto/{mosquitto.conf,start.sh}`, `node_red/{Dockerfile,settings.js,flows.json,flows_cred.json}`, `simulator/{Dockerfile,run.sh,greenhouse_sim.c}`
- Create: `docs/study/08-dashboard.md`
- Modify: `.gitignore` (add `software/.env`)

**Interfaces:**
- Consumes: the topics and messages of Tasks 7 and 10
- Produces: `greenhouse_sim`, the real control rules with a simple imitation greenhouse. It reads `<topic> <payload>` lines and writes `<topic><tab><0 or 1 for retain><tab><payload>` lines. `run.sh` connects it to the broker, so the dashboard can be used before the hardware exists.

- [ ] **Step 1: Write the broker setup.** `setup.sh` writes random passwords for the users `esp32` and `nodered` and for the dashboard into `.env`, and never overwrites an existing file. `start.sh` turns them into the broker's password file when it starts. Anonymous access is off.
- [ ] **Step 2: Write the Node-RED image and `settings.js`.** The editor (`adminAuth`) and the dashboard (`httpNodeAuth`) need a password. The dashboard only accepts a websocket connection with a one-time token, and the page that hands it out is behind the password.
- [ ] **Step 3: Start it and check access.** Run `./setup.sh && docker compose up -d --build`. Expected: subscribing without a password is refused, `curl -s -o /dev/null -w '%{http_code}' localhost:1880/dashboard` prints `401`, and with the login `200` or a redirect.
- [ ] **Step 4: Write the simulator.** Expected with the simulator running: `mosquitto_sub -t 'greenhouse/#' -v` shows sensors every 5 s, and a mode command is acknowledged.
- [ ] **Step 5: Write `flows.json`** to match the spec's sketch.
  - Ids start at the current Unix time and go up by one. "no reply, it may still run" appears 3 s after a command without an ack.
  - The settings form sends only changed values. For a linked pair (`soil_dry`/`soil_wet`, `fan_on_temp`/`fan_full_temp`, `pulse_s`/`pump_daily_s`), the upper value goes first when it rises, otherwise the lower one.
  - Rejections are shown with their reason. Charts keep 24 hours. No flow contains an automation rule.
- [ ] **Step 6: Check with the simulator.** Raise dry to 60 and wet to 80 in one save: both accepted. Lower them back: both accepted. Stop the simulator: a command shows "no reply". Press STOP: the state is `SAFE_SHUTDOWN`. Take a screenshot for the owner.
- [ ] **Step 7: Write the study page and README and commit** `add broker, dashboard and simulator`.

### Task 13: Documents and whole-system check

**Files:**
- Create: `docs/study/README.md` (reading order), `docs/study/09-custom-pcb.md`, `docs/system_checklist.md`
- Modify: `README.md`, `docs/requirements.md`, `docs/system_architecture.md`, `docs/initial_bom.md`, `firmware/README.md`

- [ ] **Step 1: Update the existing documents** to match what was built: file layout, topics, state names, 2-wire fan, and the Phase 2 Ethernet ticks. Add the float switch, soil pull-down resistor and ESP32-GATEWAY to the BOM.
- [ ] **Step 2: Write `09-custom-pcb.md`:** what stays the same and what to change (clock source, supply setting, debug connection, `board_pins.h`, Ethernet pins in `network.c`).
- [ ] **Step 3: Write `system_checklist.md`** with an expected result for each spec item: network loss, pulled sensor, open float switch, stopped task, reset during watering, restart at night, repeated command, plus outputs off while the STM32 is held in reset.
- [ ] **Step 4: Run all Mac tests and both firmware builds from clean folders.** Expected: all pass, no warnings.
- [ ] **Step 5: Commit** `update documentation to match the software`.
- [ ] **Step 6 (owner):** complete the checklist on the finished hardware, with the pump in a bucket first.

## Not in this plan

Modbus over RS485 (spec build step 9) gets its own short plan once a sensor is chosen, because its registers decide what the code reads.
