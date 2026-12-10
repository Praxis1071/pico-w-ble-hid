from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
TOOL = (ROOT / "tools" / "picoctl.py").read_text()
LAUNCHER = (ROOT / "picoctl").read_text()


class HostToolContractTests(unittest.TestCase):
    def test_uses_usb_serial_and_auto_detects_ports(self):
        self.assertIn("serial.tools.list_ports.comports()", TOOL)
        self.assertIn("serial.Serial(", TOOL)
        self.assertIn("--port", TOOL)

    def test_only_sends_documented_commands(self):
        self.assertIn('"STATUS"', TOOL)
        self.assertIn('"TEXT "', TOOL)
        self.assertIn('"KEY "', TOOL)
        self.assertIn("allowed = {", TOOL)

    def test_text_is_bounded_printable_ascii(self):
        self.assertIn("len(payload) > 96", TOOL)
        self.assertIn("payload.isascii()", TOOL)
        self.assertIn("ord(c) < 32", TOOL)

    def test_no_shell_or_automatic_input(self):
        self.assertNotIn("subprocess", TOOL)
        self.assertNotIn("os.system", TOOL)
        self.assertNotIn("example.com", TOOL)
        self.assertIn("Connecting never types anything.", TOOL)

    def test_launcher_uses_project_virtual_environment(self):
        self.assertIn(".venv/bin/python", LAUNCHER)


if __name__ == "__main__":
    unittest.main()
