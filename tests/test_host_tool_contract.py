from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
TOOL = (ROOT / "picousb.py").read_text()
WEB_SERVER = (ROOT / "firmware" / "web_server.c").read_text()


class HostToolContractTests(unittest.TestCase):
    def test_uses_usb_serial_and_auto_detects_ports(self):
        self.assertIn("list_ports.comports()", TOOL)
        self.assertIn("serial.Serial(", TOOL)
        self.assertIn('"--port"', TOOL)

    def test_supports_interactive_and_one_shot_modes(self):
        self.assertIn('nargs="*"', TOOL)
        self.assertIn("run_interactive", TOOL)
        self.assertIn("run_one_shot", TOOL)
        self.assertIn('"[OK] queued "', TOOL)
        self.assertIn("Pico W did not confirm the command", TOOL)
        self.assertIn("normalize_command", TOOL)

    def test_only_sends_documented_commands(self):
        self.assertIn('"STATUS"', TOOL)
        self.assertIn('"TEXT "', TOOL)
        self.assertIn('"KEY "', TOOL)
        self.assertIn("ALLOWED_KEYS", TOOL)

    def test_text_is_bounded_and_supports_turkish_q_characters(self):
        self.assertIn("len(payload) > 90", TOOL)
        self.assertIn("supported_turkish", TOOL)
        self.assertIn('encode("utf-8")', TOOL)
        self.assertIn("len(payload) > 90", TOOL)
        self.assertIn("X-Pico-Request", WEB_SERVER)

    def test_interactive_mode_accepts_plain_text_and_quoted_text(self):
        self.assertIn("ordinary input is treated as text", TOOL)
        self.assertIn("payload[1:-1]", TOOL)
        self.assertIn("Type text directly", TOOL)

    def test_port_picker_prefers_usb_serial_devices(self):
        self.assertIn("Prefer USB serial devices", TOOL)
        self.assertIn('"/dev/ttyACM"', TOOL)
        self.assertIn('"/dev/ttyUSB"', TOOL)

    def test_permission_error_has_actionable_arch_guidance(self):
        self.assertIn('sudo usermod -aG uucp "$USER"', TOOL)
        self.assertIn("newgrp uucp", TOOL)
        self.assertIn("id -nG", TOOL)
        self.assertIn("stat -c '%A %U:%G %n' /dev/ttyACM0", TOOL)
        self.assertIn("do NOT use sudo", TOOL)

    def test_ap_ipv4_is_configured_before_dhcp_and_http(self):
        self.assertIn('#include "lwip/netif.h"', WEB_SERVER)
        self.assertIn("netif_set_addr(&cyw43_state.netif[CYW43_ITF_AP]", WEB_SERVER)
        self.assertIn("dhcp_server_init(&dhcp_server, &cyw43_state.netif[CYW43_ITF_AP]", WEB_SERVER)
        self.assertIn("tcp_bind(http_listener, &gateway, 80)", WEB_SERVER)
        self.assertLess(
            WEB_SERVER.index("netif_set_addr(&cyw43_state.netif[CYW43_ITF_AP]"),
            WEB_SERVER.index("dhcp_server_init(&dhcp_server")
        )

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
