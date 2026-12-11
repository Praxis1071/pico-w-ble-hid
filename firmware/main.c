/*
 * Pico W BLE HID Keyboard
 * Copyright (c) 2026 Praxis1071
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * BLE HOGP keyboard for Raspberry Pi Pico W (RP2040/CYW43439).
 * Uses Raspberry Pi Pico SDK + BTstack, including flash-backed bonding.
 *
 * Keyboard reports are user-triggered through USB CDC or the local Wi-Fi panel.
 * USB HID is not implemented; both control paths share the BLE HID queue.
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "btstack.h"
#include "ble/gatt-service/hids_device.h"
#include "ble/gatt-service/battery_service_server.h"
#include "ble/gatt-service/device_information_service_server.h"
#include "pico_w_ble_hid.h"
#include "web_server.h"

#define DEVICE_NAME "PicoW BLE Keyboard"
#define ADV_INTERVAL_MIN 0x0030
#define ADV_INTERVAL_MAX 0x0060
#define KEY_HOLD_TICKS 3
#define SERIAL_LINE_MAX 192
#define KEY_QUEUE_CAPACITY 96
#define MOD_LEFT_SHIFT 0x02
#define MOD_LEFT_CTRL 0x01
#define MOD_RIGHT_ALT 0x40

static const uint8_t hid_keyboard_report_descriptor[] = {
    0x05, 0x01,       // Usage Page (Generic Desktop)
    0x09, 0x06,       // Usage (Keyboard)
    0xa1, 0x01,       // Collection (Application)
    0x85, 0x01,       // Report ID (1)
    0x05, 0x07,       // Usage Page (Keyboard/Keypad)
    0x19, 0xe0,       // Usage Minimum (Left Control)
    0x29, 0xe7,       // Usage Maximum (Right GUI)
    0x15, 0x00,       // Logical Minimum (0)
    0x25, 0x01,       // Logical Maximum (1)
    0x75, 0x01,       // Report Size (1)
    0x95, 0x08,       // Report Count (8)
    0x81, 0x02,       // Input (Data, Variable, Absolute): modifiers
    0x95, 0x01,       // Report Count (1)
    0x75, 0x08,       // Report Size (8)
    0x81, 0x01,       // Input (Constant): reserved byte
    0x95, 0x05,       // Report Count (5)
    0x75, 0x01,       // Report Size (1)
    0x05, 0x08,       // Usage Page (LEDs)
    0x19, 0x01,       // Usage Minimum (Num Lock)
    0x29, 0x05,       // Usage Maximum (Kana)
    0x91, 0x02,       // Output (Data, Variable, Absolute)
    0x95, 0x01,
    0x75, 0x03,
    0x91, 0x01,       // Output (Constant): LED padding
    0x95, 0x06,       // Report Count (6)
    0x75, 0x08,       // Report Size (8)
    0x15, 0x00,
    0x25, 0x65,
    0x05, 0x07,
    0x19, 0x00,
    0x29, 0x65,
    0x81, 0x00,       // Input (Data, Array): six keycodes
    0xc0
};


typedef struct {
    uint8_t modifier;
    uint8_t keycode;
} key_stroke_t;

typedef enum {
    TX_IDLE = 0,
    TX_PRESS_PENDING,
    TX_WAIT_RELEASE,
    TX_RELEASE_PENDING
} tx_state_t;

static btstack_packet_callback_registration_t hci_event_registration;
static btstack_packet_callback_registration_t sm_event_registration;
static btstack_timer_source_t service_timer;
static hci_con_handle_t connection_handle = HCI_CON_HANDLE_INVALID;
static bool link_encrypted = false;
static bool input_report_enabled = false;
static bool report_notifications_enabled = false;
static bool boot_notifications_enabled = false;
static uint8_t protocol_mode = 1;
static tx_state_t tx_state = TX_IDLE;
static uint8_t hold_ticks = 0;

static key_stroke_t key_queue[KEY_QUEUE_CAPACITY];
static uint8_t queue_head = 0;
static uint8_t queue_count = 0;
static char serial_line[SERIAL_LINE_MAX];
static uint8_t serial_line_length = 0;
static bool serial_line_overflow = false;

static const uint8_t advertising_data[] = {
    0x02, BLUETOOTH_DATA_TYPE_FLAGS, 0x06,
    0x13, BLUETOOTH_DATA_TYPE_COMPLETE_LOCAL_NAME,
    'P','i','c','o','W',' ','B','L','E',' ',
    'K','e','y','b','o','a','r','d',
    0x03, BLUETOOTH_DATA_TYPE_COMPLETE_LIST_OF_16_BIT_SERVICE_CLASS_UUIDS,
    0x12, 0x18,
    0x03, BLUETOOTH_DATA_TYPE_APPEARANCE, 0xC1, 0x03
};


static bool hid_ready(void) {
    return connection_handle != HCI_CON_HANDLE_INVALID &&
           link_encrypted && input_report_enabled;
}

static void clear_input_queue(void) {
    queue_head = 0;
    queue_count = 0;
    tx_state = TX_IDLE;
    hold_ticks = 0;
}

static bool append_strokes(const key_stroke_t *strokes, size_t count) {
    if (!hid_ready() || count == 0 || count > KEY_QUEUE_CAPACITY - queue_count) {
        return false;
    }
    for (size_t i = 0; i < count; i++) {
        uint8_t tail = (uint8_t)((queue_head + queue_count) % KEY_QUEUE_CAPACITY);
        key_queue[tail] = strokes[i];
        queue_count++;
    }
    return true;
}

static bool map_ascii(char ch, key_stroke_t *out) {
    out->modifier = 0;
    /* Turkish Q layout: HID usages identify physical key positions. */
    if (ch >= 'a' && ch <= 'z') {
        out->keycode = ch == 'i' ? 0x34 : (uint8_t)(0x04 + ch - 'a');
        return true;
    }
    if (ch >= 'A' && ch <= 'Z') {
        out->modifier = MOD_LEFT_SHIFT;
        out->keycode = ch == 'I' ? 0x0c : (uint8_t)(0x04 + ch - 'A');
        return true;
    }
    switch (ch) {
        case ' ': out->keycode = 0x2c; return true;
        case '1': out->keycode = 0x1e; return true;
        case '2': out->keycode = 0x1f; return true;
        case '3': out->keycode = 0x20; return true;
        case '4': out->keycode = 0x21; return true;
        case '5': out->keycode = 0x22; return true;
        case '6': out->keycode = 0x23; return true;
        case '7': out->keycode = 0x24; return true;
        case '8': out->keycode = 0x25; return true;
        case '9': out->keycode = 0x26; return true;
        case '0': out->keycode = 0x27; return true;
        case '!': out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x1e; return true;
        case '\'': out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x1f; return true;
        case '^': out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x20; return true;
        case '+': out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x21; return true;
        case '%': out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x22; return true;
        case '&': out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x23; return true;
        case '/': out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x24; return true;
        case '(': out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x25; return true;
        case ')': out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x26; return true;
        case '=': out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x27; return true;
        case '*': out->keycode = 0x2d; return true;
        case '?': out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x2d; return true;
        case '-': out->keycode = 0x2e; return true;
        case '_': out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x2e; return true;
        case '"': out->keycode = 0x35; return true;
        case '#': out->modifier = MOD_RIGHT_ALT; out->keycode = 0x20; return true;
        case '
        case ',': out->keycode = 0x31; return true;
        case ';': out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x31; return true;
        case '.': out->keycode = 0x38; return true;
        case ':': out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x38; return true;
        case '<': out->keycode = 0x64; return true;
        case '>': out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x64; return true;
        default: return false;
    }
}

