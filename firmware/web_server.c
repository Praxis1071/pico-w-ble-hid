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
#include "pico/critical_section.h"
#include "lwip/tcp.h"
#include "lwip/ip4_addr.h"
#include "lwip/netif.h"
#include "dhcpserver.h"
#include "web_server.h"

#define AP_SSID "PicoW-BLE-HID"
#define AP_PASSWORD "pico-w-setup"
#define HTTP_BUFFER_SIZE 1536
#define HTTP_BODY_MAX 600
#define AP_IP "192.168.4.1"

static dhcp_server_t dhcp_server;
static struct tcp_pcb *http_listener;
static bool client_active;
static char pending_command[192];
static bool command_pending;
static bool command_processing;
static bool command_done;
static bool command_success;
static uint32_t command_sequence;
static critical_section_t command_lock;
/* Written by the BTstack run loop, read by lwIP IRQ callbacks. */
static volatile bool hid_ready_snapshot = false;

static const char page[] =
"<!doctype html><html lang='tr'><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'>"
"<meta name='theme-color' content='#10151d'><title>Pico W BLE HID</title><style>"
"*{box-sizing:border-box}body{margin:0;background:#10151d;color:#e8eef7;font:15px system-ui,sans-serif;display:grid;min-height:100vh;place-items:center;padding:20px}"
"main{width:min(100%,520px);background:#192330;border:1px solid #2b3b4d;border-radius:18px;padding:24px;box-shadow:0 18px 55px #0005}"
"h1{font-size:22px;margin:0 0 5px}p{color:#9aabc0;margin:5px 0 18px}.status{padding:10px;border-radius:9px;background:#111a25;margin:14px 0}"
"textarea{width:100%;background:#0f1721;color:#fff;border:1px solid #34465a;border-radius:9px;padding:12px;font:inherit;margin:6px 0 12px;min-height:90px;resize:vertical}"
"button{background:#2377d4;color:white;border:0;border-radius:9px;padding:11px 14px;font:inherit;font-weight:600;cursor:pointer;margin:4px}"
"button.secondary{background:#304154}.keys{display:grid;grid-template-columns:repeat(3,1fr);gap:5px}.hint{font-size:12px;color:#8497ad}"
"</style><main><h1>Pico W BLE HID</h1><p>Yerel klavye kontrolü · Türkçe Q</p>"
"<div class='status' id='status'>BLE durumu: kontrol ediliyor…</div>"
"<label for='text'>Metin (en fazla 90 karakter)</label><textarea id='text' maxlength='90' placeholder='Gönderilecek metni yaz…'></textarea>"
"<button onclick='sendText()'>Metni gönder</button><h3>Tuşlar</h3><div class='keys'>"
"<button class='secondary' onclick='sendKey(&quot;ESC&quot;)'>ESC</button><button class='secondary' onclick='sendKey(&quot;TAB&quot;)'>TAB</button><button class='secondary' onclick='sendKey(&quot;ENTER&quot;)'>ENTER</button>"
"<button class='secondary' onclick='sendKey(&quot;UP&quot;)'>↑</button><button class='secondary' onclick='sendKey(&quot;CTRL+L&quot;)'>CTRL+L</button><button class='secondary' onclick='sendKey(&quot;BACKSPACE&quot;)'>⌫</button>"
"<button class='secondary' onclick='sendKey(&quot;LEFT&quot;)'>←</button><button class='secondary' onclick='sendKey(&quot;DOWN&quot;)'>↓</button><button class='secondary' onclick='sendKey(&quot;RIGHT&quot;)'>→</button></div>"
"<p id='message' class='hint'>Yalnızca açıkça gönderdiğin metin ve tuşlar iletilir.</p></main>"
"<script>const $=id=>document.getElementById(id);let sending=false;let requestQueue=Promise.resolve();function serializedFetch(url,options){const task=requestQueue.then(async()=>{const response=await fetch(url,options);await response.clone().arrayBuffer();return response;});requestQueue=task.catch(()=>{});return task;}"
"async function request(action,value=''){const body=new URLSearchParams({action,value});return serializedFetch('/api',{method:'POST',headers:{'X-Pico-Request':'1','Content-Type':'application/x-www-form-urlencoded'},body});}"
"async function sendText(){const v=$('text').value;if(!v||v.length>90||!/^[\\x20-\\x7eçğıİöşüÇĞIÖŞÜ]+$/u.test(v)){$('message').textContent='Desteklenen ASCII/Türkçe Q karakterlerini kullan (en fazla 90).';return;}await send('text',v);}"
"async function sendKey(k){await send('key',k)}async function send(a,v){if(sending)return;sending=true;try{const r=await request(a,v);if(!r.ok){const detail=await r.text();$('message').textContent='Komut reddedildi: '+r.status+' '+detail;return;}const accepted=await r.json();for(let i=0;i<200;i++){await new Promise(resolve=>setTimeout(resolve,100));const s=await (await serializedFetch('/status',{cache:'no-store'})).json();if(s.id===accepted.id&&s.done){$('message').textContent=s.success?'BLE HID raporları yerel yığına iletildi; hedefte yazılması ayrıca doğrulanmalıdır.':'Firmware gönderimi tamamlayamadı; USB seri loglarını kontrol et.';return;}}$('message').textContent='Zaman aşımı; USB seri loglarında [WEB]/[HID] kayıtlarını kontrol et.';}catch(e){$('message').textContent='Bağlantı hatası.';}finally{sending=false;}}"
"async function refresh(){if(sending)return;try{const r=await serializedFetch('/status',{cache:'no-store'});if(!r.ok)throw Error();const s=await r.json();$('status').textContent='BLE HID: '+(s.ready?'Bağlantı hazır (gönderim ayrı doğrulanır)':'Hazır değil');}catch(e){$('status').textContent='BLE durumu alınamadı';}}"
"refresh();setInterval(refresh,3000);</script></html>";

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
static err_t client_poll(void *arg, struct tcp_pcb *pcb);
static void client_error(void *arg, err_t err);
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
            /* tcp_close can fail with ERR_MEM while queued data is pending.
             * Restore lifecycle callbacks so ACKs, errors or timeout can retry
             * the close and release the single-client slot. */
            tcp_arg(pcb, &client);
            tcp_sent(pcb, client_sent);
            tcp_poll(pcb, client_poll, 4);
            tcp_err(pcb, client_error);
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
    tcp_recv(pcb, NULL);
    tcp_sent(pcb, client_sent);
    flush_response(pcb);
}
static int hex_value(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
static bool form_value(const char *body, size_t body_len, const char *name,
                        char *out, size_t cap) {
    char key[20];
    int key_len = snprintf(key, sizeof(key), "%s=", name);
    if (key_len <= 0 || (size_t)key_len >= sizeof(key) || cap == 0) return false;

    size_t pos = 0;
    while (pos < body_len) {
        size_t pair_start = pos;
        while (pos < body_len && body[pos] != '&') pos++;
        size_t pair_len = pos - pair_start;
        if (pos < body_len) pos++;

        if (pair_len >= (size_t)key_len &&
            memcmp(body + pair_start, key, (size_t)key_len) == 0) {
            size_t i = pair_start + (size_t)key_len;
            size_t end = pair_start + pair_len;
            size_t used = 0;
            while (i < end) {
                char ch = body[i++];
                if (ch == '+') ch = ' ';
                else if (ch == '%') {
                    if (end - i < 2) return false;
                    int hi = hex_value(body[i]), lo = hex_value(body[i + 1]);
                    if (hi < 0 || lo < 0) return false;
                    ch = (char)((hi << 4) | lo);
                    i += 2;
                }
                if (ch == '\0' || (unsigned char)ch < 0x20 || used + 1 >= cap) return false;
                out[used++] = ch;
            }
            out[used] = '\0';
            return true;
        }
    }
    return false;
}

static bool header_name_equal(const char *start, size_t length, const char *name) {
    size_t n = strlen(name);
    if (length != n) return false;
    for (size_t i = 0; i < n; ++i) {
        if (tolower((unsigned char)start[i]) != tolower((unsigned char)name[i]))
            return false;
    }
    return true;
}

static bool header_value_equals(const char *request, const char *headers_end,
                                const char *name, const char *expected) {
    const char *line = strstr(request, "\r\n");
    bool found = false;
    if (!line) return false;
    line += 2;
    size_t expected_len = strlen(expected);
    while (line < headers_end) {
        const char *line_end = strstr(line, "\r\n");
        if (!line_end || line_end > headers_end) return false;
        const char *colon = memchr(line, ':', (size_t)(line_end - line));
        if (colon && header_name_equal(line, (size_t)(colon - line), name)) {
            if (found) return false;
            found = true;
            const char *value = colon + 1;
            const char *value_end = line_end;
            while (value < value_end && (*value == ' ' || *value == '\t')) value++;
            while (value_end > value && (value_end[-1] == ' ' || value_end[-1] == '\t')) value_end--;
            if ((size_t)(value_end - value) != expected_len ||
                memcmp(value, expected, expected_len) != 0) return false;
        }
        line = line_end + 2;
    }
    return found;
}

static bool ascii_equal_ci(const char *left, const char *right, size_t length) {
    for (size_t i = 0; i < length; ++i) {
        if (tolower((unsigned char)left[i]) != tolower((unsigned char)right[i]))
            return false;
    }
    return true;
}

static bool header_is_form_encoded(const char *request, const char *headers_end) {
    const char *line = strstr(request, "\r\n");
    bool found = false;
    static const char media_type[] = "application/x-www-form-urlencoded";
    if (!line) return false;
    line += 2;
    while (line < headers_end) {
        const char *line_end = strstr(line, "\r\n");
        if (!line_end || line_end > headers_end) return false;
        const char *colon = memchr(line, ':', (size_t)(line_end - line));
        if (colon && header_name_equal(line, (size_t)(colon - line), "content-type")) {
            if (found) return false;
            found = true;
            const char *value = colon + 1;
            const char *value_end = line_end;
            while (value < value_end && (*value == ' ' || *value == '\t')) value++;
            while (value_end > value && (value_end[-1] == ' ' || value_end[-1] == '\t')) value_end--;
            if ((size_t)(value_end - value) < sizeof(media_type) - 1 ||
                !ascii_equal_ci(value, media_type, sizeof(media_type) - 1)) return false;
            value += sizeof(media_type) - 1;
            while (value < value_end && (*value == ' ' || *value == '\t')) value++;
            if (value == value_end) continue;
            if (*value++ != ';') return false;
            while (value < value_end && (*value == ' ' || *value == '\t')) value++;
            if ((size_t)(value_end - value) < 7 ||
                !ascii_equal_ci(value, "charset", 7)) return false;
            value += 7;
            while (value < value_end && (*value == ' ' || *value == '\t')) value++;
            if (value == value_end || *value++ != '=') return false;
            while (value < value_end && (*value == ' ' || *value == '\t')) value++;
            if ((size_t)(value_end - value) != 5 ||
                !ascii_equal_ci(value, "utf-8", 5)) return false;
        }
        line = line_end + 2;
    }
    return found;
}

static bool header_is_present(const char *request, const char *headers_end,
                              const char *name) {
    const char *line = strstr(request, "\r\n");
    if (!line) return false;
    line += 2;
    while (line < headers_end) {
        const char *line_end = strstr(line, "\r\n");
        if (!line_end || line_end > headers_end) return false;
        const char *colon = memchr(line, ':', (size_t)(line_end - line));
        if (colon && header_name_equal(line, (size_t)(colon - line), name)) return true;
        line = line_end + 2;
    }
    return false;
}

static bool supported_key_name(const char *name) {
    static const char *const keys[] = {
        "ENTER", "ESC", "BACKSPACE", "TAB", "SPACE",
        "UP", "DOWN", "LEFT", "RIGHT", "CTRL+L"
    };
    for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i) {
        if (strcmp(name, keys[i]) == 0) return true;
    }
    return false;
}

