# 8. Broker, dashboard and simulator

Code: [docker-compose.yml](../../software/docker-compose.yml), [flows.json](../../software/node_red/flows.json), [greenhouse_sim.c](../../software/simulator/greenhouse_sim.c). How to start it: [README](../../software/README.md).

Read the flows in Node-RED's editor, not in the file. There are three: *Show*, *Commands* and *Settings*.

## What it does

The dashboard shows what the STM32 reports, and sends commands. It decides nothing. If you close it, the greenhouse carries on.

## The path of a click

1. You move the fan slider to 40. The slider sends a message with the topic `fan1` and the payload `40`.
2. The node *{speed_percent}* turns the payload into `{"speed_percent":40}`.
3. *number and wait* adds a number, the `id`, and publishes to `greenhouse/commands/fan1/set`. It also starts a timer of 3 s.
4. The ESP32 and the STM32 do their part (see [page 7](07-esp32-network.md)). The answer arrives on `greenhouse/acks` with the same `id`.
5. *number and wait* finds the command by its `id`, stops the timer and shows "accepted" or the reason.
6. Separately, the STM32 reports `greenhouse/actuators/fan1`. Only then does "Running now" show 40 %.

## Things to notice

- **Wanted and real are two things.** "accepted" means that the STM32 took the command. "Running now" shows what the output does.
- **"No reply" does not mean "not done".** The command or the answer may be lost, or late. So the text says "it may still run".
- **The order of two settings matters.** The STM32 checks every setting on its own, and dry must stay 5 below wet. To go from 35/55 to 60/80, wet must go first. To go back, dry must go first. The node *only what changed* sorts them.
- **A control goes back if the command fails.** A slider shows your wish at once. After a rejection or "no reply", *what is real* moves it to the value that the STM32 last reported.
- **The controls are off outside manual mode.** That only helps the person who clicks. The STM32 checks every command itself.
- **The simulator uses the real rules.** It compiles the STM32's `App/` files and the ESP32's `bridge.c`. Only the soil, air and light are invented. So you can watch the watering rules before you own a pump.
- **A chart has no gaps.** While a sensor has failed, nothing is drawn, and later a straight line joins the two ends.

## In the documentation

Node-RED: "Creating your first flow", "Writing Functions", "Context". FlowFuse Dashboard: "Getting Started", then "Text", "Slider" and "Form". Docker: "Compose Quickstart". Mosquitto: the manual page `mosquitto.conf`.

## Try it

Restart the simulator. Within two minutes, set "Pause between pulses" to 60 and "Water when the soil is below" to 50. What does the pump do in the next three minutes? Then set "Most pump time per day" to 7 and watch the faults. Why would the pump do nothing if you had waited longer than two minutes? The answer is in `watering_stop` in `watering.c`.
