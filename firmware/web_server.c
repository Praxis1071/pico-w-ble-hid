/*
 * Small AP-only HTTP control panel. No framework, TLS stack, or external assets.
 * Commands are queued and consumed by the BLE service timer.
 */
#include <stdbool.h>
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pico/cyw43_arch.h"
#include "pico/time.h"
#include "lwip/tcp.h"
#include "lwip/ip4_addr.h"
#include "lwip/netif.h"
#include "dhcpserver.h"
#include "web_server.h"

#define AP_SSID "PicoW-BLE-HID"
#define AP_PASSWORD "pico-w-setup"
#define WEB_PASSWORD "1071"
#define HTTP_BUFFER_SIZE 1536
#define HTTP_BODY_MAX 300
#define AP_IP "192.168.4.1"

static dhcp_server_t dhcp_server;
static struct tcp_pcb *http_listener;
static bool client_active;
static char pending_command[96];
static volatile bool command_pending;
static uint8_t auth_failures;
static uint64_t auth_blocked_until_ms;

static const char page[] =
"<!doctype html><html lang='tr'><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'>"
"<meta name='theme-color' content='#10151d'><title>Pico W BLE HID</title><style>"
"*{box-sizing:border-box}body{margin:0;background:#10151d;color:#e8eef7;font:15px system-ui,sans-serif;display:grid;min-height:100vh;place-items:center;padding:20px}"
"main{width:min(100%,520px);background:#192330;border:1px solid #2b3b4d;border-radius:18px;padding:24px;box-shadow:0 18px 55px #0005}"
"h1{font-size:22px;margin:0 0 5px}p{color:#9aabc0;margin:5px 0 18px}.status{padding:10px;border-radius:9px;background:#111a25;margin:14px 0}"
"input,textarea{width:100%;background:#0f1721;color:#fff;border:1px solid #34465a;border-radius:9px;padding:12px;font:inherit;margin:6px 0 12px}"
"textarea{min-height:90px;resize:vertical}button{background:#2377d4;color:white;border:0;border-radius:9px;padding:11px 14px;font:inherit;font-weight:600;cursor:pointer;margin:4px}"
"button.secondary{background:#304154}.keys{display:grid;grid-template-columns:repeat(3,1fr);gap:5px}.hidden{display:none}.hint{font-size:12px;color:#8497ad}"
"</style><main><h1>Pico W BLE HID</h1><p>Yerel klavye kontrolü</p>"
"<section id='login'><label>Panel parolası</label><input id='password' type='password' inputmode='numeric' autocomplete='current-password' placeholder='Parola'>"
"<button onclick='unlock()'>Giriş yap</button><p id='loginMsg' class='hint'>Devam etmek için panel parolasını gir.</p></section>"
"<section id='panel' class='hidden'><div class='status' id='status'>BLE durumu: kontrol ediliyor…</div>"
"<label for='text'>Metin (US-ASCII, en fazla 90 karakter)</label><textarea id='text' maxlength='90' placeholder='Gönderilecek metni yaz…'></textarea>"
"<button onclick='sendText()'>Metni gönder</button><h3>Tuşlar</h3><div class='keys'>"
"<button class='secondary' onclick='sendKey(&quot;ESC&quot;)'>ESC</button><button class='secondary' onclick='sendKey(&quot;TAB&quot;)'>TAB</button><button class='secondary' onclick='sendKey(&quot;ENTER&quot;)'>ENTER</button>"
"<button class='secondary' onclick='sendKey(&quot;UP&quot;)'>↑</button><button class='secondary' onclick='sendKey(&quot;CTRL+L&quot;)'>CTRL+L</button><button class='secondary' onclick='sendKey(&quot;BACKSPACE&quot;)'>⌫</button>"
"<button class='secondary' onclick='sendKey(&quot;LEFT&quot;)'>←</button><button class='secondary' onclick='sendKey(&quot;DOWN&quot;)'>↓</button><button class='secondary' onclick='sendKey(&quot;RIGHT&quot;)'>→</button></div>"
"<p id='message' class='hint'>Otomatik tuş gönderimi yapılmaz.</p><button class='secondary' onclick='lock()'>Paneli kilitle</button></section></main>"
"<script>let secret='';const $=id=>document.getElementById(id);"
"async function request(action,value=''){const body=new URLSearchParams({action,value});return fetch('/api',{method:'POST',headers:{'X-Pico-Auth':secret,'Content-Type':'application/x-www-form-urlencoded'},body});}"
"async function unlock(){secret=$('password').value;try{const r=await request('status');if(!r.ok)throw Error('Parola yanlış veya panel erişilemiyor');$('login').classList.add('hidden');$('panel').classList.remove('hidden');$('loginMsg').textContent='';refresh();}catch(e){secret='';$('loginMsg').textContent='Erişim reddedildi. Parolayı kontrol et.';}}"
"function lock(){secret='';$('password').value='';$('panel').classList.add('hidden');$('login').classList.remove('hidden');}"
"async function sendText(){const v=$('text').value;if(!v||v.length>90||!/^[\x20-\x7e]+$/.test(v)){$('message').textContent='1–90 arası yazdırılabilir ASCII karakteri kullan.';return;}await send('text',v);}"
"async function sendKey(k){await send('key',k)}async function send(a,v){try{const r=await request(a,v);$('message').textContent=r.ok?'Komut işlenmek üzere kabul edildi.': 'Komut reddedildi.';}catch(e){$('message').textContent='Bağlantı hatası.';}}"
"async function refresh(){if(!secret)return;try{const r=await request('status');if(!r.ok)throw Error();const s=await r.json();$('status').textContent='BLE HID: '+(s.ready?'Hazır':'Hazır değil');}catch(e){$('status').textContent='BLE durumu alınamadı';}}"
"setInterval(refresh,3000);</script></html>";

