from pathlib import Path
import re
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
        self.assertIn("pico_btstack_cyw43", CMAKE)

    def test_input_requires_encryption_and_hid_subscription(self):
        self.assertIn("link_encrypted && input_report_enabled", MAIN)
        self.assertIn("HCI_EVENT_ENCRYPTION_CHANGE_V2", MAIN)
        self.assertIn("HIDS_SUBEVENT_BOOT_KEYBOARD_INPUT_REPORT_ENABLE", MAIN)
        self.assertIn("HIDS_SUBEVENT_PROTOCOL_MODE", MAIN)

    def test_hids_report_subscription_uses_pinned_btstack_accessor(self):
        handler = MAIN.split("static void hids_packet_handler", 1)[1].split("static void hci_packet_handler", 1)[0]
        event = handler.split("case HIDS_SUBEVENT_INPUT_REPORT_ENABLE:", 1)[1].split("case HIDS_SUBEVENT_BOOT_KEYBOARD_INPUT_REPORT_ENABLE:", 1)[0]
        self.assertIn("hids_subevent_input_report_enable_get_enable(packet)", event)
        self.assertNotIn("packet[6]", event)

    def test_usb_is_cdc_only_and_never_usb_hid(self):
        self.assertIn("pico_enable_stdio_usb(pico_w_ble_hid 1)", CMAKE)
        self.assertIn("pico_enable_stdio_uart(pico_w_ble_hid 0)", CMAKE)
        self.assertIn("stdio_getchar_timeout_us", MAIN)
        self.assertNotIn("tud_hid", MAIN)
        self.assertNotIn("tinyusb_device", MAIN)

    def test_serial_commands_are_bounded_and_allowlisted(self):
        for item in ("SERIAL_LINE_MAX", "KEY_QUEUE_CAPACITY", 'strncmp(line, "TEXT ", 5)', 'strncmp(line, "KEY ", 4)', 'strcmp(line, "STATUS")', "map_named_key", "map_utf8_character", "Turkish Q", "MOD_RIGHT_ALT", "case 0x60", "#define SERIAL_LINE_MAX 192"):
            self.assertIn(item, MAIN)

    def test_turkish_q_characters_use_expected_hid_usages(self):
        mapper = MAIN.split("static bool map_utf8_character", 1)[1].split("static bool map_named_key", 1)[0]
        expected = {"00e7":("0x37",""),"00c7":("0x37","MOD_LEFT_SHIFT"),"011f":("0x2f",""),"011e":("0x2f","MOD_LEFT_SHIFT"),"0131":("0x0c",""),"0130":("0x34","MOD_LEFT_SHIFT"),"00f6":("0x36",""),"00d6":("0x36","MOD_LEFT_SHIFT"),"015f":("0x33",""),"015e":("0x33","MOD_LEFT_SHIFT"),"00fc":("0x30",""),"00dc":("0x30","MOD_LEFT_SHIFT")}
        for cp,(usage,modifier) in expected.items():
            pattern=rf"case 0x{cp}: out->"+(rf"modifier = {modifier}; out->" if modifier else "")+rf"keycode = {usage}; return true;"
            with self.subTest(codepoint=cp): self.assertRegex(mapper,pattern)
        ascii_mapper=MAIN.split("static bool map_ascii",1)[1].split("static bool map_utf8_character",1)[0]
        self.assertIn("ch == 'i' ? 0x34",ascii_mapper)
        self.assertIn("ch == 'I' ? 0x0c",ascii_mapper)

    def test_ble_transmit_queue_and_retry_handling_are_preserved(self):
        for item in ("request_hid_send_now","record_tx_failure","TX_PRESS_PENDING","TX_RELEASE_PENDING","hids_device_send_input_report","hids_device_send_boot_keyboard_input_report","btstack_run_loop_set_timer(&service_timer, 10)","queue_count == 0"):
            self.assertIn(item,MAIN)

    def test_wifi_web_and_dhcp_are_not_compiled_or_referenced(self):
        self.assertNotIn("web_server",MAIN)
        self.assertNotIn("cyw43_arch_enable_ap_mode",MAIN)
        self.assertNotIn("lwip",CMAKE.lower())
        self.assertIn("pico_cyw43_arch_none",CMAKE)
        self.assertNotIn("pico_cyw43_arch_lwip",CMAKE)
        for name in ("web_server.c","web_server.h","dhcpserver.c","dhcpserver.h","lwipopts.h"):
            self.assertFalse((ROOT/"firmware"/name).exists(),name)

    def test_no_automatic_keystrokes_or_shell_execution(self):
        for item in ("example.com","demo_sequence","start_demo_if_ready","system(","popen("):
            self.assertNotIn(item,MAIN)

    def test_disconnect_resets_and_restarts_advertising(self):
        self.assertIn("HCI_EVENT_DISCONNECTION_COMPLETE",MAIN)
        self.assertIn("clear_input_queue();",MAIN)
        self.assertIn("start_advertising();",MAIN)


if __name__ == "__main__":
    unittest.main()