static bool map_utf8_character(const uint8_t *text, size_t remaining,
                               size_t *consumed, key_stroke_t *out) {
    if (!text || !consumed || !out || remaining == 0) return false;
    *consumed = 1;
    if (text[0] < 0x80) return map_ascii((char)text[0], out);
    if (remaining < 2 || (text[0] & 0xe0) != 0xc0 ||
        (text[1] & 0xc0) != 0x80) return false;
    uint16_t cp = (uint16_t)(((text[0] & 0x1f) << 6) | (text[1] & 0x3f));
    if (cp < 0x80) return false;
    *consumed = 2;
    out->modifier = 0;
    switch (cp) {
        case 0x00e7: out->keycode = 0x37; return true; /* ç */
        case 0x00c7: out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x37; return true; /* Ç */
        case 0x011f: out->keycode = 0x2f; return true; /* ğ */
        case 0x011e: out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x2f; return true; /* Ğ */
        case 0x0131: out->keycode = 0x0c; return true; /* ı */
        case 0x0130: out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x34; return true; /* İ */
        case 0x00f6: out->keycode = 0x36; return true; /* ö */
        case 0x00d6: out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x36; return true; /* Ö */
        case 0x015f: out->keycode = 0x33; return true; /* ş */
        case 0x015e: out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x33; return true; /* Ş */
        case 0x00fc: out->keycode = 0x30; return true; /* ü */
        case 0x00dc: out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x30; return true; /* Ü */
        default: return false;
    }
}

