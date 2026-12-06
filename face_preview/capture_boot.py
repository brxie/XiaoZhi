"""Reset the attached display board and capture a short startup log."""
import argparse
import time
from pathlib import Path

import serial
from esptool.reset import HardReset

parser = argparse.ArgumentParser()
parser.add_argument("port")
parser.add_argument("output", type=Path)
parser.add_argument("--seconds", type=float, default=35)
args = parser.parse_args()

with serial.Serial(args.port, 115200, timeout=0.25) as port:
    port.reset_input_buffer()
    HardReset(port, uses_usb=True)()
    deadline = time.monotonic() + args.seconds
    with args.output.open("wb") as output:
        while time.monotonic() < deadline:
            output.write(port.read(8192))
print(f"Captured startup to {args.output}")
