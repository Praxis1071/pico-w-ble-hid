/*
 * Pico W BLE HID Keyboard
 * Copyright (c) 2026 Praxis1071
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * BLE HOGP keyboard for Raspberry Pi Pico W (RP2040/CYW43439).
 * Uses Raspberry Pi Pico SDK + BTstack, including flash-backed bonding.
 *
 * Keyboard reports are intended to be user-triggered through USB CDC or the
 * local Wi-Fi control panel. USB HID is deliberately not implemented.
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

#define DEVICE_NAME "PicoW BLE Keyboard"
#define ADV_INTERVAL_MIN 0x0030
#define ADV_INTERVAL_MAX 0x0060
#define KEY_DOWN_MS 35
#define KEY_GAP_MS 45
#define START_DELAY_MS 5000
#define ENABLE_AUTOMATIC_DEMO 0

#define MOD_LEFT_CTRL 0x01
#define HID_KEY_L 0x0f
#define HID_KEY_ENTER 0x28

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
} key_step_t;

/* Fixed, harmless test sequence: Ctrl+L, "example.com", Enter. */
static const key_step_t demo_sequence[] = {
    { MOD_LEFT_CTRL, HID_KEY_L },
    { 0, 0x08 }, // e
    { 0, 0x1b }, // x
    { 0, 0x04 }, // a
    { 0, 0x10 }, // m
    { 0, 0x13 }, // p
    { 0, 0x0f }, // l
    { 0, 0x08 }, // e
    { 0, 0x37 }, // .
    { 0, 0x06 }, // c
    { 0, 0x12 }, // o
    { 0, 0x10 }, // m
    { 0, HID_KEY_ENTER }
};

typedef enum {
    TX_IDLE = 0,
    TX_WAIT_START,
    TX_PRESS_PENDING,
    TX_RELEASE_PENDING,
    TX_WAIT_RELEASE,
    TX_WAIT_NEXT
} tx_state_t;

static btstack_packet_callback_registration_t hci_event_registration;
static btstack_packet_callback_registration_t sm_event_registration;
static btstack_timer_source_t typing_timer;

static hci_con_handle_t connection_handle = HCI_CON_HANDLE_INVALID;
static bool link_encrypted = false;
static bool input_report_enabled = false;
static bool report_notifications_enabled = false;
static bool boot_notifications_enabled = false;
static bool demo_started = false;
static uint8_t protocol_mode = 1;
static tx_state_t tx_state = TX_IDLE;
static uint16_t demo_position = 0;
static uint8_t pending_modifier = 0;
static uint8_t pending_keycode = 0;

static const uint8_t advertising_data[] = {
    0x02, BLUETOOTH_DATA_TYPE_FLAGS, 0x06,
    0x13, BLUETOOTH_DATA_TYPE_COMPLETE_LOCAL_NAME,
    'P','i','c','o','W',' ','B','L','E',' ',
    'K','e','y','b','o','a','r','d',
    0x03, BLUETOOTH_DATA_TYPE_COMPLETE_LIST_OF_16_BIT_SERVICE_CLASS_UUIDS,
    0x12, 0x18,
    0x03, BLUETOOTH_DATA_TYPE_APPEARANCE, 0xC1, 0x03
};

static void start_advertising(void) {
    bd_addr_t null_address = {0, 0, 0, 0, 0, 0};
    gap_advertisements_set_params(
        ADV_INTERVAL_MIN,
        ADV_INTERVAL_MAX,
        0,
        0,
        null_address,
        0x07,
        0x00
    );
    gap_advertisements_set_data(sizeof(advertising_data), (uint8_t *) advertising_data);
    gap_advertisements_enable(1);
    printf("[BLE] Advertising as %s\n", DEVICE_NAME);
}

static void request_current_report(void) {
    if (connection_handle == HCI_CON_HANDLE_INVALID || !link_encrypted) {
        tx_state = TX_IDLE;
        return;
    }
    hids_device_request_can_send_now_event(connection_handle);
}

