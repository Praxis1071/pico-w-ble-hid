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

    # Prefer USB serial devices (including Pico W's /dev/ttyACM*).
    usb_ports = [
        port for port in ports
        if port.vid is not None
        or port.device.startswith(("/dev/ttyACM", "/dev/ttyUSB"))
    ]
    if usb_ports:
        ports = usb_ports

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
        # Allow TEXT "hello world" without shell-style escaping.
        if len(payload) >= 2 and payload[0] == payload[-1] and payload[0] in ('"', "'"):
            payload = payload[1:-1]
    elif upper.startswith("KEY "):
        key = command[4:].strip().upper()
        if key not in ALLOWED_KEYS:
            raise ValueError("Unsupported key. Type HELP to see allowed keys.")
        return f"KEY {key}"
    elif one_shot:
        payload = command
    else:
        # In interactive mode, ordinary input is treated as text.
        payload = command
        if len(payload) >= 2 and payload[0] == payload[-1] and payload[0] in ('"', "'"):
            payload = payload[1:-1]

    if (
        not payload
        or len(payload) > 90
        or not payload.isascii()
        or any(ord(char) < 32 or ord(char) > 126 for char in payload)
    ):
        unsupported = sorted({char for char in payload if not char.isascii()})
        if unsupported:
            chars = ", ".join(
                f"{char!r} (U+{ord(char):04X})" for char in unsupported[:5]
            )
            raise ValueError(
                "Turkish/Unicode characters are not supported by the current "
                f"US-keyboard firmware: {chars}. Use basic English characters "
                "for now."
            )
        raise ValueError("TEXT accepts 1–90 printable characters (ASCII only).")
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
    accepted = False
    rejected = False
    while time.monotonic() < deadline:
        line = connection.readline()
        if not line:
            continue
        message = line.decode("utf-8", errors="replace").rstrip()
        print(message)
        if "[ERR]" in message:
            rejected = True
        elif "[OK] queued " in message or "[STATUS]" in message:
            accepted = True

    if rejected:
        return 1
    if not accepted:
        print("[USB] Pico W did not confirm the command.", file=sys.stderr)
        return 1
    return 0


def run_interactive(connection, port: str) -> int:
    stop = threading.Event()
    reader = threading.Thread(
        target=receive_loop, args=(connection, stop), daemon=True
    )
    reader.start()

    print(f"Connected to {port} (USB CDC)")
    print("Type text directly, or use TEXT <text> | KEY <name> | STATUS")
    print("HELP shows commands; QUIT closes the connection.")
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
                    "Type text directly or use TEXT <text> (quotes optional), "
                    "KEY ENTER/TAB/ESC/BACKSPACE/SPACE/UP/DOWN/LEFT/RIGHT/"
                    "CTRL+L, STATUS or QUIT. Text currently supports ASCII only."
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
            "pyserial is missing. On CachyOS/Arch run: "
            "sudo pacman -S python-pyserial. See README.md for other distros.",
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
        if isinstance(error, PermissionError) or "Permission denied" in str(error):
            print(
                "[USB] Serial port permission denied. On CachyOS/Arch, run: "
                "sudo usermod -aG uucp $USER, then log out and back in. "
                "Do not run picousb.py with sudo.",
                file=sys.stderr,
            )
        else:
            print(f"[USB] {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
