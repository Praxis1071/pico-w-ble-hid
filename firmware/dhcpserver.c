/*
 * DHCP server adapted from the Raspberry Pi Pico examples / MicroPython.
 * Copyright (c) 2018-2019 Damien P. George
 * SPDX-License-Identifier: MIT
 */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include "cyw43_config.h"
#include "dhcpserver.h"
#include "lwip/udp.h"

#define DHCPDISCOVER 1
#define DHCPOFFER 2
#define DHCPREQUEST 3
#define DHCPACK 5
#define DHCP_OPT_PAD 0
#define DHCP_OPT_SUBNET_MASK 1
#define DHCP_OPT_ROUTER 3
#define DHCP_OPT_DNS 6
#define DHCP_OPT_REQUESTED_IP 50
#define DHCP_OPT_IP_LEASE_TIME 51
#define DHCP_OPT_MSG_TYPE 53
#define DHCP_OPT_SERVER_ID 54
#define DHCP_OPT_END 255
#define PORT_DHCP_SERVER 67
#define PORT_DHCP_CLIENT 68
#define DEFAULT_LEASE_TIME_S (24 * 60 * 60)
#define MAC_LEN 6

typedef struct {
    uint8_t op, htype, hlen, hops;
    uint32_t xid;
    uint16_t secs, flags;
    uint8_t ciaddr[4], yiaddr[4], siaddr[4], giaddr[4];
    uint8_t chaddr[16], sname[64], file[128], options[312];
} dhcp_msg_t;

