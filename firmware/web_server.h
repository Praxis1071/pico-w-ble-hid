#ifndef PICO_W_BLE_HID_WEB_SERVER_H
#define PICO_W_BLE_HID_WEB_SERVER_H
#include <stdbool.h>
bool web_server_init(void);
bool web_server_take_command(char *out, unsigned int capacity);
void web_server_set_hid_ready(bool ready);
void web_server_command_complete(bool success);
#endif