static bool map_named_key(const char *name, key_stroke_t *out) {
    out->modifier = 0;
    if (strcmp(name, "ENTER") == 0) out->keycode = 0x28;
    else if (strcmp(name, "ESC") == 0) out->keycode = 0x29;
    else if (strcmp(name, "BACKSPACE") == 0) out->keycode = 0x2a;
    else if (strcmp(name, "TAB") == 0) out->keycode = 0x2b;
    else if (strcmp(name, "SPACE") == 0) out->keycode = 0x2c;
    else if (strcmp(name, "UP") == 0) out->keycode = 0x52;
    else if (strcmp(name, "DOWN") == 0) out->keycode = 0x51;
    else if (strcmp(name, "LEFT") == 0) out->keycode = 0x50;
    else if (strcmp(name, "RIGHT") == 0) out->keycode = 0x4f;
    else if (strcmp(name, "CTRL+L") == 0) {
        out->modifier = MOD_LEFT_CTRL; out->keycode = 0x0f;
    } else return false;
    return true;
}

static bool process_serial_command(char *line) {
    key_stroke_t staged[KEY_QUEUE_CAPACITY];
    size_t count = 0;

    if (strcmp(line, "STATUS") == 0) {
        printf("[STATUS] BLE=%s queue=%u\n", hid_ready() ? "ready" : "not-ready", queue_count);
        return true;
    }
    if (strncmp(line, "TEXT ", 5) == 0) {
        const uint8_t *text = (const uint8_t *)(line + 5);
        size_t byte_len = strlen((const char *)text);
        size_t offset = 0;
        size_t characters = 0;
        if (byte_len == 0 || byte_len > 180) {
            printf("[ERR] TEXT length must be 1..90 characters\n");
            return false;
        }
        while (offset < byte_len) {
            size_t consumed = 0;
            if (characters >= 90 ||
                !map_utf8_character(text + offset, byte_len - offset,
                                    &consumed, &staged[count])) {
                printf("[ERR] Unsupported or invalid character at position %u; use Turkish Q text\n",
                       (unsigned)(characters + 1));
                return false;
            }
            offset += consumed;
            characters++;
            count++;
        }
    } else if (strncmp(line, "KEY ", 4) == 0) {
        if (!map_named_key(line + 4, &staged[0])) {
            printf("[ERR] Unknown key name\n");
            return false;
        }
        count = 1;
    } else {
        printf("[ERR] Use TEXT <ASCII>, KEY <name>, or STATUS\n");
        return false;
    }

    if (!hid_ready()) {
        printf("[ERR] BLE HID is not connected, encrypted, and subscribed\n");
        return false;
    }
    if (!append_strokes(staged, count)) {
        printf("[ERR] Queue full; retry with a shorter command\n");
        return false;
    }
    printf("[OK] queued %u key(s)\n", (unsigned)count);
    return true;
}

static void serial_receive_char(int ch) {
    if (ch < 0) return;
    if (ch == '\r') return;
    if (ch == '\n') {
        if (serial_line_overflow) {
            printf("[ERR] Command too long\n");
        } else if (serial_line_length > 0) {
            serial_line[serial_line_length] = '\0';
            process_serial_command(serial_line);
        }
        serial_line_length = 0;
        serial_line_overflow = false;
        return;
    }
    if (serial_line_length < SERIAL_LINE_MAX - 1) {
        serial_line[serial_line_length++] = (char)ch;
    } else {
        serial_line_overflow = true;
    }
}

static void send_keyboard_report(uint8_t modifier, uint8_t keycode) {
    const uint8_t report[8] = { modifier, 0, keycode, 0, 0, 0, 0, 0 };
    if (protocol_mode == 0) {
        hids_device_send_boot_keyboard_input_report(connection_handle, report, sizeof(report));
    } else {
        hids_device_send_input_report(connection_handle, report, sizeof(report));
    }
}

bool firmware_hid_ready(void) {
    return hid_ready();
}

static void service_timer_handler(btstack_timer_source_t *timer) {
    (void)timer;
    for (unsigned i = 0; i < 32; i++) {
        int ch = stdio_getchar_timeout_us(0);
        if (ch == PICO_ERROR_TIMEOUT) break;
        serial_receive_char(ch);
    }

    char web_command[SERIAL_LINE_MAX];
    if (web_server_take_command(web_command, sizeof(web_command))) {
        process_serial_command(web_command);
    }

    if (!hid_ready()) {
        clear_input_queue();
    } else if (tx_state == TX_WAIT_RELEASE) {
        if (hold_ticks > 0) hold_ticks--;
        if (hold_ticks == 0) {
            tx_state = TX_RELEASE_PENDING;
            hids_device_request_can_send_now_event(connection_handle);
        }
    } else if (tx_state == TX_IDLE && queue_count > 0) {
        tx_state = TX_PRESS_PENDING;
        hids_device_request_can_send_now_event(connection_handle);
    }

    btstack_run_loop_set_timer(&service_timer, 10);
    btstack_run_loop_add_timer(&service_timer);
}

