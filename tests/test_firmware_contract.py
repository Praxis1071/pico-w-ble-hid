from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
MAIN = (ROOT / "firmware" / "main.c").read_text()
GATT = (ROOT / "firmware" / "pico_w_ble_hid.gatt").read_text()
CMAKE = (ROOT / "firmware" / "CMakeLists.txt").read_text()

class FirmwareContractTests(unittest.TestCase):
    def test_hogp_keyboard_service_is_registered(self):
        self.assertIn("#import <hids.gatt>", GATT)
        self.assertIn("GATT_DATABASE_HASH", GATT)
        self.assertIn("hids_device_init", MAIN)

    def test_secure_bonding_is_requested(self):
        self.assertIn("SM_AUTHREQ_SECURE_CONNECTION | SM_AUTHREQ_BONDING", MAIN)
        self.assertIn("sm_request_pairing(connection_handle)", MAIN)
        self.assertIn("pico_btstack_flash_bank", CMAKE)

    def test_input_reports_are_gated_by_encryption_and_subscription(self):
        self.assertIn("input_report_enabled", MAIN)
        self.assertIn("link_encrypted", MAIN)
        self.assertIn("start_demo_if_ready", MAIN)
        self.assertIn("HCI_EVENT_ENCRYPTION_CHANGE_V2", MAIN)
        self.assertIn("HIDS_SUBEVENT_BOOT_KEYBOARD_INPUT_REPORT_ENABLE", MAIN)
        self.assertIn("HIDS_SUBEVENT_PROTOCOL_MODE", MAIN)

    def test_only_fixed_safe_demo_is_present(self):
        self.assertIn('"example.com"', (ROOT / "docs" / "AUTOMATION.md").read_text())
        self.assertNotIn("system(", MAIN)
        self.assertNotIn("popen(", MAIN)
        self.assertIn("TX_WAIT_RELEASE", MAIN)
        self.assertIn("TX_WAIT_NEXT", MAIN)

    def test_disconnect_resets_and_restarts_advertising(self):
        self.assertIn("HCI_EVENT_DISCONNECTION_COMPLETE", MAIN)
        self.assertIn("start_advertising();", MAIN)

if __name__ == "__main__":
    unittest.main()
