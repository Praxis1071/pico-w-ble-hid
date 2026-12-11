/*
 * DHCP server adapted from the Raspberry Pi Pico examples / MicroPython.
 * Copyright (c) 2018-2019 Damien P. George
 * SPDX-License-Identifier: MIT
 */
#include <stdio.h>
#include <string.h>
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
#define DHCP_MAGIC_COOKIE_LEN 4
#define DHCP_FIXED_LEN 236
#define DHCP_MIN_PACKET_LEN (DHCP_FIXED_LEN + DHCP_MAGIC_COOKIE_LEN + 3)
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

static uint8_t *opt_find(uint8_t *opt, size_t opt_len, uint8_t cmd) {
    size_t offset = 0;
    while (offset < opt_len) {
        uint8_t code = opt[offset];
        if (code == DHCP_OPT_END) return NULL;
        if (code == DHCP_OPT_PAD) {
            offset++;
            continue;
        }
        if (offset + 1 >= opt_len) return NULL;
        size_t option_len = opt[offset + 1];
        if (option_len > opt_len - offset - 2) return NULL;
        if (code == cmd) return &opt[offset];
        offset += option_len + 2;
    }
    return NULL;
}

static void opt_write_n(uint8_t **opt, uint8_t cmd, size_t n, const void *data) {
    *(*opt)++ = cmd;
    *(*opt)++ = (uint8_t)n;
    memcpy(*opt, data, n);
    *opt += n;
}

static void opt_write_u32(uint8_t **opt, uint8_t cmd, uint32_t val) {
    uint8_t bytes[4] = { val >> 24, val >> 16, val >> 8, val };
    opt_write_n(opt, cmd, 4, bytes);
}

static void opt_write_u8(uint8_t **opt, uint8_t cmd, uint8_t val) {
    *(*opt)++ = cmd;
    *(*opt)++ = 1;
    *(*opt)++ = val;
}

static bool dhcp_send(dhcp_server_t *d, struct netif *nif,
                      dhcp_msg_t *msg, size_t len) {
    struct pbuf *p = pbuf_alloc(PBUF_TRANSPORT, (u16_t)len, PBUF_RAM);
    if (!p) {
        printf("[DHCP] response allocation failed\n");
        return false;
    }
    memcpy(p->payload, msg, len);
    ip_addr_t dest;
    IP4_ADDR(ip_2_ip4(&dest), 255, 255, 255, 255);
    err_t result = udp_sendto_if(d->udp, p, &dest, PORT_DHCP_CLIENT, nif);
    pbuf_free(p);
    if (result != ERR_OK) {
        printf("[DHCP] response send failed: %d\n", result);
        return false;
    }
    return true;
}

