#!/usr/bin/env python3
"""
PerPetro-XIAO — send console commands over USB and print the robot's log.

    python tools/perpetro_cli.py COM9                      # interactive (type commands, Ctrl+C to quit)
    python tools/perpetro_cli.py COM9 "play sit" -w 6      # one command, print log for 6 s
    python tools/perpetro_cli.py COM9 status "mic 3"       # several commands in a row

Requires pyserial (already installed in the ESP-IDF Python environment).
The port is opened without toggling DTR/RTS, so the robot is NOT reset.
"""
import argparse
import sys
import threading
import time

import serial


def open_port(port: str) -> serial.Serial:
    s = serial.Serial()
    s.port = port
    s.baudrate = 115200
    s.timeout = 0.1
    s.dtr = False  # keep the ESP32-S3 running (DTR/RTS are reset/boot lines)
    s.rts = False
    s.open()
    return s


def pump(s: serial.Serial, seconds: float) -> None:
    end = time.time() + seconds
    while time.time() < end:
        data = s.read(4096)
        if data:
            sys.stdout.write(data.decode("utf-8", errors="replace"))
            sys.stdout.flush()


def send(s: serial.Serial, line: str) -> None:
    s.write((line.strip() + "\n").encode())
    s.flush()


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("port", help="serial port, e.g. COM9 or /dev/ttyACM0")
    ap.add_argument("commands", nargs="*", help="console commands to send")
    ap.add_argument("-w", "--wait", type=float, default=3.0, help="seconds to print the log after each command")
    args = ap.parse_args()

    s = open_port(args.port)
    pump(s, 0.3)
    if args.commands:
        for c in args.commands:
            print(f"\n### {c}")
            send(s, c)
            pump(s, args.wait)
        return 0

    stop = threading.Event()

    def reader() -> None:
        while not stop.is_set():
            data = s.read(4096)
            if data:
                sys.stdout.write(data.decode("utf-8", errors="replace"))
                sys.stdout.flush()

    threading.Thread(target=reader, daemon=True).start()
    try:
        for line in sys.stdin:
            send(s, line)
    except KeyboardInterrupt:
        pass
    stop.set()
    return 0


if __name__ == "__main__":
    sys.exit(main())