static void start_advertising(void) {
    bd_addr_t null_address = {0, 0, 0, 0, 0, 0};
    gap_advertisements_set_params(ADV_INTERVAL_MIN, ADV_INTERVAL_MAX, 0, 0,
                                  null_address, 0x07, 0x00);
    gap_advertisements_set_data(sizeof(advertising_data), (uint8_t *)advertising_data);
    gap_advertisements_enable(1);
    printf("[BLE] Advertising as %s\n", DEVICE_NAME);
}

static void hids_packet_handler(uint8_t packet_type, uint16_t channel,
                                uint8_t *packet, uint16_t size) {
    (void)channel;
    (void)size;
    if (packet_type != HCI_EVENT_PACKET ||
        hci_event_packet_get_type(packet) != HCI_EVENT_HIDS_META) return;

    switch (hci_event_hids_meta_get_subevent_code(packet)) {
        case HIDS_SUBEVENT_INPUT_REPORT_ENABLE:
            connection_handle = hids_subevent_input_report_enable_get_con_handle(packet);
            report_notifications_enabled =
                hids_subevent_input_report_enable_get_enable(packet) != 0;
            input_report_enabled = protocol_mode ? report_notifications_enabled :
                                                   boot_notifications_enabled;
            if (!input_report_enabled) clear_input_queue();
            printf("[HID] Report notifications %s\n",
                   report_notifications_enabled ? "enabled" : "disabled");
            break;

        case HIDS_SUBEVENT_BOOT_KEYBOARD_INPUT_REPORT_ENABLE:
            connection_handle = hids_subevent_boot_keyboard_input_report_enable_get_con_handle(packet);
            boot_notifications_enabled =
                hids_subevent_boot_keyboard_input_report_enable_get_enable(packet) != 0;
            input_report_enabled = protocol_mode ? report_notifications_enabled :
                                                   boot_notifications_enabled;
            if (!input_report_enabled) clear_input_queue();
            printf("[HID] Boot notifications %s\n",
                   boot_notifications_enabled ? "enabled" : "disabled");
            break;

        case HIDS_SUBEVENT_PROTOCOL_MODE:
            protocol_mode = hids_subevent_protocol_mode_get_protocol_mode(packet);
            input_report_enabled = protocol_mode ? report_notifications_enabled :
                                                   boot_notifications_enabled;
            break;

        case HIDS_SUBEVENT_CAN_SEND_NOW:
            if (!hid_ready()) {
                clear_input_queue();
                break;
            }
            if (tx_state == TX_PRESS_PENDING && queue_count > 0) {
                key_stroke_t key = key_queue[queue_head];
                send_keyboard_report(key.modifier, key.keycode);
                tx_state = TX_WAIT_RELEASE;
                hold_ticks = KEY_HOLD_TICKS;
            } else if (tx_state == TX_RELEASE_PENDING && queue_count > 0) {
                send_keyboard_report(0, 0);
                queue_head = (uint8_t)((queue_head + 1) % KEY_QUEUE_CAPACITY);
                queue_count--;
                tx_state = TX_IDLE;
            }
            break;

        default:
            break;
    }
}

static void hci_packet_handler(uint8_t packet_type, uint16_t channel,
                               uint8_t *packet, uint16_t size) {
    (void)channel;
    (void)size;
    if (packet_type != HCI_EVENT_PACKET) return;

    switch (hci_event_packet_get_type(packet)) {
        case BTSTACK_EVENT_STATE:
            if (btstack_event_state_get_state(packet) == HCI_STATE_WORKING)
                start_advertising();
            break;

        case HCI_EVENT_LE_META:
            if (hci_event_le_meta_get_subevent_code(packet) ==
                    HCI_SUBEVENT_LE_CONNECTION_COMPLETE ||
                hci_event_le_meta_get_subevent_code(packet) ==
                    HCI_SUBEVENT_LE_ENHANCED_CONNECTION_COMPLETE_V1) {
                if (packet[3] == ERROR_CODE_SUCCESS) {
                    connection_handle = little_endian_read_16(packet, 4);
                    link_encrypted = false;
                    input_report_enabled = false;
                    report_notifications_enabled = false;
                    boot_notifications_enabled = false;
                    protocol_mode = 1;
                    clear_input_queue();
                    printf("[BLE] Connected; pairing/encryption requested\n");
                    sm_request_pairing(connection_handle);
                } else start_advertising();
            }
            break;

        case HCI_EVENT_ENCRYPTION_CHANGE:
        case HCI_EVENT_ENCRYPTION_CHANGE_V2:
            if (hci_event_encryption_change_get_status(packet) == ERROR_CODE_SUCCESS &&
                hci_event_encryption_change_get_connection_handle(packet) == connection_handle) {
                link_encrypted =
                    hci_event_encryption_change_get_encryption_enabled(packet) != 0;
                printf("[BLE] Encryption %s\n", link_encrypted ? "enabled" : "disabled");
                if (!link_encrypted) clear_input_queue();
            }
            break;

        case HCI_EVENT_DISCONNECTION_COMPLETE:
            if (little_endian_read_16(packet, 3) == connection_handle) {
                connection_handle = HCI_CON_HANDLE_INVALID;
                link_encrypted = false;
                input_report_enabled = false;
                report_notifications_enabled = false;
                boot_notifications_enabled = false;
                clear_input_queue();
                printf("[BLE] Disconnected; advertising again\n");
                start_advertising();
            }
            break;

        default:
            break;
    }
}

