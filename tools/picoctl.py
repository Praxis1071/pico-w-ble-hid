#!/usr/bin/env python3
"""Small interactive USB CDC terminal for Pico W BLE HID."""

from __future__ import annotations

import argparse
import sys
import threading
import time


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Connect to a Pico W over USB CDC and send BLE HID commands."
    )
    parser.add_argument("--port", help="Serial device (auto-detected when omitted)")
    parser.add_argument("--baud", type=int, default=115200, help="CDC line rate (default: 115200)")
    return parser.parse_args()


def choose_port(serial_module, requested: str | None) -> str:
    ports = list(serial_module.tools.list_ports.comports())
    if requested:
        if not any(port.device == requested for port in ports):
            raise RuntimeError(f"Serial device not found: {requested}")
        return requested
    if not ports:
        raise RuntimeError("No serial device found. Connect the Pico W with a USB data cable.")
    if len(ports) == 1:
        return ports[0].device
    print("Available serial devices:")
    for index, port in enumerate(ports, 1):
        description = port.description or "Serial device"
        print(f"  {index}. {port.device} — {description}")
    while True:
        answer = input("Select device number: ").strip()
        if answer.isdigit() and 1 <= int(answer) <= len(ports):
            return ports[int(answer) - 1].device
        print("Enter one of the listed numbers.")


def receive_loop(connection, stop: threading.Event) -> None:
    while not stop.is_set():
        try:
            line = connection.readline()
            if line:
                print("\n" + line.decode("utf-8", errors="replace").rstrip())
                print("pico> ", end="", flush=True)
        except Exception as error:  # serial disconnect
            if not stop.is_set():
                print(f"\n[USB] Connection lost: {error}")
            stop.set()


def main() -> int:
    args = parse_args()
    try:
        import serial
        from serial.tools import list_ports  # noqa: F401
    except ImportError:
        print("pyserial is missing. Run ./scripts/install-host-tool.sh", file=sys.stderr)
        return 2

    serial.tools = type("SerialTools", (), {"list_ports": __import__("serial.tools.list_ports", fromlist=["comports"])})
    try:
        port = choose_port(serial, args.port)
        connection = serial.Serial(port, args.baud, timeout=0.2, write_timeout=2)
    except Exception as error:
        print(f"[USB] {error}", file=sys.stderr)
        return 1

    stop = threading.Event()
    reader = threading.Thread(target=receive_loop, args=(connection, stop), daemon=True)
    reader.start()
    print(f"Connected: {port} (USB CDC)")
    print("Commands: TEXT <text> | KEY <name> | STATUS | HELP | QUIT")
    print("Only explicit commands are sent. Connecting never types anything.")
    try:
        while not stop.is_set():
            try:
                command = input("pico> ").strip()
            except EOFError:
                break
            if not command:
                continue
            upper = command.upper()
            if upper in {"QUIT", "EXIT"}:
                break
            if upper == "HELP":
                print("TEXT <ASCII text> | KEY ENTER/TAB/ESC/BACKSPACE/SPACE/UP/DOWN/LEFT/RIGHT/CTRL+L | STATUS | QUIT")
                continue
            if upper.startswith("TEXT "):
                payload = command[5:]
                if not payload or len(payload) > 96 or not payload.isascii() or any(ord(c) < 32 or ord(c) > 126 for c in payload):
                    print("[LOCAL] TEXT accepts 1–96 printable ASCII characters.")
                    continue
            elif upper.startswith("KEY "):
                key = command[4:].upper()
                allowed = {"ENTER", "ESC", "BACKSPACE", "TAB", "SPACE", "UP", "DOWN", "LEFT", "RIGHT", "CTRL+L"}
                if key not in allowed:
                    print("[LOCAL] Unsupported key. Type HELP.")
                    continue
                command = "KEY " + key
            elif upper != "STATUS":
                print("[LOCAL] Unknown command. Type HELP.")
                continue
            connection.write((command + "\n").encode("ascii"))
            connection.flush()
    except KeyboardInterrupt:
        print("\nClosing USB connection...")
    finally:
        stop.set()
        reader.join(timeout=0.5)
        connection.close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
