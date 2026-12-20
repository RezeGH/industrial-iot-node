#!/usr/bin/env python3
"""
Gateway collector: polls the node over Modbus TCP and stores the values in InfluxDB.

Design choices, as in a small SCADA:
  * fixed polling period, independent of how long a request takes;
  * communication loss is recorded as data (comm_ok = 0), not only logged;
  * frozen data is detected with the node heartbeat register (stale = 1);
  * automatic reconnection with exponential backoff, no crash on network errors.

Configuration comes from environment variables (see ../.env.example).
Standard library only: easy to audit, nothing to pip install.
"""
import logging
import os
import signal
import time
import urllib.error
import urllib.request

from modbus_tcp import ModbusTcp, ModbusError

NODE_HOST = os.environ.get("NODE_HOST", "192.168.1.23")
NODE_PORT = int(os.environ.get("NODE_PORT", "502"))
NODE_NAME = os.environ.get("NODE_NAME", "esp32c3-01")
POLL_PERIOD_S = float(os.environ.get("POLL_PERIOD_S", "1.0"))
STALE_AFTER_S = float(os.environ.get("STALE_AFTER_S", "5.0"))

INFLUX_URL = os.environ.get("INFLUX_URL", "http://influxdb:8086")
INFLUX_ORG = os.environ.get("INFLUX_ORG", "home")
INFLUX_BUCKET = os.environ.get("INFLUX_BUCKET", "industrial")
INFLUX_TOKEN = os.environ.get("INFLUX_TOKEN", "")

ALARM_BITS = ["pressure_high", "level_low", "temp_high", "sensor_fault"]
FAULT_BITS = ["loop", "dht11", "acq_stalled"]

log = logging.getLogger("collector")


def s16(v: int) -> int:
    return v - 0x10000 if v & 0x8000 else v


def decode(regs: list) -> dict:
    """Register map documented in firmware/components/modbus_server/include/modbus_server.h."""
    fields = {
        "pressure_bar": regs[0] / 100,
        "current_ma": regs[1] / 100,
        "level_pct": regs[2] / 10,
        "light_pct": regs[3] / 10,
        "temperature_c": s16(regs[4]) / 10,
        "humidity_pct": regs[5] / 10,
        "fault_flags": regs[6],
        "alarms_active": regs[7],
        "alarms_unack": regs[8],
        "uptime_s": (regs[9] << 16) | regs[10],
        "samples": regs[11],
        "overruns": regs[12],
        "heartbeat": regs[13],
    }
    # One 0/1 field per alarm and fault: directly usable in Grafana state timelines.
    for i, name in enumerate(ALARM_BITS):
        fields[f"alarm_{name}"] = (regs[7] >> i) & 1
        fields[f"unack_{name}"] = (regs[8] >> i) & 1
    for i, name in enumerate(FAULT_BITS):
        fields[f"fault_{name}"] = (regs[6] >> i) & 1
    return fields


def line_protocol(measurement: str, fields: dict, ts_ms: int) -> str:
    parts = []
    for key, value in fields.items():
        if isinstance(value, bool):
            value = int(value)
        parts.append(f"{key}={value}i" if isinstance(value, int) else f"{key}={value}")
    return f"{measurement},node={NODE_NAME} {','.join(parts)} {ts_ms}"


class Influx:
    def __init__(self):
        self.url = f"{INFLUX_URL}/api/v2/write?org={INFLUX_ORG}&bucket={INFLUX_BUCKET}&precision=ms"
        self.buffer = []                     # points kept while InfluxDB is unreachable

    def write(self, line: str):
        self.buffer.append(line)
        self.buffer = self.buffer[-3600:]    # keep at most one hour of data in memory
        req = urllib.request.Request(
            self.url,
            data="\n".join(self.buffer).encode(),
            headers={"Authorization": f"Token {INFLUX_TOKEN}", "Content-Type": "text/plain"},
            method="POST",
        )
        try:
            urllib.request.urlopen(req, timeout=5).close()
            self.buffer.clear()
        except urllib.error.HTTPError as e:
            if 400 <= e.code < 500:              # rejected data or bad token: retrying will not help
                log.error("InfluxDB rejected the write (%d %s): %s", e.code, e.reason, e.read()[:200])
                self.buffer.clear()
            else:
                log.warning("InfluxDB error %d, %d point(s) buffered", e.code, len(self.buffer))
        except (urllib.error.URLError, OSError) as e:
            log.warning("InfluxDB write failed (%s), %d point(s) buffered", e, len(self.buffer))


def main():
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    running = True

    def stop(*_):
        nonlocal running
        running = False

    signal.signal(signal.SIGTERM, stop)
    signal.signal(signal.SIGINT, stop)

    node = ModbusTcp(NODE_HOST, NODE_PORT)
    influx = Influx()
    backoff = 1.0
    comm_ok = None
    last_heartbeat, last_change = None, time.monotonic()
    next_poll = time.monotonic()

    log.info("polling %s:%d every %.1f s -> %s bucket '%s'", NODE_HOST, NODE_PORT, POLL_PERIOD_S, INFLUX_URL, INFLUX_BUCKET)

    while running:
        ts_ms = int(time.time() * 1000)
        try:
            regs = node.read_input_registers(0, 14)
            fields = decode(regs)

            now = time.monotonic()
            if regs[13] != last_heartbeat:
                last_heartbeat, last_change = regs[13], now
            fields["stale"] = int(now - last_change > STALE_AFTER_S)
            fields["comm_ok"] = 1

            influx.write(line_protocol("node", fields, ts_ms))
            if comm_ok is not True:
                log.info("communication with the node OK")
            comm_ok, backoff = True, 1.0

        except (OSError, ModbusError) as e:
            node.close()
            influx.write(line_protocol("node", {"comm_ok": 0}, ts_ms))
            if comm_ok is not False:
                log.error("communication with the node lost: %s", e)
            comm_ok = False
            time.sleep(backoff)
            backoff = min(backoff * 2, 30.0)  # exponential backoff, at most 30 s
            next_poll = time.monotonic()
            continue

        next_poll += POLL_PERIOD_S
        time.sleep(max(0.0, next_poll - time.monotonic()))

    node.close()
    log.info("collector stopped")


if __name__ == "__main__":
    main()