static void sm_packet_handler(uint8_t packet_type, uint16_t channel,
                              uint8_t *packet, uint16_t size) {
    (void)channel;
    (void)size;
    if (packet_type != HCI_EVENT_PACKET) return;

    switch (hci_event_packet_get_type(packet)) {
        case SM_EVENT_JUST_WORKS_REQUEST:
            sm_just_works_confirm(sm_event_just_works_request_get_handle(packet));
            printf("[BLE] Approve pairing on the host device\n");
            break;
        case SM_EVENT_PAIRING_COMPLETE:
            printf("[BLE] Pairing complete, status=0x%02x\n",
                   sm_event_pairing_complete_get_status(packet));
            break;
        default:
            break;
    }
}

static void setup_ble(void) {
    l2cap_init();

    sm_init();
    sm_set_io_capabilities(IO_CAPABILITY_NO_INPUT_NO_OUTPUT);
    sm_set_authentication_requirements(
        SM_AUTHREQ_SECURE_CONNECTION | SM_AUTHREQ_BONDING
    );
    sm_set_encryption_key_size_range(16, 16);

    att_server_init(profile_data, NULL, NULL);
    battery_service_server_init(100);
    device_information_service_server_init();
    hids_device_init(0, hid_keyboard_report_descriptor,
                     sizeof(hid_keyboard_report_descriptor));

    hci_event_registration.callback = &hci_packet_handler;
    hci_add_event_handler(&hci_event_registration);

    sm_event_registration.callback = &sm_packet_handler;
    sm_add_event_handler(&sm_event_registration);

    hids_device_register_packet_handler(&hids_packet_handler);

    hci_power_control(HCI_POWER_ON);
}


int main(void) {
    stdio_init_all();

    if (cyw43_arch_init() != 0) {
        panic("CYW43/BTstack initialization failed");
    }

    printf("\nPico W BLE HID Keyboard ready\n");
    printf("USB interface: Serial CDC only (no USB HID)\n");
    printf("Commands: TEXT <text>, KEY <name>, STATUS (Turkish Q layout)\n");
    printf("Example: TEXT Merhaba dunya\n");
    printf("Keys: ENTER, TAB, ESC, BACKSPACE, SPACE, UP, DOWN, LEFT, RIGHT, CTRL+L\n");
    printf("Use Turkish Q layout on the target; keystrokes require encrypted BLE and HID subscription.\n");

    if (!web_server_init()) {
        panic("Wi-Fi AP / HTTP server initialization failed");
    }

    setup_ble();
    btstack_run_loop_set_timer_handler(&service_timer, service_timer_handler);
    btstack_run_loop_set_timer(&service_timer, 10);
    btstack_run_loop_add_timer(&service_timer);

    btstack_run_loop_execute();
    cyw43_arch_deinit();
    return 0;
}
: out->modifier = MOD_RIGHT_ALT; out->keycode = 0x21; return true;
        case '@': out->modifier = MOD_RIGHT_ALT; out->keycode = 0x14; return true;
        case '[': out->modifier = MOD_RIGHT_ALT; out->keycode = 0x25; return true;
        case '\\': out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x35; return true;
        case ']': out->modifier = MOD_RIGHT_ALT; out->keycode = 0x26; return true;
        case 0x60: out->modifier = MOD_RIGHT_ALT; out->keycode = 0x31; return true;
        case '{': out->modifier = MOD_RIGHT_ALT; out->keycode = 0x24; return true;
        case '|': out->modifier = MOD_RIGHT_ALT; out->keycode = 0x2e; return true;
        case '}': out->modifier = MOD_RIGHT_ALT; out->keycode = 0x27; return true;
        case '~': out->modifier = MOD_RIGHT_ALT; out->keycode = 0x30; return true;
        case ',': out->keycode = 0x31; return true;
        case ';': out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x31; return true;
        case '.': out->keycode = 0x38; return true;
        case ':': out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x38; return true;
        case '<': out->keycode = 0x64; return true;
        case '>': out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x64; return true;
        default: return false;
    }
}