static void dhcp_receive(void *arg, struct udp_pcb *pcb, struct pbuf *p,
                         const ip_addr_t *src, u16_t src_port) {
    (void)pcb;
    (void)src;
    (void)src_port;
    dhcp_server_t *d = arg;
    if (!p) return;

    dhcp_msg_t msg;
    memset(&msg, 0, sizeof(msg));
    if (p->tot_len < DHCP_MIN_PACKET_LEN || p->tot_len > sizeof(msg)) {
        printf("[DHCP] ignored packet with invalid length: %u\n", p->tot_len);
        pbuf_free(p);
        return;
    }

    u16_t packet_len = p->tot_len;
    u16_t copied = pbuf_copy_partial(p, &msg, packet_len, 0);
    pbuf_free(p);
    if (copied != packet_len ||
        msg.options[0] != 0x63 || msg.options[1] != 0x82 ||
        msg.options[2] != 0x53 || msg.options[3] != 0x63) {
        printf("[DHCP] ignored malformed packet or invalid magic cookie\n");
        return;
    }

    uint8_t *options = msg.options + DHCP_MAGIC_COOKIE_LEN;
    size_t options_len = packet_len - DHCP_FIXED_LEN - DHCP_MAGIC_COOKIE_LEN;
    uint8_t *type = opt_find(options, options_len, DHCP_OPT_MSG_TYPE);
    if (!type || type[1] != 1) {
        printf("[DHCP] ignored packet without a valid message type\n");
        return;
    }

    int yi = -1;
    if (type[2] == DHCPDISCOVER) {
        for (int i = 0; i < DHCPS_MAX_IP; ++i) {
            if (memcmp(d->lease[i].mac, msg.chaddr, MAC_LEN) == 0) {
                yi = i;
                break;
            }
            uint32_t expiry = ((uint32_t)d->lease[i].expiry << 16) | 0xffff;
            if ((int32_t)(expiry - cyw43_hal_ticks_ms()) < 0) {
                memset(d->lease[i].mac, 0, MAC_LEN);
            }
            if (yi < 0 &&
                memcmp(d->lease[i].mac, "\0\0\0\0\0\0", MAC_LEN) == 0) {
                yi = i;
            }
        }
        if (yi < 0) {
            printf("[DHCP] no free leases\n");
            return;
        }
        msg.yiaddr[0] = ip4_addr1(ip_2_ip4(&d->ip));
        msg.yiaddr[1] = ip4_addr2(ip_2_ip4(&d->ip));
        msg.yiaddr[2] = ip4_addr3(ip_2_ip4(&d->ip));
        msg.yiaddr[3] = DHCPS_BASE_IP + yi;
        msg.op = DHCPOFFER;
        opt_write_u8(&options, DHCP_OPT_MSG_TYPE, DHCPOFFER);
        printf("[DHCP] DISCOVER -> OFFER lease .%u\n", DHCPS_BASE_IP + yi);
    } else if (type[2] == DHCPREQUEST) {
        uint8_t *requested = opt_find(options, options_len, DHCP_OPT_REQUESTED_IP);
        if (!requested || requested[1] != 4) {
            printf("[DHCP] REQUEST missing valid requested-IP option\n");
            return;
        }

        uint8_t expected_ip[4] = {
            ip4_addr1(ip_2_ip4(&d->ip)),
            ip4_addr2(ip_2_ip4(&d->ip)),
            ip4_addr3(ip_2_ip4(&d->ip)),
            requested[5]
        };
        yi = (int)requested[5] - DHCPS_BASE_IP;
        if (yi < 0 || yi >= DHCPS_MAX_IP ||
            memcmp(requested + 2, expected_ip, sizeof(expected_ip)) != 0) {
            printf("[DHCP] REQUEST contains an out-of-pool address\n");
            return;
        }
        if (memcmp(d->lease[yi].mac, msg.chaddr, MAC_LEN) != 0 &&
            memcmp(d->lease[yi].mac, "\0\0\0\0\0\0", MAC_LEN) != 0) {
            printf("[DHCP] REQUEST lease is already assigned\n");
            return;
        }

        memcpy(d->lease[yi].mac, msg.chaddr, MAC_LEN);
        d->lease[yi].expiry =
            (cyw43_hal_ticks_ms() + DEFAULT_LEASE_TIME_S * 1000) >> 16;
        msg.yiaddr[0] = expected_ip[0];
        msg.yiaddr[1] = expected_ip[1];
        msg.yiaddr[2] = expected_ip[2];
        msg.yiaddr[3] = expected_ip[3];
        msg.op = DHCPOFFER;
        opt_write_u8(&options, DHCP_OPT_MSG_TYPE, DHCPACK);
        printf("[DHCP] REQUEST -> ACK lease .%u\n", DHCPS_BASE_IP + yi);
    } else {
        return;
    }

    uint32_t server = ip4_addr_get_u32(ip_2_ip4(&d->ip));
    uint32_t mask = ip4_addr_get_u32(ip_2_ip4(&d->nm));
    opt_write_n(&options, DHCP_OPT_SERVER_ID, 4, &server);
    opt_write_n(&options, DHCP_OPT_SUBNET_MASK, 4, &mask);
    opt_write_n(&options, DHCP_OPT_ROUTER, 4, &server);
    opt_write_n(&options, DHCP_OPT_DNS, 4, &server);
    opt_write_u32(&options, DHCP_OPT_IP_LEASE_TIME, DEFAULT_LEASE_TIME_S);
    *options++ = DHCP_OPT_END;

    dhcp_send(d, ip_current_input_netif(), &msg,
              (size_t)(options - (uint8_t *)&msg));
}

bool dhcp_server_init(dhcp_server_t *d, struct netif *nif,
                      ip_addr_t *ip, ip_addr_t *mask) {
    if (!d || !nif || !ip || !mask) return false;

    memset(d, 0, sizeof(*d));
    ip_addr_copy(d->ip, *ip);
    ip_addr_copy(d->nm, *mask);

    d->udp = udp_new();
    if (!d->udp) {
        printf("[DHCP] udp_new failed\n");
        return false;
    }

    err_t result = udp_bind(d->udp, IP_ANY_TYPE, PORT_DHCP_SERVER);
    if (result != ERR_OK) {
        printf("[DHCP] udp_bind failed: %d\n", result);
        udp_remove(d->udp);
        d->udp = NULL;
        return false;
    }

    udp_bind_netif(d->udp, nif);
    udp_recv(d->udp, dhcp_receive, d);
    printf("[DHCP] server listening on UDP 67; pool %u-%u\n",
           DHCPS_BASE_IP, DHCPS_BASE_IP + DHCPS_MAX_IP - 1);
    return true;
}

void dhcp_server_deinit(dhcp_server_t *d) {
    if (d && d->udp) {
        udp_remove(d->udp);
        d->udp = NULL;
    }
}