static void typing_timer_handler(btstack_timer_source_t *timer) {
    (void) timer;

    if (connection_handle == HCI_CON_HANDLE_INVALID || !link_encrypted ||
        !input_report_enabled || !demo_started) {
        tx_state = TX_IDLE;
        return;
    }

    if (tx_state == TX_WAIT_START) {
        tx_state = TX_PRESS_PENDING;
        request_current_report();
        return;
    }

    if (tx_state == TX_WAIT_RELEASE) {
        tx_state = TX_RELEASE_PENDING;
        request_current_report();
        return;
    }

    if (tx_state == TX_WAIT_NEXT) {
        demo_position++;
        if (demo_position >= (sizeof(demo_sequence) / sizeof(demo_sequence[0]))) {
            tx_state = TX_IDLE;
            printf("[HID] Demo sequence completed.\n");
            return;
        }
        pending_modifier = demo_sequence[demo_position].modifier;
        pending_keycode = demo_sequence[demo_position].keycode;
        tx_state = TX_PRESS_PENDING;
        request_current_report();
        return;
    }
}

static void schedule_typing(uint32_t delay_ms, tx_state_t next_state) {
    tx_state = next_state;
    btstack_run_loop_set_timer_handler(&typing_timer, typing_timer_handler);
    btstack_run_loop_set_timer(&typing_timer, delay_ms);
    btstack_run_loop_add_timer(&typing_timer);
}

static void start_demo_if_ready(void) {
#if !ENABLE_AUTOMATIC_DEMO
    /* Never emit keystrokes automatically; wait for an explicit user command. */
    return;
#else
    if (demo_started || !input_report_enabled || !link_encrypted ||
        connection_handle == HCI_CON_HANDLE_INVALID) {
        return;
    }

    demo_started = true;
    demo_position = 0;
    pending_modifier = demo_sequence[0].modifier;
    pending_keycode = demo_sequence[0].keycode;
    printf("[HID] Encrypted HID report channel ready; starting local demo.\n");
    schedule_typing(START_DELAY_MS, TX_WAIT_START);
#endif
}

static void send_keyboard_report(uint8_t modifier, uint8_t keycode) {
    const uint8_t report[8] = {
        modifier, 0, keycode, 0, 0, 0, 0, 0
    };
    if (protocol_mode == 0) {
        hids_device_send_boot_keyboard_input_report(connection_handle, report, sizeof(report));
    } else {
        hids_device_send_input_report(connection_handle, report, sizeof(report));
    }
}

static void hids_packet_handler(uint8_t packet_type, uint16_t channel,
                                uint8_t *packet, uint16_t size) {
    (void) channel;
    (void) size;

    if (packet_type != HCI_EVENT_PACKET ||
        hci_event_packet_get_type(packet) != HCI_EVENT_HIDS_META) {
        return;
    }

    switch (hci_event_hids_meta_get_subevent_code(packet)) {
        case HIDS_SUBEVENT_INPUT_REPORT_ENABLE:
            connection_handle = hids_subevent_input_report_enable_get_con_handle(packet);
            report_notifications_enabled =
                hids_subevent_input_report_enable_get_enable(packet) != 0;
            input_report_enabled = protocol_mode ? report_notifications_enabled :
                                                   boot_notifications_enabled;
            printf("[HID] Input report notifications: %s\n",
                   report_notifications_enabled ? "enabled" : "disabled");
            if (!input_report_enabled) {
                demo_started = false;
                tx_state = TX_IDLE;
                btstack_run_loop_remove_timer(&typing_timer);
            } else {
                start_demo_if_ready();
            }
            break;

        case HIDS_SUBEVENT_BOOT_KEYBOARD_INPUT_REPORT_ENABLE:
            connection_handle = hids_subevent_boot_keyboard_input_report_enable_get_con_handle(packet);
            boot_notifications_enabled =
                hids_subevent_boot_keyboard_input_report_enable_get_enable(packet) != 0;
            input_report_enabled = protocol_mode ? report_notifications_enabled :
                                                   boot_notifications_enabled;
            printf("[HID] Boot keyboard notifications: %s\n",
                   boot_notifications_enabled ? "enabled" : "disabled");
            if (!input_report_enabled) {
                demo_started = false;
                tx_state = TX_IDLE;
                btstack_run_loop_remove_timer(&typing_timer);
            } else {
                start_demo_if_ready();
            }
            break;

        case HIDS_SUBEVENT_PROTOCOL_MODE:
            protocol_mode = hids_subevent_protocol_mode_get_protocol_mode(packet);
            input_report_enabled = protocol_mode ? report_notifications_enabled :
                                                   boot_notifications_enabled;
            printf("[HID] Protocol mode: %s\n", protocol_mode ? "Report" : "Boot");
            start_demo_if_ready();
            break;

        case HIDS_SUBEVENT_CAN_SEND_NOW:
            if (connection_handle == HCI_CON_HANDLE_INVALID || !link_encrypted) {
                tx_state = TX_IDLE;
                break;
            }

            if (tx_state == TX_PRESS_PENDING) {
                send_keyboard_report(pending_modifier, pending_keycode);
                schedule_typing(KEY_DOWN_MS, TX_WAIT_RELEASE);
            } else if (tx_state == TX_RELEASE_PENDING) {
                send_keyboard_report(0, 0);
                schedule_typing(KEY_GAP_MS, TX_WAIT_NEXT);
            }
            break;

        default:
            break;
    }
}