static bool map_utf8_character(const uint8_t *text, size_t remaining,
                               size_t *consumed, key_stroke_t *out) {
    if (!text || !consumed || !out || remaining == 0) return false;
    *consumed = 1;
    if (text[0] < 0x80) return map_ascii((char)text[0], out);
    if (remaining < 2 || (text[0] & 0xe0) != 0xc0 ||
        (text[1] & 0xc0) != 0x80) return false;
    uint16_t cp = (uint16_t)(((text[0] & 0x1f) << 6) | (text[1] & 0x3f));
    if (cp < 0x80) return false;
    *consumed = 2;
    out->modifier = 0;
    switch (cp) {
        case 0x00e7: out->keycode = 0x37; return true; /* ç */
        case 0x00c7: out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x37; return true; /* Ç */
        case 0x011f: out->keycode = 0x2f; return true; /* ğ */
        case 0x011e: out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x2f; return true; /* Ğ */
        case 0x0131: out->keycode = 0x0c; return true; /* ı */
        case 0x0130: out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x34; return true; /* İ */
        case 0x00f6: out->keycode = 0x36; return true; /* ö */
        case 0x00d6: out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x36; return true; /* Ö */
        case 0x015f: out->keycode = 0x33; return true; /* ş */
        case 0x015e: out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x33; return true; /* Ş */
        case 0x00fc: out->keycode = 0x30; return true; /* ü */
        case 0x00dc: out->modifier = MOD_LEFT_SHIFT; out->keycode = 0x30; return true; /* Ü */
        default: return false;
    }
}

static bool map_named_key(const char *name, key_stroke_t *out) {
    out->modifier = 0;
    if (strcmp(name, "ENTER") == 0) out->keycode = 0x28;
    else if (strcmp(name, "ESC") == 0) out->keycode = 0x29;
    else if (strcmp(name, "BACKSPACE") == 0) out->keycode = 0x2a;
    else if (strcmp(name, "TAB") == 0) out->keycode = 0x2b;
    else if (strcmp(name, "SPACE") == 0) out->keycode = 0x2c;
    else if (strcmp(name, "UP") == 0) out->keycode = 0x52;
    else if (strcmp(name, "DOWN") == 0) out->keycode = 0x51;
    else if (strcmp(name, "LEFT") == 0) out->keycode = 0x50;
    else if (strcmp(name, "RIGHT") == 0) out->keycode = 0x4f;
    else if (strcmp(name, "CTRL+L") == 0) {
        out->modifier = MOD_LEFT_CTRL; out->keycode = 0x0f;
    } else return false;
    return true;
}

static bool process_serial_command(char *line) {
    key_stroke_t staged[KEY_QUEUE_CAPACITY];
    size_t count = 0;

    if (strcmp(line, "STATUS") == 0) {
        printf("[STATUS] BLE=%s queue=%u\n", hid_ready() ? "ready" : "not-ready", queue_count);
        return true;
    }
    if (strncmp(line, "TEXT ", 5) == 0) {
        const uint8_t *text = (const uint8_t *)(line + 5);
        size_t byte_len = strlen((const char *)text);
        size_t offset = 0;
        size_t characters = 0;
        if (byte_len == 0 || byte_len > 180) {
            printf("[ERR] TEXT length must be 1..90 characters\n");
            return false;
        }
        while (offset < byte_len) {
            size_t consumed = 0;
            if (characters >= 90 ||
                !map_utf8_character(text + offset, byte_len - offset,
                                    &consumed, &staged[count])) {
                printf("[ERR] Unsupported or invalid character at position %u; use Turkish Q text\n",
                       (unsigned)(characters + 1));
                return false;
            }
            offset += consumed;
            characters++;
            count++;
        }
    } else if (strncmp(line, "KEY ", 4) == 0) {
        if (!map_named_key(line + 4, &staged[0])) {
            printf("[ERR] Unknown key name\n");
            return false;
        }
        count = 1;
    } else {
        printf("[ERR] Use TEXT <ASCII>, KEY <name>, or STATUS\n");
        return false;
    }

    if (!hid_ready()) {
        printf("[ERR] BLE HID is not connected, encrypted, and subscribed\n");
        return false;
    }
    if (!append_strokes(staged, count)) {
        printf("[ERR] Queue full; retry with a shorter command\n");
        return false;
    }
    printf("[OK] queued %u key(s)\n", (unsigned)count);
    return true;
}

static void serial_receive_char(int ch) {
    if (ch < 0) return;
    if (ch == '\r') return;
    if (ch == '\n') {
        if (serial_line_overflow) {
            printf("[ERR] Command too long\n");
        } else if (serial_line_length > 0) {
            serial_line[serial_line_length] = '\0';
            process_serial_command(serial_line);
        }
        serial_line_length = 0;
        serial_line_overflow = false;
        return;
    }
    if (serial_line_length < SERIAL_LINE_MAX - 1) {
        serial_line[serial_line_length++] = (char)ch;
    } else {
        serial_line_overflow = true;
    }
}

static void send_keyboard_report(uint8_t modifier, uint8_t keycode) {
    const uint8_t report[8] = { modifier, 0, keycode, 0, 0, 0, 0, 0 };
    if (protocol_mode == 0) {
        hids_device_send_boot_keyboard_input_report(connection_handle, report, sizeof(report));
    } else {
        hids_device_send_input_report(connection_handle, report, sizeof(report));
    }
}

