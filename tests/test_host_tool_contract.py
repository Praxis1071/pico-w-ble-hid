from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
TOOL = (ROOT / "picousb.py").read_text()


class HostToolContractTests(unittest.TestCase):
    def test_uses_usb_serial_and_auto_detects_ports(self):
        self.assertIn("list_ports.comports()", TOOL)
        self.assertIn("serial.Serial(", TOOL)
        self.assertIn('"--port"', TOOL)

    def test_supports_interactive_and_one_shot_modes(self):
        self.assertIn('nargs="*"', TOOL)
        self.assertIn("run_interactive", TOOL)
        self.assertIn("run_one_shot", TOOL)
        self.assertIn("normalize_command", TOOL)

    def test_only_sends_documented_commands(self):
        self.assertIn('"STATUS"', TOOL)
        self.assertIn('"TEXT "', TOOL)
        self.assertIn('"KEY "', TOOL)
        self.assertIn("ALLOWED_KEYS", TOOL)

    def test_text_is_bounded_printable_ascii(self):
        self.assertIn("len(payload) > 90", TOOL)
        self.assertIn("payload.isascii()", TOOL)
        self.assertIn("ord(char) < 32", TOOL)

    def test_no_shell_or_automatic_input(self):
        self.assertNotIn("subprocess", TOOL)
        self.assertNotIn("os.system", TOOL)
        self.assertNotIn("example.com", TOOL)
        self.assertIn("No keystrokes are sent automatically", TOOL)

    def test_root_installer_handles_python_dependency(self):
        installer = (ROOT / "install.sh").read_text()
        self.assertIn("python-pyserial", installer)
        self.assertIn("python3-serial", installer)
        self.assertTrue((ROOT / "install.sh").is_file())
        self.assertFalse((ROOT / "requirements.txt").exists())
        self.assertFalse((ROOT / "scripts").exists())


if __name__ == "__main__":
    unittest.main()