typedef struct {
    struct tcp_pcb *pcb;
    char request[HTTP_BUFFER_SIZE];
    unsigned int length;
    uint8_t idle_polls;
    const char *response_body;
    size_t response_length;
    size_t response_offset;
    char response_header[192];
    size_t response_header_length;
    size_t response_header_offset;
    char response_small[128];
} http_client_t;
static http_client_t client;

static void flush_response(struct tcp_pcb *pcb);
static err_t client_sent(void *arg, struct tcp_pcb *pcb, u16_t sent) {
    (void)arg;
    (void)sent;
    flush_response(pcb);
    return ERR_OK;
}
static void flush_response(struct tcp_pcb *pcb) {
    while (tcp_sndbuf(pcb) > 0) {
        const char *data = NULL;
        size_t *offset = NULL;
        size_t total = 0;
        if (client.response_header_offset < client.response_header_length) {
            data = client.response_header;
            offset = &client.response_header_offset;
            total = client.response_header_length;
        } else if (client.response_offset < client.response_length) {
            data = client.response_body;
            offset = &client.response_offset;
            total = client.response_length;
        } else {
            break;
        }
        size_t remaining = total - *offset;
        size_t chunk = remaining < tcp_sndbuf(pcb) ? remaining : tcp_sndbuf(pcb);
        if (tcp_write(pcb, data + *offset, (u16_t)chunk, TCP_WRITE_FLAG_COPY) != ERR_OK) break;
        *offset += chunk;
    }
    tcp_output(pcb);
    if (client.response_header_offset == client.response_header_length &&
        client.response_offset == client.response_length) {
        tcp_arg(pcb, NULL);
        tcp_recv(pcb, NULL);
        tcp_sent(pcb, NULL);
        tcp_poll(pcb, NULL, 0);
        tcp_err(pcb, NULL);
        if (tcp_close(pcb) == ERR_OK) {
            client_active = false;
            client.pcb = NULL;
        } else {
            tcp_sent(pcb, client_sent);
        }
    }
}
static void send_response(struct tcp_pcb *pcb, const char *status,
                          const char *type, const char *body, size_t length) {
    int n = snprintf(client.response_header, sizeof(client.response_header),
        "HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %u\r\n"
        "Connection: close\r\nCache-Control: no-store\r\n"
        "X-Content-Type-Options: nosniff\r\n\r\n",
        status, type, (unsigned)length);
    if (n <= 0 || (size_t)n >= sizeof(client.response_header)) {
        tcp_abort(pcb);
        client_active = false;
        client.pcb = NULL;
        return;
    }
    client.response_header_length = (size_t)n;
    client.response_header_offset = 0;
    client.response_length = length;
    client.response_offset = 0;
    if (length <= sizeof(client.response_small)) {
        memcpy(client.response_small, body, length);
        client.response_body = client.response_small;
    } else {
        client.response_body = body;
    }
    tcp_sent(pcb, client_sent);
    flush_response(pcb);
}
static int hex_value(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
static bool form_value(const char *body, const char *name, char *out, size_t cap) {
    char key[20];
    int k = snprintf(key, sizeof(key), "%s=", name);
    const char *p = body;
    while (p && *p) {
        if (strncmp(p, key, (size_t)k) == 0) {
            p += k;
            size_t used = 0;
            while (*p && *p != '&') {
                char c = *p++;
                if (c == '+') c = ' ';
                else if (c == '%') {
                    int hi = hex_value(p[0]), lo = hex_value(p[1]);
                    if (hi < 0 || lo < 0) return false;
                    c = (char)((hi << 4) | lo);
                    p += 2;
                }
                if (c == '\0' || c < 0x20 || c > 0x7e || used + 1 >= cap) return false;
                out[used++] = c;
            }
            out[used] = '\0';
            return true;
        }
        p = strchr(p, '&');
        if (p) p++;
    }
    return false;
}
static const char *find_header_ci(const char *haystack, const char *needle) {
    size_t n = strlen(needle);
    for (const char *p = haystack; *p; ++p) {
        size_t i = 0;
        while (i < n && p[i] &&
               tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i])) i++;
        if (i == n) return p;
    }
    return NULL;
}
static void handle_request(struct tcp_pcb *pcb, char *request, unsigned int length) {
    (void)length;
    printf("[HTTP] request: %.32s\n", request);
    if (strncmp(request, "GET / HTTP/", 11) == 0) {
        send_response(pcb, "200 OK", "text/html; charset=utf-8", page, sizeof(page) - 1);
        return;
    }
    if (strncmp(request, "GET /status HTTP/", 17) == 0) {
        char body[64];
        int n = snprintf(body, sizeof(body), "{\"ready\":%s}", firmware_hid_ready() ? "true" : "false");
        send_response(pcb, "200 OK", "application/json", body, (size_t)n);
        return;
    }
    if (strncmp(request, "POST /api HTTP/", 15) != 0) {
        static const char not_found[] = "{\"error\":\"not found\"}";
        send_response(pcb, "404 Not Found", "application/json", not_found, sizeof(not_found) - 1);
        return;
    }
    uint64_t now_ms = time_us_64() / 1000;
    if (now_ms < auth_blocked_until_ms) {
        send_response(pcb, "429 Too Many Requests", "text/plain", "login temporarily locked", 24);
        return;
    }
    char auth_header[40];
    snprintf(auth_header, sizeof(auth_header), "x-pico-auth: %s\r\n", WEB_PASSWORD);
    if (!find_header_ci(request, auth_header)) {
        if (++auth_failures >= 5) {
            auth_failures = 0;
            auth_blocked_until_ms = now_ms + 900000;
        }
        static const char denied[] = "{\"error\":\"unauthorized\"}";
        send_response(pcb, "401 Unauthorized", "application/json", denied, sizeof(denied) - 1);
        return;
    }
    auth_failures = 0;
    char *body = strstr(request, "\r\n\r\n");
    if (!body) {
        send_response(pcb, "400 Bad Request", "text/plain", "bad request", 11);
        return;
    }
    body += 4;
    char action[12] = {0}, value[96] = {0}, command[96] = {0};
    if (!form_value(body, "action", action, sizeof(action))) {
        send_response(pcb, "400 Bad Request", "text/plain", "invalid action", 14);
        return;
    }
    if (strcmp(action, "status") == 0) {
        char result[64];
        int n = snprintf(result, sizeof(result), "{\"ready\":%s}", firmware_hid_ready() ? "true" : "false");
        send_response(pcb, "200 OK", "application/json", result, (size_t)n);
        return;
    }
    if (!form_value(body, "value", value, sizeof(value))) {
        send_response(pcb, "400 Bad Request", "text/plain", "invalid value", 13);
        return;
    }
    if (strcmp(action, "text") == 0) {
        if (!value[0] || strlen(value) > 90 || snprintf(command, sizeof(command), "TEXT %s", value) >= (int)sizeof(command)) {
            send_response(pcb, "400 Bad Request", "text/plain", "invalid text", 12);
            return;
        }
    } else if (strcmp(action, "key") == 0) {
        if (snprintf(command, sizeof(command), "KEY %s", value) >= (int)sizeof(command)) {
            send_response(pcb, "400 Bad Request", "text/plain", "invalid key", 11);
            return;
        }
    } else {
        send_response(pcb, "400 Bad Request", "text/plain", "unknown action", 14);
        return;
    }
    if (!firmware_hid_ready()) {
        send_response(pcb, "409 Conflict", "text/plain", "BLE HID is not ready", 20);
        return;
    }
    if (command_pending) {
        send_response(pcb, "429 Too Many Requests", "text/plain", "busy; retry", 11);
        return;
    }
    strncpy(pending_command, command, sizeof(pending_command) - 1);
    command_pending = true;
    send_response(pcb, "202 Accepted", "application/json", "{\"queued\":true}", 14);
}
static err_t client_poll(void *arg, struct tcp_pcb *pcb) {
    http_client_t *c = arg;
    if (++c->idle_polls >= 30) {
        tcp_abort(pcb);
        client_active = false;
        client.pcb = NULL;
        return ERR_ABRT;
    }
    return ERR_OK;
}
static err_t client_recv(void *arg, struct tcp_pcb *pcb, struct pbuf *p, err_t err) {
    http_client_t *c = arg;
    if (!p) {
        tcp_arg(pcb, NULL);
        tcp_recv(pcb, NULL);
        tcp_sent(pcb, NULL);
        tcp_poll(pcb, NULL, 0);
        tcp_err(pcb, NULL);
        if (tcp_close(pcb) != ERR_OK) {
            tcp_abort(pcb);
            client_active = false;
            client.pcb = NULL;
            return ERR_ABRT;
        }
        client_active = false;
        client.pcb = NULL;
        return ERR_OK;
    }
    if (err != ERR_OK) { pbuf_free(p); return err; }
    c->idle_polls = 0;
    tcp_recved(pcb, p->tot_len);
    if (p->tot_len > sizeof(c->request) - 1 - c->length) {
        printf("[HTTP] rejected request exceeding %u bytes\n",
               (unsigned)(sizeof(c->request) - 1));
        pbuf_free(p);
        send_response(pcb, "413 Payload Too Large", "text/plain", "request too large", 17);
        return ERR_OK;
    }
    u16_t copied = pbuf_copy_partial(p, c->request + c->length, p->tot_len, 0);
    pbuf_free(p);
    if (copied == 0) return ERR_OK;
    if (copied > sizeof(c->request) - 1 - c->length) {
        tcp_abort(pcb);
        client_active = false;
        client.pcb = NULL;
        return ERR_ABRT;
    }
    c->length += copied;
    c->request[c->length] = '\0';
    char *headers_end = strstr(c->request, "\r\n\r\n");
    if (!headers_end) return ERR_OK;
    if (strncmp(c->request, "GET ", 4) == 0) {
        handle_request(pcb, c->request, c->length);
        return ERR_OK;
    }
    char *cl = (char *)find_header_ci(c->request, "content-length:");
    if (!cl) return ERR_OK;
    int content_length = atoi(cl + 15);
    if (content_length < 0 || content_length > HTTP_BODY_MAX) {
        send_response(pcb, "413 Payload Too Large", "text/plain", "body too large", 14);
        return ERR_OK;
    }
    unsigned int header_length = (unsigned int)(headers_end + 4 - c->request);
    if (c->length >= header_length + (unsigned int)content_length)
        handle_request(pcb, c->request, c->length);
    return ERR_OK;
}
static void client_error(void *arg, err_t err) {
    (void)arg; (void)err;
    client_active = false;
    client.pcb = NULL;
}
static err_t http_accept(void *arg, struct tcp_pcb *pcb, err_t err) {
    (void)arg;
    if (err != ERR_OK) return err;
    if (client_active) {
        printf("[HTTP] rejected concurrent client; single-client limit reached\n");
        tcp_abort(pcb);
        return ERR_ABRT;
    }
    memset(&client, 0, sizeof(client));
    client.pcb = pcb;
    client_active = true;
    tcp_arg(pcb, &client);
    tcp_recv(pcb, client_recv);
    tcp_err(pcb, client_error);
    tcp_poll(pcb, client_poll, 4);
    printf("[HTTP] client connected\n");
    return ERR_OK;
}
bool web_server_init(void) {
    cyw43_arch_enable_ap_mode(AP_SSID, AP_PASSWORD, CYW43_AUTH_WPA2_AES_PSK);
    ip_addr_t gateway, mask;
    IP4_ADDR(ip_2_ip4(&gateway), 192, 168, 4, 1);
    IP4_ADDR(ip_2_ip4(&mask), 255, 255, 255, 0);
    cyw43_arch_lwip_begin();
    /*
     * AP mode does not configure the interface's IPv4 address for this
     * application. Set it before starting DHCP or binding the HTTP server.
     */
    netif_set_addr(&cyw43_state.netif[CYW43_ITF_AP],
                   ip_2_ip4(&gateway), ip_2_ip4(&mask), ip_2_ip4(&gateway));
    if (!dhcp_server_init(&dhcp_server, &cyw43_state.netif[CYW43_ITF_AP],
                          &gateway, &mask)) {
        printf("[Wi-Fi] DHCP server initialization failed\n");
        cyw43_arch_lwip_end();
        return false;
    }
    http_listener = tcp_new_ip_type(IPADDR_TYPE_V4);
    if (!http_listener) {
        printf("[HTTP] TCP PCB allocation failed\n");
        dhcp_server_deinit(&dhcp_server);
        cyw43_arch_lwip_end();
        return false;
    }
    if (tcp_bind(http_listener, &gateway, 80) != ERR_OK) {
        printf("[HTTP] tcp_bind failed\n");
        tcp_close(http_listener);
        http_listener = NULL;
        dhcp_server_deinit(&dhcp_server);
        cyw43_arch_lwip_end();
        return false;
    }
    http_listener = tcp_listen_with_backlog(http_listener, 2);
    if (!http_listener) {
        printf("[HTTP] tcp_listen failed\n");
        dhcp_server_deinit(&dhcp_server);
        cyw43_arch_lwip_end();
        return false;
    }
    tcp_accept(http_listener, http_accept);
    cyw43_arch_lwip_end();
    printf("[Wi-Fi] AP ready: %s | panel: http://%s/\n", AP_SSID, AP_IP);
    printf("[HTTP] listening on TCP port 80; request buffer: %u bytes\n",
           (unsigned)(HTTP_BUFFER_SIZE - 1));
    return true;
}
bool web_server_take_command(char *out, unsigned int capacity) {
    if (!command_pending || !out || capacity == 0) return false;
    strncpy(out, pending_command, capacity - 1);
    out[capacity - 1] = '\0';
    command_pending = false;
    pending_command[0] = '\0';
    return true;
}