static bool parse_content_length(const char *request, const char *headers_end,
                                 size_t *length_out) {
    const char *line = strstr(request, "\r\n");
    bool found = false;
    if (!line) return false;
    line += 2;
    while (line < headers_end) {
        const char *line_end = strstr(line, "\r\n");
        if (!line_end || line_end > headers_end) return false;
        const char *colon = memchr(line, ':', (size_t)(line_end - line));
        if (colon && header_name_equal(line, (size_t)(colon - line), "content-length")) {
            if (found) return false;
            found = true;
            const char *p = colon + 1;
            while (p < line_end && (*p == ' ' || *p == '\t')) p++;
            if (p == line_end) return false;
            size_t value = 0;
            for (; p < line_end; ++p) {
                if (*p < '0' || *p > '9') return false;
                unsigned digit = (unsigned)(*p - '0');
                if (value > (SIZE_MAX - digit) / 10) return false;
                value = value * 10 + digit;
            }
            *length_out = value;
        }
        line = line_end + 2;
    }
    return found;
}
static void handle_request(struct tcp_pcb *pcb, char *request, unsigned int length) {
    char *headers_end = strstr(request, "\r\n\r\n");
    if (!headers_end) {
        send_response(pcb, "400 Bad Request", "text/plain", "bad request", 11);
        return;
    }

    if (strncmp(request, "GET / HTTP/1.1\r\n", 16) == 0 ||
        strncmp(request, "GET / HTTP/1.0\r\n", 16) == 0) {
        send_response(pcb, "200 OK", "text/html; charset=utf-8", page, sizeof(page) - 1);
        return;
    }
    if (strncmp(request, "GET /status HTTP/1.1\r\n", 22) == 0 ||
        strncmp(request, "GET /status HTTP/1.0\r\n", 22) == 0) {
        char body[128];
        bool processing, done, success;
        uint32_t sequence;
        critical_section_enter_blocking(&command_lock);
        processing = command_processing;
        done = command_done;
        success = command_success;
        sequence = command_sequence;
        critical_section_exit(&command_lock);
        int n = snprintf(body, sizeof(body),
            "{\"ready\":%s,\"id\":%lu,\"processing\":%s,\"done\":%s,\"success\":%s}",
            hid_ready_snapshot ? "true" : "false", (unsigned long)sequence,
            processing ? "true" : "false", done ? "true" : "false",
            success ? "true" : "false");
        send_response(pcb, "200 OK", "application/json", body, (size_t)n);
        return;
    }
    if (strncmp(request, "POST /api HTTP/1.1\r\n", 20) != 0 &&
        strncmp(request, "POST /api HTTP/1.0\r\n", 20) != 0) {
        static const char not_found[] = "{\"error\":\"not found\"}";
        send_response(pcb, "404 Not Found", "application/json", not_found, sizeof(not_found) - 1);
        return;
    }

    /* Require a non-simple header to block cross-site HTML form posts. */
    if (!header_value_equals(request, headers_end, "x-pico-request", "1")) {
        send_response(pcb, "403 Forbidden", "text/plain", "missing local request header", 28);
        return;
    }

    size_t content_length = 0;
    if (header_is_present(request, headers_end, "transfer-encoding") ||
        !parse_content_length(request, headers_end, &content_length) ||
        content_length > HTTP_BODY_MAX) {
        send_response(pcb, "400 Bad Request", "text/plain", "invalid content length", 22);
        return;
    }
    if (!header_is_form_encoded(request, headers_end)) {
        send_response(pcb, "415 Unsupported Media Type", "text/plain", "unsupported content type", 24);
        return;
    }

    size_t header_length = (size_t)(headers_end + 4 - request);
    if (length < header_length || content_length != length - header_length) {
        send_response(pcb, "400 Bad Request", "text/plain", "incomplete or extra body", 24);
        return;
    }

    const char *body = headers_end + 4;
    char action[12] = {0}, value[192] = {0}, command[192] = {0};
    if (!form_value(body, content_length, "action", action, sizeof(action))) {
        send_response(pcb, "400 Bad Request", "text/plain", "invalid action", 14);
        return;
    }
    if (strcmp(action, "status") == 0) {
        char result[64];
        int n = snprintf(result, sizeof(result), "{\"ready\":%s}", hid_ready_snapshot ? "true" : "false");
        send_response(pcb, "200 OK", "application/json", result, (size_t)n);
        return;
    }
    if (!form_value(body, content_length, "value", value, sizeof(value))) {
        send_response(pcb, "400 Bad Request", "text/plain", "invalid value", 13);
        return;
    }
    if (strcmp(action, "text") == 0) {
        size_t value_len = strlen(value);
        if (value_len == 0 || value_len > 180 ||
            snprintf(command, sizeof(command), "TEXT %s", value) >= (int)sizeof(command)) {
            send_response(pcb, "400 Bad Request", "text/plain", "invalid text", 12);
            return;
        }
    } else if (strcmp(action, "key") == 0) {
        if (!supported_key_name(value) ||
            snprintf(command, sizeof(command), "KEY %s", value) >= (int)sizeof(command)) {
            send_response(pcb, "400 Bad Request", "text/plain", "invalid key", 11);
            return;
        }
    } else {
        send_response(pcb, "400 Bad Request", "text/plain", "unknown action", 14);
        return;
    }

    /* Readiness is checked by process_serial_command() in the BTstack run loop. */

    bool queued = false;
    uint32_t sequence = 0;
    critical_section_enter_blocking(&command_lock);
    if (!command_pending && !command_processing) {
        memcpy(pending_command, command, strlen(command) + 1);
        command_pending = true;
        command_processing = true;
        command_done = false;
        command_success = false;
        sequence = ++command_sequence;
        queued = true;
    }
    critical_section_exit(&command_lock);

    if (!queued) {
        send_response(pcb, "429 Too Many Requests", "text/plain", "busy; retry", 11);
        return;
    }
    char result[64];
    int result_len = snprintf(result, sizeof(result),
                              "{\"queued\":true,\"id\":%lu}",
                              (unsigned long)sequence);
    send_response(pcb, "202 Accepted", "application/json", result, (size_t)result_len);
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
    u16_t received_len = p->tot_len;
    u16_t copied = pbuf_copy_partial(p, c->request + c->length, received_len, 0);
    pbuf_free(p);
    if (copied != received_len) {
        tcp_abort(pcb);
        client_active = false;
        client.pcb = NULL;
        return ERR_ABRT;
    }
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

    size_t content_length = 0;
    if (!parse_content_length(c->request, headers_end, &content_length)) {
        send_response(pcb, "400 Bad Request", "text/plain", "missing or invalid content length", 33);
        return ERR_OK;
    }
    if (content_length > HTTP_BODY_MAX) {
        send_response(pcb, "413 Payload Too Large", "text/plain", "body too large", 14);
        return ERR_OK;
    }
    size_t header_length = (size_t)(headers_end + 4 - c->request);
    if (c->length >= header_length + content_length) {
        if (c->length != header_length + content_length) {
            send_response(pcb, "400 Bad Request", "text/plain", "extra request data", 18);
            return ERR_OK;
        }
        handle_request(pcb, c->request, c->length);
    }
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
    if (http_listener) tcp_accepted(http_listener);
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
    critical_section_init(&command_lock);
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
        tcp_abort(http_listener);
        http_listener = NULL;
        dhcp_server_deinit(&dhcp_server);
        cyw43_arch_lwip_end();
        return false;
    }
    struct tcp_pcb *bound_listener = http_listener;
    http_listener = tcp_listen_with_backlog(bound_listener, 2);
    if (!http_listener) {
        printf("[HTTP] tcp_listen failed\n");
        tcp_abort(bound_listener);
        dhcp_server_deinit(&dhcp_server);
        cyw43_arch_lwip_end();
        return false;
    }
    tcp_accept(http_listener, http_accept);
    cyw43_arch_lwip_end();
    printf("[Wi-Fi] AP ready: %s | WPA2 enabled | panel: http://%s/ (no second password)\n", AP_SSID, AP_IP);
    printf("[HTTP] listening on TCP port 80; request buffer: %u bytes\n",
           (unsigned)(HTTP_BUFFER_SIZE - 1));
    return true;
}
bool web_server_take_command(char *out, unsigned int capacity) {
    if (!out || capacity == 0) return false;
    bool available = false;
    critical_section_enter_blocking(&command_lock);
    if (command_pending) {
        size_t length = strlen(pending_command);
        if (length < capacity) {
            memcpy(out, pending_command, length + 1);
            pending_command[0] = '\0';
            command_pending = false;
            available = true;
        }
    }
    critical_section_exit(&command_lock);
    return available;
}

void web_server_command_complete(bool success) {
    critical_section_enter_blocking(&command_lock);
    command_processing = false;
    command_done = true;
    command_success = success;
    critical_section_exit(&command_lock);
}

void web_server_set_hid_ready(bool ready) {
    /* A naturally aligned bool is atomic on RP2040; volatile prevents stale cached reads. */
    hid_ready_snapshot = ready;
}
