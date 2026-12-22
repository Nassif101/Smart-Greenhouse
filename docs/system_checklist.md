# System checklist

Tests for the finished greenhouse. Each one breaks something on purpose and says what must happen.

## Before you start

- [ ] [Lessons 09 to 12](../firmware/README.md#lessons-roadmap) work on the board, one driver at a time.
- [ ] The pump and the end of its hose are in the same bucket of water, not in the greenhouse.
- [ ] The mains supply is out of reach of the water.
- [ ] The dashboard is open, and the USB console too: `tio -b 115200 /dev/cu.usbmodem*`.
- [ ] The soil sensor is calibrated: "Raw value in dry soil" and "Raw value in wet soil" are set on the dashboard. It stands in wet soil until section 7. In dry soil, the pump would start by itself during other tests.
- [ ] No debugger is connected. It stops the watchdog, and at a breakpoint the pump keeps running.

Undo each test before the next one, and wait until no fault is left. Some need *Clear faults*.

## 1. Outputs stay off without a program

Do this first, with the pump unplugged.

| Do | Expect |
|---|---|
| Measure each driver input while you hold the reset button for 5 s | The level for "off", all the time |
| Flash the program with the 12 V supply on | Lights and fan stay off until the program runs |
| Press reset, watch the console | `last reset: normal`, and "pump current check" matches your hardware. After lesson 12, the settings are `damaged` (`settings_invalid`) until you change one |
| Wait 10 s | Dashboard: Controller `online`, State `AUTO_CONTROL` |

## 2. Manual control

| Do | Expect |
|---|---|
| Mode *Manual*, run the pump for 5 s | `accepted`, the pump runs for 5 s |
| Run it again at once | `pump_busy`, until 30 s after the last run |
| Lower the fan slowly from 40 % to 20 % | Find the lowest speed at which it still turns. Set "Slowest fan speed" a little higher |
| Leave it in manual for 60 minutes | It returns to `AUTO_CONTROL` |

## 3. Broken sensors

| Mode | Do | Expect |
|---|---|---|
| Manual | Open the float switch while the pump runs | Pump off after 2 s, `low_water_level`. Gone 10 s after you close it |
| Manual | Unplug one wire of the float switch while the pump runs | The same |
| Any | Unplug **only the ground wire** of the soil sensor | `soil_sensor_failed`. If not, write down the raw value: it must leave the range 6000 to 61500 |
| Any | Unplug the whole soil sensor | The same |
| Any | Unplug the SHT41 | After about 10 s `air_sensor_failed`, fan at 50 % or more. Gone a few seconds after you plug it in |
| Auto | Unplug the VEML7700 during light hours | After about 10 s `light_sensor_failed`. The lights move by 1 % per second to "LEDs without light sensor" |
| Any | **Take the bucket away first.** Then warm the SHT41 to 40 °C with a hair dryer | `high_temperature`, lights off, fan at 100 %. Ends below 37 °C |
| Manual | If a pump current sensor is fitted: unplug its signal wire, then run the pump | Within 1 s `pump_overcurrent`, pump off. Stays until *Clear faults* |

## 4. Lost connections

Do these during light hours. Lights and fan must not react to any of them.

| Do | Expect |
|---|---|
| Unplug the network cable for a minute | Controller `ESP32 offline` within 25 s. A command gets `no reply`. After plugging in, `online` within half a minute |
| Start the ESP32 without the cable, plug it in a minute later | The same: `online` within half a minute |
| Restart the router | The ESP32 comes back by itself |
| `docker compose stop mosquitto` in `software/`, later `start` | `no broker`, and the ESP32's LED goes off. Both recover by themselves |
| Unplug the wire from the ESP32's pin 13 to PD6 | After 10 s `comm_timeout` |
| Unplug the wire from PD5 to the ESP32's pin 11 | After 10 s `STM32 offline`. A command gets `controller_offline` |

## 5. Restarts

| Do | Expect |
|---|---|
| Press *STOP*, then the reset button | Everything off, `SAFE_SHUTDOWN`, also after the reset. *Clear faults* returns to `AUTO_CONTROL` |
| Press *STOP*, choose *Idle*, then *Clear faults* | `IDLE`, everything stays off |
| Press reset while the pump runs | The pump stops at once and stays off. In manual mode, a new run gets `pump_busy` for 30 s |
| Restart at night: choose light hours that exclude the present, wait 5 s, press reset | The lights stay off |
| The same, with the ESP32 unplugged | The lights stay off for 30 s, then slowly come on, because the STM32 does not know the time. They go off when the ESP32 is back |
| Cut the whole supply for a minute, USB too | `AUTO_CONTROL`, settings unchanged, no `unexpected_reset` |
| Stop a task, see below | A restart about every 7 s, `unexpected_reset`. `SAFE_SHUTDOWN` from the third restart on |

To stop a task, unplug the pump and add one line to `sensors_task` in `Core/main.c`, after `sensors_alive = xTaskGetTickCount();`:

```c
vTaskSuspend(NULL);
```

Remove it afterwards, flash again and press *Clear faults*.

## 6. A repeated command

MQTT may deliver a message twice. Choose *Manual*, then send the same command twice from the folder `software/`:

```bash
. ./.env
id=$(date +%s)
pump() { docker compose exec -T mosquitto mosquitto_pub -u nodered -P "$MQTT_NODERED_PASSWORD" \
    -t greenhouse/commands/pump1/set -m "{\"id\":$id,\"state\":\"on\",\"duration_s\":3}"; }
pump; sleep 40; pump
```

The pump must run once, not twice. The pause is there because the pump would refuse a second run within 30 s anyway.

## 7. Watering limits

The hose stays in the bucket.

1. Put the soil sensor in dry soil, and set "Pause between pulses" to 60 s.
2. Run the pump once by hand. A pause that has already begun keeps its old length, up to 10 minutes. This run starts a new one.
3. Choose *Auto* and wait 5 minutes. Expect three pulses, one per minute, and then `watering_ineffective`, because the soil stays dry.
4. Set "Most pump time per day" to 7 s. If the pump has run for less than that today, run it by hand. Expect `pump_daily_limit` and no more pumping.
5. Restore both settings and press *Clear faults*.

## 8. Before it runs alone

- [ ] Measure how much water the pump moves per second. Choose the pulse time and the daily limit so that even the full daily limit does no harm.
- [ ] Put the hose in the soil and watch the first complete watering.
- [ ] Check after one day: lights on and off at the right hour, no faults, soil moisture between your two limits.
