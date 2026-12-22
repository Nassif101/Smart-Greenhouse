# Decisions made while building

The [design](specs/2026-12-22-greenhouse-software-design.md) left some questions open, and sometimes the plan turned out wrong. These are the decisions, in the order in which the parts were built: what, why, and what it costs if the decision is wrong.

## Analog inputs

- analog_pump_amps() returns 99 A, not 0, when the ADC fails — a 0 would silently disable the overcurrent rule — cost if wrong: pump stops with pump_overcurrent although the ADC is the culprit.
- Unplugged soil sensor needs an external 100k pull-down, as in the spec; the pin's internal pull is not used in analog mode.

## I²C sensors

- hAL_InitTick is not overridden — only HAL_Init and HAL's clock setup call it, and we use neither — cost if wrong: calling HAL_Init later would let HAL reprogram SysTick under FreeRTOS.
- Nine clock pulses free the bus at start and after three failures — a reset during a read can leave a sensor holding SDA low until power is removed, and the plan's re-init alone cannot fix that — cost if wrong: 18 ms at start.
- The light sensor's settings are read back before each reading and rewritten if lost — a replugged VEML7700 starts switched off and would report 0 lux as good, driving the lights to 100 % — cost if wrong: one extra 2-byte read per second.
- veml7700_lux applies Vishay's correction formula (application note 84323), although the plan said no correction — without it 100 klux shows as 22 klux, so a light_target above 22000 could never be reached and the lights would stay at 100 % — plan text updated — cost if wrong: four multiplications per second. Not capped: a fully saturated sensor (raw 65535) would show 2.1e8 lux, harmless to the lighting rule.
- The VEML7700 settings are sent with one Master_Transmit instead of Mem_Write — same bytes on the wire; Renode reads HAL's two-part write as two messages — cost if wrong: none known.

## Settings

- raw_wet below 6000 counts as not calibrated — saving only the dry value would otherwise be trusted and could start the pump during calibration — cost if wrong: none, a real sensor never reads below 6000.

## Watering, lighting and cooling

- A soak without earlier pulses (after a manual run or a restart) leads to a new pulse only below soil_dry — otherwise a manual run at 50 % would trigger automatic watering up to soil_wet — cost if wrong: a watering run interrupted by a reset does not continue until the soil is dry again.
- If watering is not allowed when a soak ends, the run is forgotten instead of judged — the reading may be from a failed sensor or a day old — cost if wrong: watering_ineffective is found later.
- Humidity runs the fan at the higher of 40 % and fan_min — a fan that needs 60 % would stand still at 40 % — cost if wrong: slightly more fan.
- pump_daily_s must be more than 3 x pulse_s — otherwise the third pulse uses up the day, the run is forgotten and watering_ineffective is never found — spec table updated — cost if wrong: very small daily limits are refused.
- fan_min lowest value is 20, not 0 — at 0 the fan counts as stopped between 25 and 26 C and gets a full-power second every few seconds — spec table updated — cost if wrong: a fan that can turn below 20 % cannot be set that low; check on the bench.

## Control logic

- State INIT lasts until the first control step, and SAFE_SHUTDOWN is shown even before it — a stopped system must never look like it is starting — cost if wrong: none.
- State is FAULT only for faults that block an output: the pump faults, watering_ineffective, soil_sensor_failed, high_temperature — an uncalibrated soil sensor therefore shows FAULT until calibration.
- The 24-hour pump window runs all the time from start-up, not from the first run — simplest — cost if wrong: up to twice pump_daily_s around the moment it renews.
- The reset window is fixed, 10 min from the first unexpected reset — three resets across the border of two windows are caught one reset later — cost if wrong: one extra restart.
- Every pump stop starts a full soak and the 30 s rest, also after an automatic pulse — cost if wrong: a manual run right after an automatic pulse waits up to 30 s.
- A light command above 0 is rejected with high_temperature during heat; a fan command is accepted and used afterwards.
- Accepting any setting clears settings_invalid, and the settings are then saved even if they equal the stored ones.
- Window for three unexpected resets is 30 min, not 10 — with a 600 s soak a pump that pulls the supply down resets every 10 min and was never caught, which is the case the spec wants caught — spec and plan updated — cost if wrong: three power dips in half an hour also stop everything until clear_faults.
- Retained messages are also sent again after a comm_timeout — lines are lost while the cable between the boards is out.

## Messages

- The soil message keeps "raw" when the sensor counts as failed — an uncalibrated sensor always fails, and the dashboard needs the raw value to calibrate it — spec updated.
- json_parse checks more than jsmn does (one value per key, nothing after the object) — jsmn 1.1.0 accepts {"a" "b"} and two objects in a row.
- Failed sensors are taken from the fault bits, so the 10 s limit exists only once, in control.h.
- A wrong word (state, mode, action) or a number of the wrong kind is out_of_range; an unknown type is unknown_target — the spec's list has no better reason.
- '\r' ends a line like '\n' — Enter in tio sends only '\r' — cost if wrong: none, empty lines are ignored.

## Link, storage and watchdog