static void hci_packet_handler(uint8_t packet_type, uint16_t channel,
                               uint8_t *packet, uint16_t size) {
    (void) channel;
    (void) size;

    if (packet_type != HCI_EVENT_PACKET) {
        return;
    }

    switch (hci_event_packet_get_type(packet)) {
        case BTSTACK_EVENT_STATE:
            if (btstack_event_state_get_state(packet) == HCI_STATE_WORKING) {
                start_advertising();
            }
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
                    demo_started = false;
                    tx_state = TX_IDLE;
                    printf("[BLE] Central connected; requesting pairing/encryption.\n");
                    sm_request_pairing(connection_handle);
                } else {
                    start_advertising();
                }
            }
            break;

        case HCI_EVENT_ENCRYPTION_CHANGE:
        case HCI_EVENT_ENCRYPTION_CHANGE_V2:
            if (hci_event_encryption_change_get_status(packet) == ERROR_CODE_SUCCESS) {
                hci_con_handle_t event_handle =
                    hci_event_encryption_change_get_connection_handle(packet);
                if (event_handle == connection_handle) {
                    link_encrypted =
                        hci_event_encryption_change_get_encryption_enabled(packet) != 0;
                    printf("[BLE] Link encryption: %s\n",
                           link_encrypted ? "enabled" : "disabled");
                    if (link_encrypted) {
                        start_demo_if_ready();
                    } else {
                        demo_started = false;
                        tx_state = TX_IDLE;
                        btstack_run_loop_remove_timer(&typing_timer);
                    }
                }
            }
            break;

        case HCI_EVENT_DISCONNECTION_COMPLETE:
            if (little_endian_read_16(packet, 3) == connection_handle) {
                printf("[BLE] Disconnected. Advertising again.\n");
                connection_handle = HCI_CON_HANDLE_INVALID;
                link_encrypted = false;
                input_report_enabled = false;
                report_notifications_enabled = false;
                boot_notifications_enabled = false;
                demo_started = false;
                tx_state = TX_IDLE;
                btstack_run_loop_remove_timer(&typing_timer);
                start_advertising();
            }
            break;

        default:
            break;
    }
}

static void sm_packet_handler(uint8_t packet_type, uint16_t channel,
                              uint8_t *packet, uint16_t size) {
    (void) channel;
    (void) size;

    if (packet_type != HCI_EVENT_PACKET) {
        return;
    }

    switch (hci_event_packet_get_type(packet)) {
        case SM_EVENT_JUST_WORKS_REQUEST:
            /* Pico has no display/input; host-side pairing approval is still required. */
            sm_just_works_confirm(sm_event_just_works_request_get_handle(packet));
            printf("[BLE] Just Works pairing accepted by peripheral; approve on host.\n");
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

    printf("\nPico W BLE HID Keyboard starting...\n");
    printf("Pair once from the host Bluetooth settings.\n");
    printf("After encrypted HID subscription, the fixed example.com demo runs.\n");

    setup_ble();

    btstack_run_loop_execute();
    cyw43_arch_deinit();
    return 0;
}
