"""Minimal Modbus TCP client (FC04 / FC06), standard library only."""
import socket
import struct


class ModbusError(IOError):
    pass


class ModbusTcp:
    def __init__(self, host: str, port: int = 502, unit_id: int = 1, timeout: float = 2.0):
        self.host, self.port, self.unit_id, self.timeout = host, port, unit_id, timeout
        self.sock = None
        self.tid = 0

    def connect(self):
        self.close()
        self.sock = socket.create_connection((self.host, self.port), timeout=self.timeout)

    def close(self):
        if self.sock:
            try:
                self.sock.close()
            finally:
                self.sock = None

    def _recv_exact(self, n: int) -> bytes:
        data = b""
        while len(data) < n:
            chunk = self.sock.recv(n - len(data))
            if not chunk:
                raise ModbusError("connection closed by the node")
            data += chunk
        return data

    def _request(self, pdu: bytes) -> bytes:
        if self.sock is None:
            self.connect()
        self.tid = (self.tid + 1) & 0xFFFF
        # MBAP header: transaction id, protocol id (0), length (unit id + PDU), unit id
        self.sock.sendall(struct.pack(">HHHB", self.tid, 0, len(pdu) + 1, self.unit_id) + pdu)
        tid, _, length, _ = struct.unpack(">HHHB", self._recv_exact(7))
        if tid != self.tid:
            raise ModbusError(f"transaction id mismatch ({tid} != {self.tid})")
        resp = self._recv_exact(length - 1)
        if resp[0] & 0x80:
            raise ModbusError(f"exception code {resp[1]} for function {resp[0] & 0x7F}")
        return resp

    def read_input_registers(self, address: int, count: int) -> list:
        resp = self._request(struct.pack(">BHH", 0x04, address, count))
        return list(struct.unpack(f">{count}H", resp[2:2 + 2 * count]))

    def write_register(self, address: int, value: int) -> None:
        self._request(struct.pack(">BHH", 0x06, address, value))