static uint8_t *opt_find(uint8_t *opt, uint8_t cmd) {
    for (int i = 0; i < 308 && opt[i] != DHCP_OPT_END;) {
        if (opt[i] == cmd) return &opt[i];
        if (opt[i] == DHCP_OPT_PAD) { i++; continue; }
        i += 2 + opt[i + 1];
    }
    return NULL;
}
static void opt_write_n(uint8_t **opt, uint8_t cmd, size_t n, const void *data) {
    *(*opt)++ = cmd; *(*opt)++ = (uint8_t)n;
    memcpy(*opt, data, n); *opt += n;
}
static void opt_write_u32(uint8_t **opt, uint8_t cmd, uint32_t val) {
    uint8_t bytes[4] = { val >> 24, val >> 16, val >> 8, val };
    opt_write_n(opt, cmd, 4, bytes);
}
static void opt_write_u8(uint8_t **opt, uint8_t cmd, uint8_t val) {
    *(*opt)++ = cmd; *(*opt)++ = 1; *(*opt)++ = val;
}
static void dhcp_send(dhcp_server_t *d, struct netif *nif, dhcp_msg_t *msg, size_t len) {
    struct pbuf *p = pbuf_alloc(PBUF_TRANSPORT, (u16_t)len, PBUF_RAM);
    if (!p) return;
    memcpy(p->payload, msg, len);
    ip_addr_t dest;
    IP4_ADDR(ip_2_ip4(&dest), 255, 255, 255, 255);
    udp_sendto_if(d->udp, p, &dest, PORT_DHCP_CLIENT, nif);
    pbuf_free(p);
}
static void dhcp_receive(void *arg, struct udp_pcb *pcb, struct pbuf *p,
                         const ip_addr_t *src, u16_t src_port) {
    (void)pcb; (void)src; (void)src_port;
    dhcp_server_t *d = arg;
    dhcp_msg_t msg;
    if (!p || p->tot_len < 243 || pbuf_copy_partial(p, &msg, sizeof(msg), 0) < 243) {
        if (p) pbuf_free(p);
        return;
    }
    uint8_t *opt = msg.options + 4; /* DHCP magic cookie */
    uint8_t *type = opt_find(opt, DHCP_OPT_MSG_TYPE);
    if (!type) { pbuf_free(p); return; }
    int yi = -1;
    if (type[2] == DHCPDISCOVER) {
        for (int i = 0; i < DHCPS_MAX_IP; ++i) {
            if (memcmp(d->lease[i].mac, msg.chaddr, MAC_LEN) == 0) { yi = i; break; }
            if (yi < 0 && memcmp(d->lease[i].mac, "\0\0\0\0\0\0", MAC_LEN) == 0) yi = i;
            uint32_t expiry = ((uint32_t)d->lease[i].expiry << 16) | 0xffff;
            if ((int32_t)(expiry - cyw43_hal_ticks_ms()) < 0) {
                memset(d->lease[i].mac, 0, MAC_LEN);
                if (yi < 0) yi = i;
            }
        }
        if (yi < 0) { pbuf_free(p); return; }
        msg.yiaddr[0] = ip4_addr1(ip_2_ip4(&d->ip));
        msg.yiaddr[1] = ip4_addr2(ip_2_ip4(&d->ip));
        msg.yiaddr[2] = ip4_addr3(ip_2_ip4(&d->ip));
        msg.yiaddr[3] = DHCPS_BASE_IP + yi;
        msg.op = DHCPOFFER;
        opt_write_u8(&opt, DHCP_OPT_MSG_TYPE, DHCPOFFER);
    } else if (type[2] == DHCPREQUEST) {
        uint8_t *requested = opt_find(opt, DHCP_OPT_REQUESTED_IP);
        if (!requested || memcmp(requested + 2, &ip4_addr_get_u32(ip_2_ip4(&d->ip)), 3) != 0) {
            pbuf_free(p); return;
        }
        yi = requested[5] - DHCPS_BASE_IP;
        if (yi < 0 || yi >= DHCPS_MAX_IP) { pbuf_free(p); return; }
        if (memcmp(d->lease[yi].mac, msg.chaddr, MAC_LEN) != 0 &&
            memcmp(d->lease[yi].mac, "\0\0\0\0\0\0", MAC_LEN) != 0) {
            pbuf_free(p); return;
        }
        memcpy(d->lease[yi].mac, msg.chaddr, MAC_LEN);
        d->lease[yi].expiry = (cyw43_hal_ticks_ms() + DEFAULT_LEASE_TIME_S * 1000) >> 16;
        msg.yiaddr[0] = ip4_addr1(ip_2_ip4(&d->ip));
        msg.yiaddr[1] = ip4_addr2(ip_2_ip4(&d->ip));
        msg.yiaddr[2] = ip4_addr3(ip_2_ip4(&d->ip));
        msg.yiaddr[3] = DHCPS_BASE_IP + yi;
        msg.op = DHCPOFFER;
        opt_write_u8(&opt, DHCP_OPT_MSG_TYPE, DHCPACK);
    } else { pbuf_free(p); return; }

    uint32_t server = ip4_addr_get_u32(ip_2_ip4(&d->ip));
    uint32_t mask = ip4_addr_get_u32(ip_2_ip4(&d->nm));
    opt_write_n(&opt, DHCP_OPT_SERVER_ID, 4, &server);
    opt_write_n(&opt, DHCP_OPT_SUBNET_MASK, 4, &mask);
    opt_write_n(&opt, DHCP_OPT_ROUTER, 4, &server);
    opt_write_n(&opt, DHCP_OPT_DNS, 4, &server);
    opt_write_u32(&opt, DHCP_OPT_IP_LEASE_TIME, DEFAULT_LEASE_TIME_S);
    *opt++ = DHCP_OPT_END;
    dhcp_send(d, ip_current_input_netif(), &msg, (size_t)(opt - (uint8_t *)&msg));
    pbuf_free(p);
}
void dhcp_server_init(dhcp_server_t *d, struct netif *nif, ip_addr_t *ip, ip_addr_t *mask) {
    ip_addr_copy(d->ip, *ip);
    ip_addr_copy(d->nm, *mask);
    memset(d->lease, 0, sizeof(d->lease));
    d->udp = udp_new();
    if (!d->udp) return;
    udp_bind(d->udp, IP_ANY_TYPE, PORT_DHCP_SERVER);
    if (nif) udp_bind_netif(d->udp, nif);
    udp_recv(d->udp, dhcp_receive, d);
}
void dhcp_server_deinit(dhcp_server_t *d) {
    if (d->udp) { udp_remove(d->udp); d->udp = NULL; }
}
