# Broker, dashboard and simulator

Three programs that run in Docker on your computer. The greenhouse does not need them: the STM32 works on its own.

| Folder | Content |
|---|---|
| `mosquitto/` | The MQTT broker. It passes messages between the ESP32 and the dashboard |
| `node_red/` | The dashboard. `flows.json` holds the flows, `settings.js` the login |
| `simulator/` | A greenhouse without hardware. It runs the STM32's real rules |

![The dashboard, with the simulator running](../docs/images/dashboard.png)

## Start

You need [Docker Desktop](https://www.docker.com/products/docker-desktop/).

```bash
git submodule update --init --recursive     # once, in the project folder: fetches the JSON parser
cd software
./setup.sh                                  # once: creates the passwords in .env
docker compose up -d --build                # starts the broker and the dashboard
```

Open <http://localhost:1880/dashboard>. The user is `greenhouse`, and `DASHBOARD_PASSWORD` is in the file `.env`. An empty field means that nothing has arrived yet.

`docker compose down` stops both. Otherwise they start again together with Docker.

## After STOP

*STOP* switches everything off until you press *Clear faults*. Then automatic mode starts again, and the pump may run at once. If you do not want that, choose *Idle* or change the settings first.

## Try it without hardware

```bash
docker compose run --rm --build simulator   # stop it with Ctrl+C
```

The simulator takes the place of the STM32 and the ESP32. Stop it before you connect the real ESP32, because both would answer the same commands. If you restart the broker, restart the simulator too. Unlike the STM32, it does not send its states again.

## Connect the ESP32

In [its menu](../firmware/esp32_ethernet_comm_board/README.md), enter:

- **MQTT broker:** `mqtt://` and this computer's address. `ipconfig getifaddr en0` prints it for the first network connection of a Mac. Tell your router to always give the computer the same address.
- **MQTT password:** `MQTT_ESP32_PASSWORD` from `.env`

The broker only runs while the computer is awake.

## Change the dashboard

Open <http://localhost:1880>, change a flow and press *Deploy*. Node-RED saves it in `node_red/flows.json`, so git shows the change.

Do not type passwords into the editor, because `flows_cred.json` is not encrypted. It contains only the name of the variable from `.env`.

## Who can connect

- The dashboard and the editor only answer on this computer. To use a phone as well, change `127.0.0.1:1880:1880` to `1880:1880` in `docker-compose.yml`.
- The broker answers in the whole home network, because the ESP32 needs it.
- Everything needs a password, but nothing is encrypted. That is fine at home. Do not open these ports to the internet.

To change the passwords, delete `.env`, run `./setup.sh` and `docker compose up -d`, and enter the new password in the ESP32's menu.
