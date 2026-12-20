# Industrial IoT Acquisition Node
<<<<<<< HEAD
[![CI](https://github.com/RezeGH/industrial-iot-node/actions/workflows/ci.yml/badge.svg)](https://github.com/RezeGH/industrial-iot-node/actions/workflows/ci.yml)
A small-scale industrial instrumentation chain built on an **ESP32-C3**: sensor acquisition, signal conditioning, alarm management and (next step) **Modbus TCP** supervision from a Raspberry Pi.
=======

A small-scale industrial instrumentation chain: an **ESP32-C3** field node (acquisition, signal conditioning, alarm management, **Modbus TCP** server) supervised by a **Raspberry Pi** gateway (Modbus polling, time-series history, Grafana dashboard).

```
 Sensors ──▶ ESP32-C3 node ──Modbus TCP / Wi-Fi──▶ Raspberry Pi gateway
             FreeRTOS, alarms                      collector ──▶ InfluxDB ──▶ Grafana
```
>>>>>>> faf9c59 (v0.2.1: Raspberry Pi supervision gateway, Wi-Fi power save off)
![Grafana supervision dashboard](docs/grafana-dashboard.png)
The design follows practices from industrial control systems: fixed-period acquisition, 4-20 mA loop diagnostics (NAMUR NE43), alarm handling with acknowledgement (ISA-18.2 style), and a task watchdog that resets the node into a safe state if any task hangs.

## Architecture

```
 ┌─────────────┐  raw_sample_t   ┌─────────────┐  process_values_t  ┌─────────────┐
 │ Acquisition │ ──────────────▶ │ Processing  │ ─────────────────▶ │   Alarms    │──▶ lamp, buzzer
 │  (500 ms)   │     queue       │ filter,     │       queue        │ set points, │◀── ack button
 └─────────────┘                 │ scaling,    │                    │ hysteresis, │
   ADC, DHT11                    │ diagnostics │                    │ ISA-18.2    │
                                 └──────┬──────┘                    └──────┬──────┘
                                        ▼                                  ▼
                                 ┌────────────────────────────────────────────┐
                                 │  Process image (mutex-protected snapshot)  │◀── Modbus TCP server (next)
                                 └────────────────────────────────────────────┘
                                        ▲
                                 ┌──────┴──────┐
                                 │   Health    │  heartbeat LED, heap, overruns
                                 └─────────────┘
         All tasks are supervised by the Task Watchdog (5 s, reset on hang)
```

| Task        | Priority | Period / trigger         | Role                                                         |
|-------------|----------|--------------------------|--------------------------------------------------------------|
| acquisition | 6        | 100 ms (`vTaskDelayUntil`) | ADC oversampling + calibration, DHT11 every 2 s            |
| processing  | 5        | on new sample            | moving average, 4-20 mA scaling, NAMUR NE43, stall detection |
| alarm       | 4        | 50 ms                    | thresholds with hysteresis, state machine, acknowledgement   |
| health      | 2        | 500 ms                   | heartbeat LED, resource report every 10 s                    |
| modbus      | 3        | 250 ms                   | Wi-Fi, Modbus TCP server, remote commands                    |

## Process signals

| Signal       | Sensor (kit)                      | Conditioning                                        | Alarm                        |
|--------------|-----------------------------------|-----------------------------------------------------|------------------------------|
| Pressure     | Potentiometer = simulated 4-20 mA transmitter, read across a virtual 100 Ω shunt | 4 mA → 0 bar, 20 mA → 10 bar; outside 3.8-20.5 mA = loop fault | HIGH > 8.0 bar (hyst. 0.5)   |
| Tank level   | Water level sensor (powered only during measurement) | calibrated 0-100 %                     | LOW < 20 % (hyst. 5)         |
| Temperature  | DHT11 (own single-wire driver)    | checksum + plausibility check, fault after 3 consecutive failed reads | HIGH > 30 °C (hyst. 1)       |
| Light        | LDR divider                       | calibrated 0-100 %                                  | –                            |

Alarm lamp: **blinking** = unacknowledged, **steady** = active and acknowledged. Buzzer sounds while an unacknowledged alarm is active. Acknowledge with the on-board **BOOT** button.

## Wiring (ESP32-C3-DevKitM-1, 3.3 V logic)

| Component            | Connection                                                                 |
|----------------------|----------------------------------------------------------------------------|
| Potentiometer (10 kΩ) | 3V3 → 5.1 kΩ → one end; other end → GND; wiper → **GPIO0**, with 100 kΩ from GPIO0 to GND (acts as the loop shunt: a broken wire reads 0 mA) |
| LDR                  | 3V3 → LDR → **GPIO1** → 10 kΩ → GND                                        |
| Water level sensor   | `+` → **GPIO4** (switched power), `-` → GND, `S` → **GPIO3**              |
| DHT11                | VCC → 3V3, GND → GND, DATA → **GPIO6** (+ 10 kΩ pull-up to 3V3 if bare sensor) |
| Green LED            | **GPIO5** → 220 Ω → LED → GND                                              |
| Red LED              | **GPIO7** → 220 Ω → LED → GND                                              |
| Active buzzer        | **GPIO10** → 1 kΩ → NPN base; emitter → GND; collector → buzzer `-`; buzzer `+` → 5V |
| Acknowledge button   | on-board BOOT button (**GPIO9**), no wiring                                |

> The 5.1 kΩ series resistor limits the wiper to ~2.2 V, so the full travel covers 0-22 mA: both end stops trigger a NAMUR NE43 loop fault on purpose.

## Build and flash

Requires **ESP-IDF v5.4 or later**. The Modbus stack (`espressif/esp-modbus`) is downloaded automatically by the component manager.

```bash
cd firmware
idf.py set-target esp32c3
idf.py menuconfig        # "Industrial IoT node" menu: Wi-Fi SSID and password (2.4 GHz)
idf.py build flash monitor
```

Wi-Fi credentials are stored in `sdkconfig`, which is excluded from Git.

## Modbus TCP interface

The node is a Modbus TCP server (unit id 1, port 502). The control loop never depends on the network: if Wi-Fi drops, acquisition and local alarms keep running.

| Address | Type | Content | Scaling |
|---------|------|---------|---------|
| IR0  | input | pressure | bar × 100 |
| IR1  | input | loop current | mA × 100 |
| IR2  | input | tank level | % × 10 |
| IR3  | input | light | % × 10 |
| IR4  | input | temperature | °C × 10, signed |
| IR5  | input | humidity | %RH × 10 |
| IR6  | input | fault flags | bit0 loop, bit1 DHT11, bit2 acquisition stalled |
| IR7  | input | alarms active | bit0 pressure high, bit1 level low, bit2 temp high, bit3 sensor fault |
| IR8  | input | alarms unacknowledged | same bits |
| IR9-10 | input | uptime (s) | 32-bit, high word first |
| IR11 | input | samples processed | low word |
| IR12 | input | queue overruns | low word |
| IR13 | input | heartbeat | +1 every 250 ms: the supervisor detects frozen data |
| HR0  | holding | command | write 1 = acknowledge all alarms |

A dependency-free Python client (raw sockets, FC04 / FC06) is provided for testing from a PC:

```bash
python tools/modbus_client.py <node-ip>          # live view
python tools/modbus_client.py <node-ip> --ack    # remote alarm acknowledgement
```

## Unit tests (host)

The signal conditioning and alarm logic contain no hardware dependency and are tested on a PC:

```bash
make -C tests
```

## Supervision gateway (Raspberry Pi)

The `gateway/` folder runs a small SCADA stack with Docker Compose:

| Service    | Role |
|------------|------|
| collector  | Python, standard library only: polls the node every second, decodes the register map, writes to InfluxDB. Records communication loss (`comm_ok = 0`) and frozen data (`stale = 1`, detected from the heartbeat register), reconnects with exponential backoff, buffers points if the database is unreachable. |
| InfluxDB 2 | time-series storage, 30-day retention |
| Grafana    | provisioned dashboard: status tiles, alarm state timeline, pressure / loop current / level / temperature trends with alarm thresholds |

```bash
cd gateway
cp .env.example .env      # set NODE_HOST, passwords and a token (openssl rand -hex 32)
docker compose up -d --build
```

Dashboard: `http://<pi-address>:3000`

## Roadmap

- [x] Multi-task acquisition, processing, alarms, health supervision
- [x] Host unit tests + CI
- [x] Wi-Fi + Modbus TCP server exposing the process image, remote acknowledgement
- [x] Raspberry Pi gateway: Modbus polling, time-series storage, Grafana dashboard
- [ ] CAN bus link to a second node (ESP32-C3 TWAI ↔ Arduino + MCP2515)