- Each save goes to the next free 128-byte slot instead of erasing the sector every time — the plan's way leaves up to 2 s per save in which a power cut loses all settings, and blocks the link task — cost if wrong: about 15 more lines; an erase still happens once per 1024 saves.
- A power-on with good backup registers counts as an unexpected reset — brown-out reset is off as delivered (RM0433 6.5.2), so a short supply dip looks like a power-on (RM0433 table 56) — cost if wrong: unplugging and replugging within a moment shows unexpected_reset.
- Lesson 12 has no key "x" (write a wrong checksum) — a damaged slot is now skipped, and storage_save cannot write one; checked in the emulator by damaging flash directly.
- The loss window during the erase stays — a second sector and a sequence number would remove it, about 10 more lines, for one second per 1024 setting changes — cost if wrong: defaults return and the soil sensor needs calibrating again.

## Main program

- Report and readings travel in one-place queues (xQueueOverwrite / xQueuePeek) instead of a copy under a mutex — one mechanism for everything, nothing shared, no lock to forget — cost if wrong: about 200 bytes of RAM.
- The backup is saved after every step and before the outputs change, not once per second — the registers do not wear out — cost if wrong: a few microseconds per step.
- configASSERT calls vApplicationAssertHook, so a failed FreeRTOS check also switches the outputs off at once (before, the pump ran on until the watchdog, seen in the emulator) — changes platform/freertos for the lessons too, same behaviour there — cost if wrong: none seen.
- Settings that cannot be saved are only reported on the USB console and not tried again until the next change — each try uses up to 3 slots — cost if wrong: after a flash failure, the old settings return after a restart without a warning on the dashboard.
- A changed setting is saved after 3 s without another change — one save for a group, few erases — cost if wrong: a power cut within 3 s loses a change that was already acknowledged.

## ESP32 network program

- Everything is published with QoS 0 instead of QoS 1 for retained messages and acks (changes the spec's table and route_t) — espressif/mqtt 1.2.0 keeps unconfirmed QoS 1 messages up to 30 s and repeats them about 1 s after a new connection (mqtt_client.c, "TRANSMITTED" and message_retransmit_timeout), so after the STM32's fresh full report; an old "pump on" could stay on the dashboard — cost if wrong: a message lost inside a live TCP connection would not be repeated, which TCP already prevents. Read in the source, not reproduced.
- link_read_line returns a pointer or NULL instead of filling a buffer; same content, one copy less.
- The main loop has a watchdog (30 s, restart) — an ESP32 that hangs would otherwise need someone to pull its plug — cost if wrong: a restart of the ESP32, the STM32 does not notice more than a missing network for some seconds.
- keepalive 15 s instead of the default 120 s, so that the dashboard shows "offline" after about 20 s, not 3 minutes.

## Broker, dashboard and simulator

- No cookie login. Node-RED's httpNodeAuth covers the dashboard, and dashboard 1.41.0 only accepts a websocket with a one-time token that it hands out behind that password (tested: pages 401, connection without or with a used token refused) — cost if wrong: somebody on this computer could open the dashboard without the password.
- .env is the only file with secrets. mosquitto/start.sh makes the broker's password file at every start, and flows_cred.json only holds ${MQTT_NODERED_PASSWORD}. No .env.example, setup.sh shows the content — cost: a password typed into the editor would be stored readable (README says so).
- The simulator is software/simulator/ in its own container instead of firmware/tests/sim.c and sim.sh, because the broker's command line tools are not on the Mac. It uses the ESP32's bridge.c too.
- Port 1880 only on this computer (127.0.0.1), 1883 in the home network. README says how to open 1880 for a phone — cost: one edit for the phone.
- The broker stores nothing on disk, because the STM32 sends every state again after a connection — cost: after restarting the broker while the ESP32 is off, a freshly started dashboard is empty.
- Hand controls are switched off outside manual mode; "Last commands" shows the last 20 answers, because one save can bring several.
- Time zone: setup.sh reads the POSIX form from /etc/localtime for the simulator. The ESP32's time zone is set in its own menu.

## Documents

- README Phase 2 "Ethernet works" ticks removed — the owner said the board is not bought yet, and no code was in the repository — cost if wrong: the owner ticks them again.
- README shortened (1244 to 945 lines); the full topic and payload list is only in the README, system_architecture.md links to it — two copies had drifted apart — cost if wrong: one more click.
- The custom PCB page says "supply setting: nothing to change" although the plan lists it as a change — the H743 has only the LDO (AN4938 Rev 7, 2.1.5 and 2.2) — cost if wrong: none seen.
- Custom PCB without a battery on VBAT — with one, every power cut would count as unexpected_reset (reset_unexpected in watchdog.h) — cost if wrong: none, the RTC is not used.
- Start-up lists in the linker file are now READONLY — removes 15 linker warnings that existed before this branch; all 30 programs byte-for-byte unchanged — cost if wrong: needs a linker from 2022 or newer.

## After the final review

- After STOP the mode is still AUTO, not IDLE — the design says so, and a restart also begins in AUTO — cost if wrong: who presses only "Clear faults" gets automatic watering again at once.

## Known and left as it is

- There is no automatic test for how `storage.c` chooses a slot in flash. It was checked in the emulator and with simulated power cuts.
- After a damaged slot was read, `SCB->CFSR` may still show old bus fault bits in a debugger.