bool firmware_hid_ready(void) {
    return hid_ready();
}

static void service_timer_handler(btstack_timer_source_t *timer) {
    (void)timer;
    for (unsigned i = 0; i < 32; i++) {
        int ch = stdio_getchar_timeout_us(0);
        if (ch == PICO_ERROR_TIMEOUT) break;
        serial_receive_char(ch);
    }

    char web_command[SERIAL_LINE_MAX];
    if (web_server_take_command(web_command, sizeof(web_command))) {
        process_serial_command(web_command);
    }

    if (!hid_ready()) {
        clear_input_queue();
    } else if (tx_state == TX_WAIT_RELEASE) {
        if (hold_ticks > 0) hold_ticks--;
        if (hold_ticks == 0) {
            tx_state = TX_RELEASE_PENDING;
            hids_device_request_can_send_now_event(connection_handle);
        }
    } else if (tx_state == TX_IDLE && queue_count > 0) {
        tx_state = TX_PRESS_PENDING;
        hids_device_request_can_send_now_event(connection_handle);
    }

    btstack_run_loop_set_timer(&service_timer, 10);
    btstack_run_loop_add_timer(&service_timer);
}

static void start_advertising(void) {
    bd_addr_t null_address = {0, 0, 0, 0, 0, 0};
    gap_advertisements_set_params(ADV_INTERVAL_MIN, ADV_INTERVAL_MAX, 0, 0,
                                  null_address, 0x07, 0x00);
    gap_advertisements_set_data(sizeof(advertising_data), (uint8_t *)advertising_data);
    gap_advertisements_enable(1);
    printf("[BLE] Advertising as %s\n", DEVICE_NAME);
}

static void hids_packet_handler(uint8_t packet_type, uint16_t channel,
                                uint8_t *packet, uint16_t size) {
    (void)channel;
    (void)size;
    if (packet_type != HCI_EVENT_PACKET ||
        hci_event_packet_get_type(packet) != HCI_EVENT_HIDS_META) return;

    switch (hci_event_hids_meta_get_subevent_code(packet)) {
        case HIDS_SUBEVENT_INPUT_REPORT_ENABLE:
            connection_handle = hids_subevent_input_report_enable_get_con_handle(packet);
            report_notifications_enabled =
                hids_subevent_input_report_enable_get_enable(packet) != 0;
            input_report_enabled = protocol_mode ? report_notifications_enabled :
                                                   boot_notifications_enabled;
            if (!input_report_enabled) clear_input_queue();
            printf("[HID] Report notifications %s\n",
                   report_notifications_enabled ? "enabled" : "disabled");
            break;

        case HIDS_SUBEVENT_BOOT_KEYBOARD_INPUT_REPORT_ENABLE:
            connection_handle = hids_subevent_boot_keyboard_input_report_enable_get_con_handle(packet);
            boot_notifications_enabled =
                hids_subevent_boot_keyboard_input_report_enable_get_enable(packet) != 0;
            input_report_enabled = protocol_mode ? report_notifications_enabled :
                                                   boot_notifications_enabled;
            if (!input_report_enabled) clear_input_queue();
            printf("[HID] Boot notifications %s\n",
                   boot_notifications_enabled ? "enabled" : "disabled");
            break;

        case HIDS_SUBEVENT_PROTOCOL_MODE:
            protocol_mode = hids_subevent_protocol_mode_get_protocol_mode(packet);
            input_report_enabled = protocol_mode ? report_notifications_enabled :
                                                   boot_notifications_enabled;
            break;

        case HIDS_SUBEVENT_CAN_SEND_NOW:
            if (!hid_ready()) {
                clear_input_queue();
                break;
            }
            if (tx_state == TX_PRESS_PENDING && queue_count > 0) {
                key_stroke_t key = key_queue[queue_head];
                send_keyboard_report(key.modifier, key.keycode);
                tx_state = TX_WAIT_RELEASE;
                hold_ticks = KEY_HOLD_TICKS;
            } else if (tx_state == TX_RELEASE_PENDING && queue_count > 0) {
                send_keyboard_report(0, 0);
                queue_head = (uint8_t)((queue_head + 1) % KEY_QUEUE_CAPACITY);
                queue_count--;
                tx_state = TX_IDLE;
            }
            break;

        default:
            break;
    }
}

