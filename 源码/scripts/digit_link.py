"""Pixel-only serial link; no model or local prediction code."""
import binascii
import json
import struct
import time
import serial


def frame(seq, kind, pixels=b""):
    expected = {0: 784, 1: 4096, 2: 4096, 16: 0, 17: 0, 18: 1, 19: 1, 20: 1, 21: 1, 22: 1, 32: 784, 33: 12288, 34: 12288, 35: 12288, 36: 12288, 37: 8192}
    if kind not in expected or len(pixels) != expected[kind]:
        raise ValueError("Wrong pixel packet size/type")
    data = struct.pack("<4sHBBH", b"DGT1", seq, kind, 0, len(pixels)) + pixels
    return data + struct.pack("<H", binascii.crc_hqx(data, 0xffff))


class DigitLink:
    def __init__(self, port="COM7", baud=460800):
        self.serial = serial.Serial(port, baud, timeout=0.05, write_timeout=2)
        # Let WCH-Link apply USB/UART configuration before sending the first header.
        time.sleep(.2)
        self.serial.reset_input_buffer()
        self.seq = 0
        self.received = bytearray()

    def transact(self, kind, pixels=b"", timeout=3):
        self.seq = self.seq % 65535 + 1
        self.serial.write(frame(self.seq, kind, pixels))
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            chunk = self.serial.read(max(1,min(self.serial.in_waiting,4096)))
            self.received.extend(chunk)
            if len(self.received)>16384:
                self.received.clear()
                continue
            while b'\n' in self.received:
                end=self.received.index(b'\n')+1
                raw=bytes(self.received[:end]);del self.received[:end]
                try:result=json.loads(raw)
                except (ValueError,UnicodeDecodeError):continue
                if isinstance(result,dict) and result.get('seq')==self.seq:return result
        raise TimeoutError("板卡未回应；请确认当前固件与程序匹配，并关闭其他串口程序。")

    def close(self):
        self.serial.close()
