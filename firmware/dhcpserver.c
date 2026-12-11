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
#define DHCPDECLINE 4
#define DHCPACK 5
#define DHCPRELEASE 7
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
#define OFFER_LEASE_TIME_S 60
#define DECLINE_HOLD_TIME_S (10 * 60)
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

static bool mac_is_zero(const uint8_t *mac) {
    static const uint8_t zero[MAC_LEN] = {0};
    return memcmp(mac, zero, MAC_LEN) == 0;
}

static bool mac_is_declined(const uint8_t *mac) {
    static const uint8_t marker[MAC_LEN] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
    return memcmp(mac, marker, MAC_LEN) == 0;
}

static void lease_clear(dhcp_server_lease_t *lease) {
    memset(lease, 0, sizeof(*lease));
}

static bool lease_expired(const dhcp_server_lease_t *lease, uint32_t now) {
    if (mac_is_zero(lease->mac)) return true;
    uint32_t expiry = ((uint32_t)lease->expiry << 16) | 0xffffu;
    return (int32_t)(expiry - now) < 0;
}

static void expire_leases(dhcp_server_t *d, uint32_t now) {
    for (int i = 0; i < DHCPS_MAX_IP; ++i) {
        if (lease_expired(&d->lease[i], now)) lease_clear(&d->lease[i]);
    }
}

static int lease_find_mac(const dhcp_server_t *d, const uint8_t *mac) {
    for (int i = 0; i < DHCPS_MAX_IP; ++i) {
        if (!mac_is_declined(d->lease[i].mac) &&
            memcmp(d->lease[i].mac, mac, MAC_LEN) == 0) return i;
    }
    return -1;
}

static int lease_find_free(const dhcp_server_t *d) {
    for (int i = 0; i < DHCPS_MAX_IP; ++i) {
        if (mac_is_zero(d->lease[i].mac)) return i;
    }
    return -1;
}

static void lease_set_expiry(dhcp_server_lease_t *lease, uint32_t seconds) {
    lease->expiry = (uint16_t)((cyw43_hal_ticks_ms() + seconds * 1000u) >> 16);
}