static void hci_packet_handler(uint8_t packet_type, uint16_t channel,
                               uint8_t *packet, uint16_t size) {
    (void)channel;
    (void)size;
    if (packet_type != HCI_EVENT_PACKET) return;

    switch (hci_event_packet_get_type(packet)) {
        case BTSTACK_EVENT_STATE:
            if (btstack_event_state_get_state(packet) == HCI_STATE_WORKING)
                start_advertising();
            break;

        case HCI_EVENT_LE_META:
            if (hci_event_le_meta_get_subevent_code(packet) ==
                    HCI_SUBEVENT_LE_CONNECTION_COMPLETE ||
                hci_event_le_meta_get_subevent_code(packet) ==
                    HCI_SUBEVENT_LE_ENHANCED_CONNECTION_COMPLETE_V1) {
                if (packet[3] == ERROR_CODE_SUCCESS) {
                    connection_handle = little_endian_read_16(packet, 4);
                    link_encrypted = false;
                    input_report_enabled = false;
                    report_notifications_enabled = false;
                    boot_notifications_enabled = false;
                    protocol_mode = 1;
                    clear_input_queue();
                    printf("[BLE] Connected; pairing/encryption requested\n");
                    sm_request_pairing(connection_handle);
                } else start_advertising();
            }
            break;

        case HCI_EVENT_ENCRYPTION_CHANGE:
        case HCI_EVENT_ENCRYPTION_CHANGE_V2:
            if (hci_event_encryption_change_get_status(packet) == ERROR_CODE_SUCCESS &&
                hci_event_encryption_change_get_connection_handle(packet) == connection_handle) {
                link_encrypted =
                    hci_event_encryption_change_get_encryption_enabled(packet) != 0;
                printf("[BLE] Encryption %s\n", link_encrypted ? "enabled" : "disabled");
                if (!link_encrypted) clear_input_queue();
            }
            break;

        case HCI_EVENT_DISCONNECTION_COMPLETE:
            if (little_endian_read_16(packet, 3) == connection_handle) {
                connection_handle = HCI_CON_HANDLE_INVALID;
                link_encrypted = false;
                input_report_enabled = false;
                report_notifications_enabled = false;
                boot_notifications_enabled = false;
                clear_input_queue();
                printf("[BLE] Disconnected; advertising again\n");
                start_advertising();
            }
            break;

        default:
            break;
    }
}

static void sm_packet_handler(uint8_t packet_type, uint16_t channel,
                              uint8_t *packet, uint16_t size) {
    (void)channel;
    (void)size;
    if (packet_type != HCI_EVENT_PACKET) return;

    switch (hci_event_packet_get_type(packet)) {
        case SM_EVENT_JUST_WORKS_REQUEST:
            sm_just_works_confirm(sm_event_just_works_request_get_handle(packet));
            printf("[BLE] Approve pairing on the host device\n");
            break;
        case SM_EVENT_PAIRING_COMPLETE:
            printf("[BLE] Pairing complete, status=0x%02x\n",
                   sm_event_pairing_complete_get_status(packet));
            break;
        default:
            break;
    }
}

static void setup_ble(void) {
    l2cap_init();

    sm_init();
    sm_set_io_capabilities(IO_CAPABILITY_NO_INPUT_NO_OUTPUT);
    sm_set_authentication_requirements(
        SM_AUTHREQ_SECURE_CONNECTION | SM_AUTHREQ_BONDING
    );
    sm_set_encryption_key_size_range(16, 16);

    att_server_init(profile_data, NULL, NULL);
    battery_service_server_init(100);
    device_information_service_server_init();
    hids_device_init(0, hid_keyboard_report_descriptor,
                     sizeof(hid_keyboard_report_descriptor));

    hci_event_registration.callback = &hci_packet_handler;
    hci_add_event_handler(&hci_event_registration);

    sm_event_registration.callback = &sm_packet_handler;
    sm_add_event_handler(&sm_event_registration);

    hids_device_register_packet_handler(&hids_packet_handler);

    hci_power_control(HCI_POWER_ON);
}


int main(void) {
    stdio_init_all();

    if (cyw43_arch_init() != 0) {
        panic("CYW43/BTstack initialization failed");
    }

    printf("\nPico W BLE HID Keyboard ready\n");
    printf("USB interface: Serial CDC only (no USB HID)\n");
    printf("Commands: TEXT <text>, KEY <name>, STATUS (Turkish Q layout)\n");
    printf("Example: TEXT Merhaba dunya\n");
    printf("Keys: ENTER, TAB, ESC, BACKSPACE, SPACE, UP, DOWN, LEFT, RIGHT, CTRL+L\n");
    printf("Use Turkish Q layout on the target; keystrokes require encrypted BLE and HID subscription.\n");

    if (!web_server_init()) {
        panic("Wi-Fi AP / HTTP server initialization failed");
    }

    setup_ble();
    btstack_run_loop_set_timer_handler(&service_timer, service_timer_handler);
    btstack_run_loop_set_timer(&service_timer, 10);
    btstack_run_loop_add_timer(&service_timer);

    btstack_run_loop_execute();
    cyw43_arch_deinit();
    return 0;
}
