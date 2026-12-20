#!/usr/bin/env python3
"""
Minimal Modbus TCP client for the industrial IoT node (no external library).

Usage:
    python modbus_client.py 192.168.1.42            # live view, refresh every second
    python modbus_client.py 192.168.1.42 --ack      # acknowledge all alarms remotely

Implements the two function codes the node needs, straight from the spec:
    FC04 Read Input Registers, FC06 Write Single Register.
"""
import argparse
import socket
import struct
import sys
import time
import os
os.system("")   # active les codes couleur et l'effacement d'écran sous Windows

UNIT_ID = 1
ALARMS = ["PRESSURE HIGH", "LEVEL LOW", "TEMP HIGH", "SENSOR FAULT"]
FAULTS = ["4-20 mA LOOP", "DHT11", "ACQ STALLED"]


class ModbusTcp:
    def __init__(self, host: str, port: int = 502, timeout: float = 2.0):
        self.sock = socket.create_connection((host, port), timeout=timeout)
        self.tid = 0

    def _request(self, pdu: bytes) -> bytes:
        self.tid = (self.tid + 1) & 0xFFFF
        # MBAP header: transaction id, protocol id (0), length (unit id + PDU), unit id
        self.sock.sendall(struct.pack(">HHHB", self.tid, 0, len(pdu) + 1, UNIT_ID) + pdu)
        header = self._recv_exact(7)
        tid, _, length, _ = struct.unpack(">HHHB", header)
        if tid != self.tid:
            raise IOError(f"transaction id mismatch ({tid} != {self.tid})")
        resp = self._recv_exact(length - 1)
        if resp[0] & 0x80:
            raise IOError(f"Modbus exception code {resp[1]} for function {resp[0] & 0x7F}")
        return resp

    def _recv_exact(self, n: int) -> bytes:
        data = b""
        while len(data) < n:
            chunk = self.sock.recv(n - len(data))
            if not chunk:
                raise IOError("connection closed by the node")
            data += chunk
        return data

    def read_input_registers(self, address: int, count: int) -> list:
        resp = self._request(struct.pack(">BHH", 0x04, address, count))
        return list(struct.unpack(f">{count}H", resp[2:2 + 2 * count]))

    def write_register(self, address: int, value: int) -> None:
        self._request(struct.pack(">BHH", 0x06, address, value))

    def close(self):
        self.sock.close()


def s16(v: int) -> int:
    return v - 0x10000 if v & 0x8000 else v


def names(bits: int, labels: list) -> str:
    active = [label for i, label in enumerate(labels) if bits & (1 << i)]
    return ", ".join(active) if active else "-"


def show(r: list, last_heartbeat):
    stale = last_heartbeat is not None and r[13] == last_heartbeat
    uptime = (r[9] << 16) | r[10]
    print(f"Pressure   {r[0] / 100:6.2f} bar   ({r[1] / 100:5.2f} mA)")
    print(f"Level      {r[2] / 10:6.1f} %")
    print(f"Light      {r[3] / 10:6.1f} %")
    print(f"Temp       {s16(r[4]) / 10:6.1f} C     RH {r[5] / 10:.1f} %")
    print(f"Faults     {names(r[6], FAULTS)}")
    print(f"Alarms     active: {names(r[7], ALARMS)} | unacknowledged: {names(r[8], ALARMS)}")
    print(f"Node       uptime {uptime} s | samples {r[11]} | overruns {r[12]} | heartbeat {r[13]}"
          + ("   <-- DATA NOT REFRESHING" if stale else ""))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("host", help="IP address printed by the node at boot")
    parser.add_argument("--port", type=int, default=502)
    parser.add_argument("--ack", action="store_true", help="acknowledge all alarms and exit")
    args = parser.parse_args()

    client = ModbusTcp(args.host, args.port)
    try:
        if args.ack:
            client.write_register(0, 1)
            print("Acknowledge command sent.")
            return
        last = None
        while True:
            regs = client.read_input_registers(0, 14)
            print("\033[2J\033[H", end="")          # clear screen
            print(f"Industrial IoT node @ {args.host}:{args.port}  (Ctrl+C to quit)\n")
            show(regs, last)
            last = regs[13]
            time.sleep(1)
    except KeyboardInterrupt:
        pass
    except (OSError, IOError) as e:
        sys.exit(f"Error: {e}")
    finally:
        client.close()


if __name__ == "__main__":
    main()
