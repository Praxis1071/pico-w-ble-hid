/* DHCP server interface; adapted from MicroPython (MIT). */
#ifndef PICO_W_BLE_HID_DHCPSERVER_H
#define PICO_W_BLE_HID_DHCPSERVER_H

#include <stdbool.h>
#include "lwip/ip_addr.h"
#include "lwip/udp.h"

#define DHCPS_BASE_IP 16
#define DHCPS_MAX_IP 8

typedef struct {
    uint8_t mac[6];
    uint16_t expiry;
} dhcp_server_lease_t;

typedef struct {
    ip_addr_t ip;
    ip_addr_t nm;
    dhcp_server_lease_t lease[DHCPS_MAX_IP];
    struct udp_pcb *udp;
    struct netif *nif;
} dhcp_server_t;

bool dhcp_server_init(dhcp_server_t *server, struct netif *netif,
                      ip_addr_t *ip, ip_addr_t *mask);
void dhcp_server_deinit(dhcp_server_t *server);

#endif