static bool dhcp_send(dhcp_server_t *d, dhcp_msg_t *msg, size_t len) {
    if (!d || !d->udp || !d->nif || len > sizeof(*msg)) return false;
    struct pbuf *p = pbuf_alloc(PBUF_TRANSPORT, (u16_t)len, PBUF_RAM);
    if (!p) {
        printf("[DHCP] response allocation failed\n");
        return false;
    }
    memcpy(p->payload, msg, len);
    ip_addr_t dest;
    u16_t dest_port = PORT_DHCP_CLIENT;
    if (memcmp(msg->giaddr, "\\0\\0\\0\\0", 4) != 0) {
        IP4_ADDR(ip_2_ip4(&dest), msg->giaddr[0], msg->giaddr[1],
                 msg->giaddr[2], msg->giaddr[3]);
        dest_port = PORT_DHCP_SERVER;
    } else if (memcmp(msg->ciaddr, "\\0\\0\\0\\0", 4) != 0 &&
               (((const uint8_t *)&msg->flags)[0] & 0x80u) == 0) {
        IP4_ADDR(ip_2_ip4(&dest), msg->ciaddr[0], msg->ciaddr[1],
                 msg->ciaddr[2], msg->ciaddr[3]);
    } else {
        IP4_ADDR(ip_2_ip4(&dest), 255, 255, 255, 255);
    }
    err_t result = udp_sendto_if(d->udp, p, &dest, dest_port, d->nif);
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
    if (copied != packet_len || msg.op != 1 || msg.htype != 1 ||
        msg.hlen != MAC_LEN || mac_is_zero(msg.chaddr) ||
        (msg.chaddr[0] & 0x01) != 0 ||
        msg.options[0] != 0x63 || msg.options[1] != 0x82 ||
        msg.options[2] != 0x53 || msg.options[3] != 0x63) {
        printf("[DHCP] ignored malformed packet or invalid client header\n");
        return;
    }

    uint8_t *options = msg.options + DHCP_MAGIC_COOKIE_LEN;
    size_t options_len = packet_len - DHCP_FIXED_LEN - DHCP_MAGIC_COOKIE_LEN;
    uint8_t *type = opt_find(options, options_len, DHCP_OPT_MSG_TYPE);
    if (!type || type[1] != 1) {
        printf("[DHCP] ignored packet without a valid message type\n");
        return;
    }

    uint8_t message_type = type[2];
    uint8_t server_addr[4] = {
        ip4_addr1(ip_2_ip4(&d->ip)),
        ip4_addr2(ip_2_ip4(&d->ip)),
        ip4_addr3(ip_2_ip4(&d->ip)),
        ip4_addr4(ip_2_ip4(&d->ip))
    };
    uint32_t now = cyw43_hal_ticks_ms();
    expire_leases(d, now);
    int yi = -1;
    bool existing_discover_lease = false;

    if (message_type == DHCPDISCOVER) {
        yi = lease_find_mac(d, msg.chaddr);
        existing_discover_lease = yi >= 0;
        if (!existing_discover_lease) yi = lease_find_free(d);
        if (yi < 0) {
            printf("[DHCP] no free leases\n");
            return;
        }

        /* Keep active lease expiry unchanged; reserve only newly offered slots. */
        if (!existing_discover_lease) {
            memcpy(d->lease[yi].mac, msg.chaddr, MAC_LEN);
            lease_set_expiry(&d->lease[yi], OFFER_LEASE_TIME_S);
        }
        msg.yiaddr[0] = ip4_addr1(ip_2_ip4(&d->ip));
        msg.yiaddr[1] = ip4_addr2(ip_2_ip4(&d->ip));
        msg.yiaddr[2] = ip4_addr3(ip_2_ip4(&d->ip));
        msg.yiaddr[3] = DHCPS_BASE_IP + yi;
        msg.op = DHCPOFFER;
        options = msg.options + DHCP_MAGIC_COOKIE_LEN;
        opt_write_u8(&options, DHCP_OPT_MSG_TYPE, DHCPOFFER);
        printf("[DHCP] DISCOVER -> OFFER lease .%u\n", DHCPS_BASE_IP + yi);
    } else if (message_type == DHCPREQUEST) {
        uint8_t *server_id = opt_find(options, options_len, DHCP_OPT_SERVER_ID);
        if (server_id) {
            if (server_id[1] != 4 ||
                memcmp(server_id + 2, server_addr, 4) != 0) {
                /* Another DHCP server was selected; remain silent. */
                return;
            }
        }

        uint8_t *requested = opt_find(options, options_len, DHCP_OPT_REQUESTED_IP);
        uint8_t requested_ip[4];
        if (requested) {
            if (requested[1] != 4) return;
            memcpy(requested_ip, requested + 2, sizeof(requested_ip));
        } else if (memcmp(msg.ciaddr, "\0\0\0\0", 4) != 0) {
            memcpy(requested_ip, msg.ciaddr, sizeof(requested_ip));
        } else {
            printf("[DHCP] REQUEST has neither requested-IP nor ciaddr\n");
            return;
        }

        if (memcmp(requested_ip, server_addr, 3) != 0 ||
            requested_ip[3] < DHCPS_BASE_IP ||
            requested_ip[3] >= DHCPS_BASE_IP + DHCPS_MAX_IP) {
            printf("[DHCP] REQUEST contains an out-of-pool address\n");
            return;
        }

        yi = (int)requested_ip[3] - DHCPS_BASE_IP;
        if (!mac_is_zero(d->lease[yi].mac) &&
            memcmp(d->lease[yi].mac, msg.chaddr, MAC_LEN) != 0) {
            printf("[DHCP] REQUEST lease is already assigned\n");
            return;
        }

        int previous_lease = lease_find_mac(d, msg.chaddr);
        if (previous_lease >= 0 && previous_lease != yi)
            lease_clear(&d->lease[previous_lease]);
        memcpy(d->lease[yi].mac, msg.chaddr, MAC_LEN);
        lease_set_expiry(&d->lease[yi], DEFAULT_LEASE_TIME_S);
        memcpy(msg.yiaddr, requested_ip, sizeof(msg.yiaddr));
        msg.op = DHCPOFFER; /* BOOTREPLY */
        options = msg.options + DHCP_MAGIC_COOKIE_LEN;
        opt_write_u8(&options, DHCP_OPT_MSG_TYPE, DHCPACK);
        printf("[DHCP] REQUEST -> ACK lease .%u\n", DHCPS_BASE_IP + yi);
    } else if (message_type == DHCPRELEASE || message_type == DHCPDECLINE) {
        uint8_t *server_id = opt_find(options, options_len, DHCP_OPT_SERVER_ID);
        if (!server_id || server_id[1] != 4 ||
            memcmp(server_id + 2, server_addr, 4) != 0) return;
        uint8_t *requested = opt_find(options, options_len, DHCP_OPT_REQUESTED_IP);
        const uint8_t *address = msg.ciaddr;
        if (message_type == DHCPDECLINE) {
            if (!requested || requested[1] != 4) return;
            address = requested + 2;
        }
        if (memcmp(address, "\0\0\0\0", 4) == 0 ||
            memcmp(address, server_addr, 3) != 0 ||
            address[3] < DHCPS_BASE_IP ||
            address[3] >= DHCPS_BASE_IP + DHCPS_MAX_IP) return;
        yi = (int)address[3] - DHCPS_BASE_IP;
        if (memcmp(d->lease[yi].mac, msg.chaddr, MAC_LEN) == 0) {
            if (message_type == DHCPDECLINE) {
                memset(d->lease[yi].mac, 0xff, MAC_LEN);
                lease_set_expiry(&d->lease[yi], DECLINE_HOLD_TIME_S);
                printf("[DHCP] declined lease .%u quarantined\n", DHCPS_BASE_IP + yi);
            } else {
                lease_clear(&d->lease[yi]);
                printf("[DHCP] released lease .%u\n", DHCPS_BASE_IP + yi);
            }
        }
        return;
    } else {
        return;
    }

    uint32_t server = ip4_addr_get_u32(ip_2_ip4(&d->ip));
    uint32_t mask = ip4_addr_get_u32(ip_2_ip4(&d->nm));
    opt_write_n(&options, DHCP_OPT_SERVER_ID, 4, &server);
    opt_write_n(&options, DHCP_OPT_SUBNET_MASK, 4, &mask);
    opt_write_n(&options, DHCP_OPT_ROUTER, 4, &server);
    opt_write_n(&options, DHCP_OPT_DNS, 4, &server);
    opt_write_u32(&options, DHCP_OPT_IP_LEASE_TIME,
                  message_type == DHCPDISCOVER && !existing_discover_lease
                      ? OFFER_LEASE_TIME_S : DEFAULT_LEASE_TIME_S);
    *options++ = DHCP_OPT_END;

    dhcp_send(d, &msg, (size_t)(options - (uint8_t *)&msg));
}

bool dhcp_server_init(dhcp_server_t *d, struct netif *nif,
                      ip_addr_t *ip, ip_addr_t *mask) {
    if (!d || !nif || !ip || !mask) return false;

    memset(d, 0, sizeof(*d));
    ip_addr_copy(d->ip, *ip);
    ip_addr_copy(d->nm, *mask);
    d->nif = nif;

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
    if (d) d->nif = NULL;
}
