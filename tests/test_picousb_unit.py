import io
import unittest
import sys
from pathlib import Path
from contextlib import redirect_stderr, redirect_stdout
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import picousb


class FakeConnection:
    def __init__(self, responses=()):
        self.responses = list(responses)
        self.written = []

    def write(self, data):
        self.written.append(data)

    def flush(self):
        pass

    def readline(self):
        return self.responses.pop(0) if self.responses else b""


class PicoUsbUnitTests(unittest.TestCase):
    def test_normalizes_plain_and_quoted_text(self):
        self.assertEqual(picousb.normalize_command("Hello"), "TEXT Hello")
        self.assertEqual(
            picousb.normalize_command('TEXT "hello world"'),
            "TEXT hello world",
        )

    def test_rejects_unsupported_key_and_unicode(self):
        with self.assertRaises(ValueError):
            picousb.normalize_command("KEY DELETE")
        self.assertEqual(picousb.normalize_command("Çağrı"), "TEXT Çağrı")
        self.assertEqual(picousb.normalize_command("İıÖöŞşÇçĞğÜü"), "TEXT İıÖöŞşÇçĞğÜü")
        with self.assertRaises(ValueError):
            picousb.normalize_command("café")

    def test_serial_command_uses_utf8(self):
        connection = FakeConnection()
        picousb.send_command(connection, "TEXT Çağrı")
        self.assertEqual(connection.written, ["TEXT Çağrı\\n".encode("utf-8")])

    def test_one_shot_succeeds_only_after_device_acknowledgement(self):
        connection = FakeConnection([b"[OK] queued 5 key(s)\r\n"])
        with patch("picousb.time.monotonic", side_effect=[0.0, 0.0]):
            with redirect_stdout(io.StringIO()):
                result = picousb.run_one_shot(connection, "TEXT Hello")
        self.assertEqual(result, 0)
        self.assertEqual(connection.written, [b"TEXT Hello\n"])

    def test_one_shot_fails_when_device_rejects_command(self):
        connection = FakeConnection([b"[ERR] BLE HID is not ready\r\n"])
        with patch("picousb.time.monotonic", side_effect=[0.0, 0.0]):
            with redirect_stdout(io.StringIO()):
                result = picousb.run_one_shot(connection, "TEXT Hello")
        self.assertEqual(result, 1)

    def test_one_shot_fails_when_device_does_not_respond(self):
        connection = FakeConnection()
        with patch("picousb.time.monotonic", side_effect=[0.0, 2.0]):
            with redirect_stderr(io.StringIO()):
                result = picousb.run_one_shot(connection, "TEXT Hello")
        self.assertEqual(result, 1)


if __name__ == "__main__":
    unittest.main()
