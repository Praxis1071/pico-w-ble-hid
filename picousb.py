#!/usr/bin/env python3
"""USB CDC controller for the Raspberry Pi Pico W BLE HID project."""

from __future__ import annotations

import argparse
import sys
import threading
import time

ALLOWED_KEYS = {
    "ENTER", "ESC", "BACKSPACE", "TAB", "SPACE",
    "UP", "DOWN", "LEFT", "RIGHT", "CTRL+L",
}


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Send explicit BLE HID commands to a Pico W over USB CDC."
    )
    parser.add_argument("--port", help="Serial port (auto-detected if omitted)")
    parser.add_argument(
        "--baud", type=int, default=115200,
        help="USB CDC line rate (default: 115200)",
    )
    parser.add_argument(
        "command", nargs="*",
        help='Optional one-shot command or text, e.g. "Hello" or KEY ENTER',
    )
    return parser.parse_args()


def choose_port(list_ports, requested: str | None) -> str:
    ports = list(list_ports.comports())
    if requested:
        if not any(port.device == requested for port in ports):
            raise RuntimeError(f"Serial port not found: {requested}")
        return requested
    if not ports:
        raise RuntimeError(
            "No serial port found. Connect the Pico W with a USB data cable."
        )
    if len(ports) == 1:
        return ports[0].device

    print("Available serial ports:")
    for index, port in enumerate(ports, 1):
        print(f"  {index}. {port.device} — {port.description or 'Serial device'}")
    while True:
        choice = input("Select port number: ").strip()
        if choice.isdigit() and 1 <= int(choice) <= len(ports):
            return ports[int(choice) - 1].device
        print("Enter one of the listed numbers.")


def normalize_command(raw: str, *, one_shot: bool = False) -> str | None:
    command = raw.strip()
    if not command:
        return None

    upper = command.upper()
    if upper == "STATUS":
        return "STATUS"
    if upper.startswith("TEXT "):
        payload = command[5:]
    elif upper.startswith("KEY "):
        key = command[4:].strip().upper()
        if key not in ALLOWED_KEYS:
            raise ValueError("Unsupported key. Type HELP to see allowed keys.")
        return f"KEY {key}"
    elif one_shot:
        payload = command
    else:
        raise ValueError("Use TEXT <text>, KEY <name>, STATUS, HELP or QUIT.")

    if (
        not payload
        or len(payload) > 90
        or not payload.isascii()
        or any(ord(char) < 32 or ord(char) > 126 for char in payload)
    ):
        raise ValueError("TEXT accepts 1–90 printable US-ASCII characters.")
    return f"TEXT {payload}"


def send_command(connection, command: str) -> None:
    connection.write((command + "\n").encode("ascii"))
    connection.flush()


def receive_loop(connection, stop: threading.Event) -> None:
    while not stop.is_set():
        try:
            line = connection.readline()
            if line:
                print("\n" + line.decode("utf-8", errors="replace").rstrip())
                print("picousb> ", end="", flush=True)
        except Exception as error:
            if not stop.is_set():
                print(f"\n[USB] Connection lost: {error}")
            stop.set()


def run_one_shot(connection, command: str) -> int:
    send_command(connection, command)
    print(f"[USB] Sent: {command}")
    deadline = time.monotonic() + 1.2
    while time.monotonic() < deadline:
        line = connection.readline()
        if line:
            print(line.decode("utf-8", errors="replace").rstrip())
    return 0


def run_interactive(connection, port: str) -> int:
    stop = threading.Event()
    reader = threading.Thread(
        target=receive_loop, args=(connection, stop), daemon=True
    )
    reader.start()

    print(f"Connected to {port} (USB CDC)")
    print("Commands: TEXT <text> | KEY <name> | STATUS | HELP | QUIT")
    print("No keystrokes are sent automatically when connecting.")
    try:
        while not stop.is_set():
            try:
                raw = input("picousb> ")
            except EOFError:
                break
            if raw.strip().upper() in {"QUIT", "EXIT"}:
                break
            if raw.strip().upper() == "HELP":
                print(
                    "TEXT <ASCII text> | KEY ENTER/TAB/ESC/BACKSPACE/SPACE/"
                    "UP/DOWN/LEFT/RIGHT/CTRL+L | STATUS | QUIT"
                )
                continue
            try:
                command = normalize_command(raw)
            except ValueError as error:
                print(f"[LOCAL] {error}")
                continue
            if command:
                send_command(connection, command)
    except KeyboardInterrupt:
        print("\nClosing USB connection...")
    finally:
        stop.set()
        reader.join(timeout=0.5)
    return 0


def main() -> int:
    args = parse_args()
    try:
        import serial
        from serial.tools import list_ports
    except ImportError:
        print(
            "pyserial is missing. Install it with your system package manager "
            "or run: python -m pip install --user -r requirements.txt",
            file=sys.stderr,
        )
        return 2

    one_shot = bool(args.command)
    try:
        command = (
            normalize_command(" ".join(args.command), one_shot=True)
            if one_shot else None
        )
        port = choose_port(list_ports, args.port)
        with serial.Serial(port, args.baud, timeout=0.2, write_timeout=2) as connection:
            if command:
                return run_one_shot(connection, command)
            return run_interactive(connection, port)
    except (RuntimeError, ValueError, OSError, serial.SerialException) as error:
        print(f"[USB] {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
