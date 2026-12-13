from pathlib import Path
import unittest
import re

ROOT = Path(__file__).resolve().parents[1]
MAIN = (ROOT / "firmware" / "main.c").read_text()
GATT = (ROOT / "firmware" / "pico_w_ble_hid.gatt").read_text()
CMAKE = (ROOT / "firmware" / "CMakeLists.txt").read_text()
WEB = (ROOT / "firmware" / "web_server.c").read_text()
DHCP = (ROOT / "firmware" / "dhcpserver.c").read_text()
LWIPOPTS = (ROOT / "firmware" / "lwipopts.h").read_text()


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

    def test_hid_subscription_reads_cccd_after_report_id(self):
        handler = MAIN.split("static void hids_packet_handler", 1)[1].split(
            "static void hci_packet_handler", 1
        )[0]
        event = handler.split("case HIDS_SUBEVENT_INPUT_REPORT_ENABLE:", 1)[1].split(
            "case HIDS_SUBEVENT_BOOT_KEYBOARD_INPUT_REPORT_ENABLE:", 1
        )[0]
        self.assertIn("if (size < 7)", event)
        self.assertIn("uint8_t report_id = packet[5];", event)
        self.assertIn("uint8_t notifications = packet[6];", event)
        self.assertIn("report_id == 1 && notifications != 0", event)
        self.assertNotIn("hids_subevent_input_report_enable_get_enable(packet)", event)

    def test_usb_is_cdc_only_and_never_usb_hid(self):
        self.assertIn("pico_enable_stdio_usb(pico_w_ble_hid 1)", CMAKE)
        self.assertIn("pico_enable_stdio_uart(pico_w_ble_hid 0)", CMAKE)
        self.assertIn("stdio_getchar_timeout_us", MAIN)
        self.assertNotIn("tud_hid", MAIN)
        self.assertNotIn("tinyusb_device", MAIN)

    def test_serial_commands_are_bounded_and_allowlisted(self):
        self.assertIn("SERIAL_LINE_MAX", MAIN)
        self.assertIn("KEY_QUEUE_CAPACITY", MAIN)
        self.assertIn('strncmp(line, "TEXT ", 5)', MAIN)
        self.assertIn('strncmp(line, "KEY ", 4)', MAIN)
        self.assertIn('strcmp(line, "STATUS")', MAIN)
        self.assertIn("map_named_key", MAIN)
        self.assertIn("map_utf8_character", MAIN)
        self.assertIn("Turkish Q", MAIN)
        self.assertIn("MOD_RIGHT_ALT", MAIN)
        self.assertIn("case 0x60", MAIN)
        self.assertIn("#define SERIAL_LINE_MAX 192", MAIN)

    def test_turkish_q_characters_use_expected_hid_usages(self):
        mapper = MAIN.split("static bool map_utf8_character", 1)[1].split(
            "static bool map_named_key", 1
        )[0]
        expected = {
            "00e7": ("0x37", ""),
            "00c7": ("0x37", "MOD_LEFT_SHIFT"),
            "011f": ("0x2f", ""),
            "011e": ("0x2f", "MOD_LEFT_SHIFT"),
            "0131": ("0x0c", ""),
            "0130": ("0x34", "MOD_LEFT_SHIFT"),
            "00f6": ("0x36", ""),
            "00d6": ("0x36", "MOD_LEFT_SHIFT"),
            "015f": ("0x33", ""),
            "015e": ("0x33", "MOD_LEFT_SHIFT"),
            "00fc": ("0x30", ""),
            "00dc": ("0x30", "MOD_LEFT_SHIFT"),
        }
        for codepoint, (usage, modifier) in expected.items():
            with self.subTest(codepoint=codepoint):
                pattern = (
                    rf"case 0x{codepoint}: out->"
                    + (rf"modifier = {modifier}; out->" if modifier else "")
                    + rf"keycode = {usage}; return true;"
                )
                self.assertRegex(mapper, pattern)

        ascii_mapper = MAIN.split("static bool map_ascii", 1)[1].split(
            "static bool map_utf8_character", 1
        )[0]
        self.assertIn("ch == 'i' ? 0x34", ascii_mapper)
        self.assertIn("ch == 'I' ? 0x0c", ascii_mapper)

    def test_web_command_result_is_reported_after_firmware_processing(self):
        self.assertIn("web_command_waiting_for_drain = true", MAIN)
        self.assertIn("queue_count == 0 && tx_state == TX_IDLE", MAIN)
        self.assertIn("web_server_command_complete(true)", MAIN)
        self.assertIn("web_server_command_complete(false)", MAIN)
        self.assertIn("command_processing", WEB)
        self.assertIn("command_done", WEB)
        self.assertIn('\\"id\\":%lu', WEB)
        self.assertIn("s.id===accepted.id&&s.done", WEB)
        self.assertIn("hedefte yazılması ayrıca doğrulanmalıdır.", WEB)

    def test_hid_reports_are_checked_and_retried_before_queue_drain(self):
        sender = MAIN.split("static bool send_keyboard_report", 1)[1].split(
            "static void service_timer_handler", 1
        )[0]
        self.assertIn("return status == ERROR_CODE_SUCCESS", sender)
        self.assertIn("request_hid_send_now", MAIN)
        self.assertIn("record_tx_failure", MAIN)
        request = MAIN.split("static bool request_hid_send_now", 1)[1].split(
            "static bool append_strokes", 1
        )[0]
        self.assertLess(
            request.index("tx_state = pending_state"),
            request.index("hids_device_request_can_send_now_event")
        )
        self.assertIn("status == ERROR_CODE_COMMAND_DISALLOWED", request)
        self.assertIn("keep the pending TX state", request)
        self.assertIn("if (send_keyboard_report(key.modifier, key.keycode))", MAIN)
        self.assertIn("if (send_keyboard_report(0, 0))", MAIN)
        self.assertIn("if (++tx_failures >= 3)", MAIN)
        self.assertIn("if (!tx_failed)", MAIN)
        self.assertIn("web_server_command_complete(false)", MAIN)

    def test_lwip_callbacks_only_read_a_run_loop_owned_hid_snapshot(self):
        self.assertIn("static volatile bool hid_ready_snapshot", WEB)
        self.assertNotIn("firmware_hid_ready()", WEB)
        self.assertIn("web_server_set_hid_ready(bool ready)", WEB)
        self.assertIn("web_server_set_hid_ready(hid_ready())", MAIN)
        self.assertIn("void web_server_set_hid_ready(bool ready);", (ROOT / "firmware" / "web_server.h").read_text())
        self.assertIn("if (!hid_ready())", MAIN)

    def test_web_panel_serializes_all_http_requests(self):
        page = WEB.split("static const char page[]", 1)[1].split(
            "typedef struct", 1
        )[0]
        self.assertIn("let requestQueue=Promise.resolve()", page)
        self.assertIn("function serializedFetch(url,options)", page)
        self.assertIn("return serializedFetch('/api'", page)
        self.assertIn("serializedFetch('/status'", page)
        self.assertLess(page.index("if(!r.ok){const detail=await r.text()"), page.index("const accepted=await r.json()"))
        self.assertNotIn("return fetch('/api'", page)
        self.assertNotIn("await fetch('/status'", page)

    def test_web_panel_accepts_the_same_turkish_q_alphabet(self):
        page = WEB.split("static const char page[]", 1)[1].split(
            "typedef struct", 1
        )[0]
        self.assertIn("çğıİöşüÇĞIÖŞÜ", page)
        self.assertNotIn("WEB_PASSWORD", WEB)

    def test_no_automatic_keystrokes_or_shell_execution(self):
        self.assertNotIn("example.com", MAIN)
        self.assertNotIn("demo_sequence", MAIN)
        self.assertNotIn("start_demo_if_ready", MAIN)
        self.assertNotIn("system(", MAIN)
        self.assertNotIn("popen(", MAIN)

    def test_wifi_panel_uses_wpa2_without_second_password(self):
        self.assertIn('AP_SSID "PicoW-BLE-HID"', WEB)
        self.assertIn('AP_PASSWORD "pico-w-setup"', WEB)
        self.assertNotIn("WEB_PASSWORD", WEB)
        self.assertNotIn("x-pico-auth", WEB)
        self.assertNotIn("auth_failures", WEB)
        self.assertIn('header_value_equals(request, headers_end, "x-pico-request", "1")', WEB)
        self.assertIn("X-Pico-Request", WEB)
        self.assertIn("parse_content_length", WEB)
        self.assertIn("header_is_present", WEB)
        self.assertIn("header_is_form_encoded", WEB)
        self.assertIn("charset", WEB)
        self.assertIn("received_len", WEB)
        self.assertIn("supported_key_name", WEB)
        self.assertIn("critical_section_enter_blocking", WEB)
        self.assertIn("tcp_accepted(http_listener)", WEB)
        self.assertIn("#define TCP_LISTEN_BACKLOG", LWIPOPTS)
        self.assertIn("cyw43_arch_enable_ap_mode", WEB)
        self.assertIn("dhcp_server_init", WEB)
        self.assertIn("tcp_new_ip_type", WEB)
        self.assertIn("web_server_take_command", MAIN)
        self.assertIn("pico_cyw43_arch_lwip_threadsafe_background", CMAKE)
        self.assertIn("DHCPREQUEST", DHCP)
        self.assertIn("#define NO_SYS", LWIPOPTS)
        self.assertIn("#define MEM_LIBC_MALLOC", LWIPOPTS)
        self.assertIn("#define MEM_SIZE                    16000", LWIPOPTS)

    def test_disconnect_resets_and_restarts_advertising(self):
        self.assertIn("HCI_EVENT_DISCONNECTION_COMPLETE", MAIN)
        self.assertIn("clear_input_queue();", MAIN)
        self.assertIn("start_advertising();", MAIN)


    def test_dhcp_lease_lifecycle_is_bounded(self):
        self.assertIn("OFFER_LEASE_TIME_S", DHCP)
        self.assertIn("DECLINE_HOLD_TIME_S", DHCP)
        self.assertIn("existing_discover_lease", DHCP)
        self.assertIn("DHCPDECLINE", DHCP)
        self.assertIn("DHCPRELEASE", DHCP)
        self.assertIn("msg.ciaddr", DHCP)
        self.assertIn("mac_is_declined", DHCP)
        self.assertIn("previous_lease", DHCP)

    def test_http_rejects_ambiguous_or_unbounded_requests(self):
        self.assertIn("parse_content_length", WEB)
        self.assertIn("HTTP_BODY_MAX", WEB)
        self.assertIn("transfer-encoding", WEB)
        self.assertIn("content_length != length - header_length", WEB)
        self.assertIn("#define HTTP_BODY_MAX 600", WEB)
        self.assertIn("value[192]", WEB)


if __name__ == "__main__":
    unittest.main()
