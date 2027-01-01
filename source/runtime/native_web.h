/* native_web.h - asynchronous HTTP and WebSocket clients for Lua mods (tables `http`, `ws`; docs/MODS.md).
 *
 * Plain http:// and ws:// use non-blocking BSD/Winsock sockets on a detached host thread (same lifecycle/ownership
 * cleanup as native_net.h). wss:// and https:// use WinHTTP on Windows desktop only; other builds report a clear
 * platform-limit error at open (UWP stubs the whole API because plain sockets are unavailable). The runtime never
 * logs URLs, headers or bodies. Lua bindings build header blocks from tables and reject CR/LF injection. */
#ifndef MAD2_NATIVE_WEB_H
#define MAD2_NATIVE_WEB_H

#define MAD2_WEB_HTTP_MAX 4
#define MAD2_WEB_WS_MAX 4
#define MAD2_WEB_WS_MAX_FRAMES 128
#define MAD2_WEB_WS_MAX_OUT 64
#define MAD2_WEB_WS_MAX_MSG (1u << 20)
#define MAD2_WEB_HTTP_MAX_BODY (1u << 20)
#define MAD2_WEB_HTTP_MAX_HDRS 16384

#ifdef MAD2_UWP
static int mad2_web_http_open(const char *owner, const char *method, const char *url, const char *headers,
                              const char *body, size_t body_len, long long *out_id, char *err, size_t errn) {
    (void)owner; (void)method; (void)url; (void)headers; (void)body; (void)body_len; (void)out_id;
    snprintf(err, errn, "network sockets are not available in the UWP build"); return 0;
}
static int mad2_web_http_poll(long long id, int *done, int *status, char **body, char **error) {
    (void)id; *done = 1; *status = 0; *body = NULL; *error = strdup("network unavailable"); return 0;
}
static int mad2_web_http_close(long long id) { (void)id; return 0; }
static int mad2_web_http_active(void) { return 0; }
static int mad2_web_ws_open(const char *owner, const char *url, const char *headers, long long *out_id, char *err, size_t errn) {
    (void)owner; (void)url; (void)headers; (void)out_id;
    snprintf(err, errn, "network sockets are not available in the UWP build"); return 0;
}
static int mad2_web_ws_send(long long id, const char *data, size_t len, char *err, size_t errn) {
    (void)id; (void)data; (void)len; snprintf(err, errn, "network sockets are not available in the UWP build"); return 0;
}
static char *mad2_web_ws_take_frame(long long id) { (void)id; return NULL; }
static int mad2_web_ws_status(long long id, char *st, size_t n, char *err, size_t errn) {
    (void)id; if (st && n) snprintf(st, n, "closed"); if (err && errn) err[0] = 0; return 0;
}
static int mad2_web_ws_close(long long id) { (void)id; return 0; }
static int mad2_web_ws_active(void) { return 0; }
static int mad2_web_close_owner(const char *owner) { (void)owner; return 0; }
static long long mad2_web_stamp(void) { return 0; }
static void mad2_web_rollback_after(long long stamp) { (void)stamp; }
#else

#ifdef _WIN32
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <winhttp.h>
#define MAD2_WEB_WINHTTP 1
#endif
#include <ctype.h>

enum { MAD2_WEB_WS_CONNECTING = 0, MAD2_WEB_WS_OPEN = 1, MAD2_WEB_WS_CLOSED = 2, MAD2_WEB_WS_ERROR = 3 };
typedef struct { char *data; size_t len; } Mad2WebStr;

typedef struct {
    int in_use, done, closing;
    long long id;
    char owner[64];
    char method[16];
    char host[128];
    int port, secure;
    char path[1024];
    char *headers;
    char *req_body;
    size_t req_body_len;
    mad2_net_fd fd;
    int status;
    char *resp_body;
    size_t resp_len;
    char error[200];
    pthread_t th;
} Mad2WebHttp;

typedef struct {
    int in_use, done, closing, state;
    long long id;
    char owner[64];
    char host[128];
    int port, secure;
    char path[1024];
    char *headers;
    mad2_net_fd fd;
    char error[200];
    Mad2WebStr out[MAD2_WEB_WS_MAX_OUT];
    int out_head, out_count;
    size_t out_bytes;
    char *frames[MAD2_WEB_WS_MAX_FRAMES];
    int frame_head, frame_count, dropped;
    pthread_t th;
} Mad2WebWs;

static Mad2WebHttp mad2_web_http_s[MAD2_WEB_HTTP_MAX];
static Mad2WebWs mad2_web_ws_s[MAD2_WEB_WS_MAX];
static pthread_mutex_t mad2_web_mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t mad2_web_rng_mu = PTHREAD_MUTEX_INITIALIZER;
static long long mad2_web_next_id = 1;

static long long mad2_web_now_ms(void) {
#ifdef _WIN32
    return (long long)GetTickCount64();
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000ll + ts.tv_nsec / 1000000ll;
#endif
}
static int mad2_web_closing(int *flag) { return __atomic_load_n(flag, __ATOMIC_ACQUIRE) != 0; }
static void mad2_web_set_closing(int *flag) { __atomic_store_n(flag, 1, __ATOMIC_RELEASE); }
static void mad2_web_shutdown(mad2_net_fd fd) {
#ifdef _WIN32
    shutdown(fd, SD_BOTH);
#else
    shutdown(fd, SHUT_RDWR);
#endif
}
static int mad2_web_contains_ci(const char *hay, const char *needle) {
    size_t nl = strlen(needle);
    if (!nl) return 1;
    for (const char *p = hay; *p; p++) if (!strncasecmp(p, needle, nl)) return 1;
    return 0;
}

/* ---- URL parsing ---- */
static int mad2_web_parse_url(const char *url, int *secure, char *host, size_t hn, int *port, char *path, size_t pn, char *err, size_t errn) {
    if (!url || !*url || strlen(url) > 2048) { snprintf(err, errn, "bad url"); return 0; }
    const char *sep = strstr(url, "://");
    if (!sep) { snprintf(err, errn, "url needs http://, https://, ws:// or wss://"); return 0; }
    size_t sl = (size_t)(sep - url);
    int sec, defport;
    if (sl == 4 && !strncasecmp(url, "http", 4)) { sec = 0; defport = 80; }
    else if (sl == 5 && !strncasecmp(url, "https", 5)) { sec = 1; defport = 443; }
    else if (sl == 2 && !strncasecmp(url, "ws", 2)) { sec = 0; defport = 80; }
    else if (sl == 3 && !strncasecmp(url, "wss", 3)) { sec = 1; defport = 443; }
    else { snprintf(err, errn, "unsupported url scheme"); return 0; }
    const char *auth = sep + 3, *ae = auth;
    while (*ae && *ae != '/' && *ae != '?' && *ae != '#') ae++;
    if (ae == auth || memchr(auth, '@', (size_t)(ae - auth))) { snprintf(err, errn, "bad url host"); return 0; }
    const char *hp = auth, *he = ae, *pp = NULL, *pe = NULL;
    if (*hp == '[') {
        const char *rb = memchr(hp, ']', (size_t)(ae - hp));
        if (!rb) { snprintf(err, errn, "bad IPv6 host"); return 0; }
        hp++; he = rb;
        if (rb + 1 < ae) {
            if (rb[1] != ':') { snprintf(err, errn, "bad url host"); return 0; }
            pp = rb + 2; pe = ae;
        } else if (rb + 1 != ae) { snprintf(err, errn, "bad url host"); return 0; }
    } else {
        const char *colon = memchr(hp, ':', (size_t)(ae - hp));
        if (colon) { he = colon; pp = colon + 1; pe = ae; }
    }
    if (he <= hp || (size_t)(he - hp) >= hn) { snprintf(err, errn, "bad url host"); return 0; }
    for (const char *q = hp; q < he; q++) if ((unsigned char)*q <= 32 || *q == 127 || *q == '/' || *q == '?' || *q == '#') { snprintf(err, errn, "bad url host"); return 0; }
    memcpy(host, hp, (size_t)(he - hp)); host[he - hp] = 0;
    int prt = defport;
    if (pp) {
        if (pe <= pp) { snprintf(err, errn, "bad port"); return 0; }
        long v = 0;
        for (const char *q = pp; q < pe; q++) {
            if (!isdigit((unsigned char)*q)) { snprintf(err, errn, "bad port"); return 0; }
            v = v * 10 + (*q - '0');
            if (v > 65535) { snprintf(err, errn, "bad port"); return 0; }
        }
        if (v < 1) { snprintf(err, errn, "bad port"); return 0; }
        prt = (int)v;
    }
    if (*ae == '?') snprintf(path, pn, "/%s", ae);
    else if (*ae == '/') snprintf(path, pn, "%s", ae);
    else if (*ae == 0 || *ae == '#') snprintf(path, pn, "/");
    else { snprintf(err, errn, "bad url"); return 0; }
    if (strlen(path) + 1 >= pn) { snprintf(err, errn, "url path too long"); return 0; }
    for (const char *q = path; *q; q++) if ((unsigned char)*q < 33 || *q == 127) { snprintf(err, errn, "bad url path"); return 0; }
    *secure = sec; *port = prt;
    return 1;
}

/* ---- base64, SHA-1 and a small RNG for WebSocket frames ---- */
static void mad2_web_b64(const unsigned char *in, size_t n, char *out) {
    static const char tbl[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t i = 0, o = 0;
    while (i + 2 < n) {
        unsigned v = (unsigned)in[i] << 16 | (unsigned)in[i + 1] << 8 | in[i + 2];
        out[o++] = tbl[(v >> 18) & 63]; out[o++] = tbl[(v >> 12) & 63]; out[o++] = tbl[(v >> 6) & 63]; out[o++] = tbl[v & 63];
        i += 3;
    }
    if (i < n) {
        unsigned v = (unsigned)in[i] << 16; out[o++] = tbl[(v >> 18) & 63];
        if (i + 1 < n) { v |= (unsigned)in[i + 1] << 8; out[o++] = tbl[(v >> 12) & 63]; out[o++] = tbl[(v >> 6) & 63]; out[o++] = '='; }
        else { out[o++] = tbl[(v >> 12) & 63]; out[o++] = '='; out[o++] = '='; }
    }
    out[o] = 0;
}
static uint32_t mad2_web_rol(uint32_t v, int n) { return (v << n) | (v >> (32 - n)); }
static void mad2_web_sha1_block(uint32_t h[5], const unsigned char *p) {
    uint32_t w[80];
    for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[i * 4] << 24 | (uint32_t)p[i * 4 + 1] << 16 | (uint32_t)p[i * 4 + 2] << 8 | p[i * 4 + 3];
    for (int i = 16; i < 80; i++) w[i] = mad2_web_rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
    for (int i = 0; i < 80; i++) {
        uint32_t f, k;
        if (i < 20) { f = (b & c) | ((~b) & d); k = 0x5a827999u; }
        else if (i < 40) { f = b ^ c ^ d; k = 0x6ed9eba1u; }
        else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8f1bbcdcu; }
        else { f = b ^ c ^ d; k = 0xca62c1d6u; }
        uint32_t t = mad2_web_rol(a, 5) + f + e + k + w[i];
        e = d; d = c; c = mad2_web_rol(b, 30); b = a; a = t;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
}
static void mad2_web_sha1(const unsigned char *data, size_t n, unsigned char out[20]) {
    uint32_t h[5] = { 0x67452301u, 0xefcdab89u, 0x98badcfeu, 0x10325476u, 0xc3d2e1f0u };
    size_t i = 0;
    for (; i + 64 <= n; i += 64) mad2_web_sha1_block(h, data + i);
    unsigned char buf[128];
    size_t r = n - i; memcpy(buf, data + i, r); buf[r++] = 0x80;
    if (r > 56) { memset(buf + r, 0, 64 - r); mad2_web_sha1_block(h, buf); r = 0; }
    memset(buf + r, 0, 56 - r);
    uint64_t bits = (uint64_t)n * 8;
    for (int k = 7; k >= 0; k--) buf[56 + (7 - k)] = (unsigned char)(bits >> (k * 8));
    mad2_web_sha1_block(h, buf);
    for (int k = 0; k < 5; k++) { out[k * 4] = (unsigned char)(h[k] >> 24); out[k * 4 + 1] = (unsigned char)(h[k] >> 16); out[k * 4 + 2] = (unsigned char)(h[k] >> 8); out[k * 4 + 3] = (unsigned char)h[k]; }
}
static uint32_t mad2_web_rng_state = 0x9e3779b9u;
static void mad2_web_rand(unsigned char *out, size_t n) {
    pthread_mutex_lock(&mad2_web_rng_mu);
    if (!mad2_web_rng_state) mad2_web_rng_state = (uint32_t)mad2_web_now_ms() ^ 0x5bd1e995u;
    for (size_t i = 0; i < n; i++) {
        uint32_t x = mad2_web_rng_state;
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        mad2_web_rng_state = x;
        out[i] = (unsigned char)(x >> 16);
    }
    pthread_mutex_unlock(&mad2_web_rng_mu);
}

/* ---- plain socket helpers (http/ws on all non-UWP builds) ---- */
static int mad2_web_http_publish(void *ctx, mad2_net_fd fd) { Mad2WebHttp *c = ctx; pthread_mutex_lock(&mad2_web_mu); int ok = !mad2_web_closing(&c->closing); if (ok) c->fd = fd; pthread_mutex_unlock(&mad2_web_mu); return ok; }
static int mad2_web_ws_publish(void *ctx, mad2_net_fd fd) { Mad2WebWs *c = ctx; pthread_mutex_lock(&mad2_web_mu); int ok = !mad2_web_closing(&c->closing); if (ok) c->fd = fd; pthread_mutex_unlock(&mad2_web_mu); return ok; }
static mad2_net_fd mad2_web_connect(const char *host, int port, int *closing, int (*publish)(void *, mad2_net_fd), void *ctx, char *err, size_t errn) {
    char portbuf[16]; snprintf(portbuf, sizeof portbuf, "%d", port);
    struct addrinfo hints, *res = NULL;
    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_UNSPEC; hints.ai_socktype = SOCK_STREAM; hints.ai_protocol = IPPROTO_TCP;
    int gr = getaddrinfo(host, portbuf, &hints, &res);
    if (gr != 0 || !res) { snprintf(err, errn, "cannot resolve host: %s", gr ? gai_strerror(gr) : "no address"); return MAD2_NET_BAD; }
    mad2_net_fd out = MAD2_NET_BAD;
    for (struct addrinfo *ai = res; ai && out == MAD2_NET_BAD; ai = ai->ai_next) {
        if (mad2_web_closing(closing)) break;
        mad2_net_fd s = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (s == MAD2_NET_BAD) continue;
        if (!mad2_net_set_nonblock(s)) { mad2_net_os_error(err, errn, "socket setup failed"); mad2_net_closesock(s); continue; }
        int cr = connect(s, ai->ai_addr, (int)ai->ai_addrlen);
        int ok = 0;
        if (cr == 0) ok = 1;
        else if (mad2_net_wouldblock()) {
            long long deadline = mad2_web_now_ms() + 10000;
            while (mad2_web_now_ms() < deadline && !mad2_web_closing(closing)) {
                int wr = mad2_net_wait_fd(s, 1, 50);
                if (wr > 0) {
                    int soerr = 0; socklen_t sl = sizeof soerr;
                    if (getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&soerr, &sl) == 0 && soerr == 0) ok = 1;
                    else if (soerr) snprintf(err, errn, "connect failed (%s)", strerror(soerr));
                    break;
                }
                if (wr < 0) { mad2_net_os_error(err, errn, "connect failed"); break; }
            }
            if (!ok && !err[0]) snprintf(err, errn, "connect timed out");
        } else mad2_net_os_error(err, errn, "connect failed");
        if (ok) {
            if (!publish(ctx, s)) { mad2_net_closesock(s); break; }
            out = s;
            break;
        }
        mad2_net_closesock(s);
        if (mad2_web_closing(closing)) break;
    }
    freeaddrinfo(res);
    if (out == MAD2_NET_BAD && !err[0]) snprintf(err, errn, "connect failed");
    return out;
}
static int mad2_web_wait_readable(mad2_net_fd fd, int want_write, int *closing, int timeout_ms) {
    long long deadline = mad2_web_now_ms() + timeout_ms;
    for (;;) {
        if (mad2_web_closing(closing)) return -2;
        long long left = deadline - mad2_web_now_ms();
        if (left <= 0) return 0;
        int ms = left > 100 ? 100 : (int)left;
        int r = mad2_net_wait_fd(fd, want_write, ms);
        if (r > 0) return 1;
        if (r < 0) {
#ifndef _WIN32
            if (errno == EINTR) continue;
#endif
            return -1;
        }
    }
}
static int mad2_web_send_all(mad2_net_fd fd, const char *data, size_t len, int *closing, int timeout_ms, char *err, size_t errn) {
    long long deadline = mad2_web_now_ms() + timeout_ms;
    size_t off = 0;
    while (off < len) {
        if (mad2_web_closing(closing)) return -1;
        int n = mad2_net_send_raw(fd, data + off, len - off);
        if (n > 0) { off += (size_t)n; continue; }
        if (n < 0 && mad2_net_wouldblock()) {
            long long left = deadline - mad2_web_now_ms();
            if (left <= 0) { snprintf(err, errn, "send timed out"); return -1; }
            int r = mad2_web_wait_readable(fd, 1, closing, (int)(left > 1000 ? 1000 : left));
            if (r > 0 || r == -2 || mad2_web_closing(closing)) continue;
            if (r == 0) continue;
            mad2_net_os_error(err, errn, "send failed");
            return -1;
        }
        mad2_net_os_error(err, errn, "send failed");
        return -1;
    }
    return 0;
}
/* >0 bytes, 0 EOF, -1 error/timeout, -2 closing */
static int mad2_web_recv(mad2_net_fd fd, char *buf, size_t cap, int *closing, int timeout_ms, char *err, size_t errn) {
    int w = mad2_web_wait_readable(fd, 0, closing, timeout_ms);
    if (w == -2) return -2;
    if (w == 0) { snprintf(err, errn, "receive timed out"); return -1; }
    if (w < 0) { mad2_net_os_error(err, errn, "receive failed"); return -1; }
    int n = mad2_net_recv_raw(fd, buf, cap);
    if (n > 0) return n;
    if (n == 0) return 0;
    if (mad2_net_wouldblock()) return -1;
    mad2_net_os_error(err, errn, "receive failed");
    return -1;
}

/* ---- HTTP plain worker ---- */
static int mad2_web_find_header(const char *hdrs, const char *name, char *out, size_t n) {
    size_t nl = strlen(name);
    const char *p = hdrs;
    while (p && *p) {
        const char *e = strstr(p, "\r\n");
        if (!e) e = p + strlen(p);
        if ((size_t)(e - p) > nl && !strncasecmp(p, name, nl) && p[nl] == ':') {
            const char *v = p + nl + 1;
            while (v < e && (*v == ' ' || *v == '\t')) v++;
            size_t l = (size_t)(e - v);
            if (l >= n) l = n - 1;
            memcpy(out, v, l); out[l] = 0;
            return 1;
        }
        p = *e ? e + 2 : e;
    }
    return 0;
}
static void mad2_web_http_finish(Mad2WebHttp *c, int status, char *body, size_t blen, const char *err) {
    pthread_mutex_lock(&mad2_web_mu);
    if (c->fd != MAD2_NET_BAD) { mad2_net_closesock(c->fd); c->fd = MAD2_NET_BAD; }
    if (mad2_web_closing(&c->closing)) {
        free(c->headers); free(c->req_body); free(body); free(c->resp_body);
        memset(c, 0, sizeof *c); c->fd = MAD2_NET_BAD;
    } else {
        c->status = status;
        free(c->resp_body); c->resp_body = body; c->resp_len = blen;
        snprintf(c->error, sizeof c->error, "%s", err ? err : "");
        c->done = 1;
    }
    pthread_mutex_unlock(&mad2_web_mu);
}
static void *mad2_web_http_plain_worker(void *arg) {
    Mad2WebHttp *c = (Mad2WebHttp *)arg;
    char method[16], host[128], path[1024], err[200] = "";
    int port, secure;
    pthread_mutex_lock(&mad2_web_mu);
    snprintf(method, sizeof method, "%s", c->method);
    snprintf(host, sizeof host, "%s", c->host);
    snprintf(path, sizeof path, "%s", c->path);
    port = c->port; secure = c->secure;
    char *headers = strdup(c->headers ? c->headers : "");
    char *body = c->req_body; size_t body_len = c->req_body_len; c->req_body = NULL;
    pthread_mutex_unlock(&mad2_web_mu);
    if (!headers) { free(body); mad2_web_http_finish(c, 0, NULL, 0, "out of memory"); return NULL; }
    (void)secure;
    mad2_net_fd fd = mad2_web_connect(host, port, &c->closing, mad2_web_http_publish, c, err, sizeof err);
    if (fd == MAD2_NET_BAD) { free(headers); free(body); mad2_web_http_finish(c, 0, NULL, 0, mad2_web_closing(&c->closing) ? "" : err); return NULL; }
    int has_host = 0, has_conn = 0, has_len = 0;
    for (const char *p = headers; *p;) {
        const char *e = strstr(p, "\r\n"); if (!e) e = p + strlen(p);
        if ((size_t)(e - p) > 5 && !strncasecmp(p, "host:", 5)) has_host = 1;
        if ((size_t)(e - p) > 11 && !strncasecmp(p, "connection:", 11)) has_conn = 1;
        if ((size_t)(e - p) > 15 && !strncasecmp(p, "content-length:", 15)) has_len = 1;
        p = *e ? e + 2 : e;
    }
    size_t need = 256 + strlen(method) + strlen(path) + strlen(host) + strlen(headers) + body_len;
    char *req = (char *)malloc(need);
    if (!req) { free(headers); free(body); mad2_net_closesock(fd); mad2_web_http_finish(c, 0, NULL, 0, "out of memory"); return NULL; }
    size_t at = 0;
    at += (size_t)snprintf(req + at, need - at, "%s %s HTTP/1.1\r\n", method, path);
    if (port == (secure ? 443 : 80)) at += (size_t)snprintf(req + at, need - at, "Host: %s\r\n", host);
    else at += (size_t)snprintf(req + at, need - at, "Host: %s:%d\r\n", host, port);
    if (!has_conn) at += (size_t)snprintf(req + at, need - at, "Connection: close\r\n");
    if (!has_len && (body_len || (strcmp(method, "GET") && strcmp(method, "HEAD"))))
        at += (size_t)snprintf(req + at, need - at, "Content-Length: %zu\r\n", body_len);
    if (headers && *headers) at += (size_t)snprintf(req + at, need - at, "%s", headers);
    at += (size_t)snprintf(req + at, need - at, "\r\n");
    if (body_len && body) { memcpy(req + at, body, body_len); at += body_len; }
    free(headers); free(body);
    if (mad2_web_send_all(fd, req, at, &c->closing, 15000, err, sizeof err) < 0) {
        free(req); mad2_web_http_finish(c, 0, NULL, 0, mad2_web_closing(&c->closing) ? "" : err); return NULL;
    }
    free(req);
    size_t hcap = 65536, hlen = 0;
    char *hbuf = (char *)malloc(hcap);
    if (!hbuf) { mad2_web_http_finish(c, 0, NULL, 0, "out of memory"); return NULL; }
    long long deadline = mad2_web_now_ms() + 30000;
    char *hend = NULL;
    while (!hend) {
        int left = (int)(deadline - mad2_web_now_ms());
        if (left <= 0) { snprintf(err, sizeof err, "response timed out"); break; }
        if (hlen > hcap - 4096) { snprintf(err, sizeof err, "response headers too large"); break; }
        int n = mad2_web_recv(fd, hbuf + hlen, hcap - 1 - hlen, &c->closing, left > 5000 ? 5000 : left, err, sizeof err);
        if (n == -2) break;
        if (n <= 0) { if (!err[0]) snprintf(err, sizeof err, "connection closed before response"); break; }
        hlen += (size_t)n; hbuf[hlen] = 0;
        hend = strstr(hbuf, "\r\n\r\n");
    }
    int status = 0; char *resp_body = NULL; size_t resp_len = 0;
    if (hend) {
        int major = 0, minor = 0;
        if (sscanf(hbuf, "HTTP/%d.%d %d", &major, &minor, &status) != 3 || status < 100 || status > 599) {
            snprintf(err, sizeof err, "bad HTTP status line"); status = 0;
        } else {
            size_t body_off = (size_t)(hend + 4 - hbuf);
            char *hdr = strstr(hbuf, "\r\n");
            char clen[32] = "", tenc[64] = "", conn[32] = "";
            *hend = 0;
            if (hdr) hdr += 2;
            if (hdr) {
                mad2_web_find_header(hdr, "Content-Length", clen, sizeof clen);
                mad2_web_find_header(hdr, "Transfer-Encoding", tenc, sizeof tenc);
                mad2_web_find_header(hdr, "Connection", conn, sizeof conn);
            }
            size_t cap = MAD2_WEB_HTTP_MAX_BODY;
            unsigned char *bb = (unsigned char *)calloc(1, 1);
            size_t blen = 0; int bok = bb != NULL;
            if (!bok) snprintf(err, sizeof err, "out of memory");
            else if (mad2_web_contains_ci(tenc, "chunked")) {
                size_t ccap = hcap, cl = hlen - body_off, coff = 0;
                unsigned char *cbuf = (unsigned char *)malloc(ccap);
                if (!cbuf) { snprintf(err, sizeof err, "out of memory"); bok = 0; }
                else {
                    if (cl) memcpy(cbuf, hbuf + body_off, cl);
                    cbuf[cl] = 0;
                    for (;;) {
                        char *line_end = NULL;
                        for (;;) {
                            for (size_t i = coff; i + 1 < cl; i++) if (cbuf[i] == '\r' && cbuf[i + 1] == '\n') { line_end = (char *)cbuf + i; break; }
                            if (line_end) break;
                            int left = (int)(deadline - mad2_web_now_ms());
                            if (left <= 0) { snprintf(err, sizeof err, "response timed out"); bok = 0; break; }
                            if (cl + 4096 > ccap) { if (ccap >= 4 * 1024 * 1024) { snprintf(err, sizeof err, "chunked response too large"); bok = 0; break; } ccap *= 2; unsigned char *q = (unsigned char *)realloc(cbuf, ccap); if (!q) { snprintf(err, sizeof err, "out of memory"); bok = 0; break; } cbuf = q; }
                            int n = mad2_web_recv(fd, (char *)cbuf + cl, ccap - cl - 1, &c->closing, left > 5000 ? 5000 : left, err, sizeof err);
                            if (n == -2) { bok = 0; break; }
                            if (n <= 0) { if (!err[0]) snprintf(err, sizeof err, "connection closed in chunked body"); bok = 0; break; }
                            cl += (size_t)n; cbuf[cl] = 0;
                        }
                        if (!bok) break;
                        char *ep = NULL; unsigned long long sz = strtoull((char *)cbuf + coff, &ep, 16);
                        if (ep == (char *)cbuf + coff) { snprintf(err, sizeof err, "bad chunk size"); bok = 0; break; }
                        if (sz == 0) break;
                        if (blen + sz > cap) { snprintf(err, sizeof err, "response body too large"); bok = 0; break; }
                        coff = (size_t)(line_end - (char *)cbuf) + 2;
                        while (cl < coff + sz + 2) {
                            int left = (int)(deadline - mad2_web_now_ms());
                            if (left <= 0) { snprintf(err, sizeof err, "response timed out"); bok = 0; break; }
                            if (cl + 4096 > ccap) { if (ccap >= 4 * 1024 * 1024) { snprintf(err, sizeof err, "chunked response too large"); bok = 0; break; } ccap *= 2; unsigned char *q = (unsigned char *)realloc(cbuf, ccap); if (!q) { snprintf(err, sizeof err, "out of memory"); bok = 0; break; } cbuf = q; }
                            int n = mad2_web_recv(fd, (char *)cbuf + cl, ccap - cl - 1, &c->closing, left > 5000 ? 5000 : left, err, sizeof err);
                            if (n == -2) { bok = 0; break; }
                            if (n <= 0) { if (!err[0]) snprintf(err, sizeof err, "connection closed in chunked body"); bok = 0; break; }
                            cl += (size_t)n; cbuf[cl] = 0;
                        }
                        if (!bok) break;
                        unsigned char *nb = (unsigned char *)realloc(bb, blen + (size_t)sz + 1);
                        if (!nb) { snprintf(err, sizeof err, "out of memory"); bok = 0; break; }
                        bb = nb; memcpy(bb + blen, cbuf + coff, (size_t)sz); blen += (size_t)sz; bb[blen] = 0;
                        coff += (size_t)sz + 2;
                    }
                    free(cbuf);
                }
            } else if (clen[0]) {
                unsigned long long want = strtoull(clen, NULL, 10);
                if (want > cap) { snprintf(err, sizeof err, "response body too large"); bok = 0; }
                else if (want > 0) {
                    unsigned char *nb = (unsigned char *)realloc(bb, (size_t)want + 1);
                    if (!nb) { snprintf(err, sizeof err, "out of memory"); bok = 0; }
                    else {
                        bb = nb;
                        size_t have = hlen - body_off; if (have > want) have = (size_t)want;
                        memcpy(bb, hbuf + body_off, have); blen = have;
                        while (bok && blen < (size_t)want) {
                            int left = (int)(deadline - mad2_web_now_ms());
                            if (left <= 0) { snprintf(err, sizeof err, "response timed out"); bok = 0; break; }
                            int n = mad2_web_recv(fd, (char *)bb + blen, (size_t)want - blen, &c->closing, left > 5000 ? 5000 : left, err, sizeof err);
                            if (n == -2) { bok = 0; break; }
                            if (n <= 0) { if (!err[0]) snprintf(err, sizeof err, "connection closed in body"); bok = 0; break; }
                            blen += (size_t)n;
                        }
                        bb[blen] = 0;
                    }
                }
            } else {
                size_t have = hlen - body_off;
                if (have > cap) { snprintf(err, sizeof err, "response body too large"); bok = 0; }
                else {
                    unsigned char *nb = (unsigned char *)realloc(bb, have + 1);
                    if (!nb) { snprintf(err, sizeof err, "out of memory"); bok = 0; }
                    else {
                        bb = nb; memcpy(bb, hbuf + body_off, have); blen = have; bb[blen] = 0;
                        for (;;) {
                            if (blen >= cap) { snprintf(err, sizeof err, "response body too large"); bok = 0; break; }
                            int n = mad2_web_recv(fd, (char *)bb + blen, cap - blen, &c->closing, 5000, err, sizeof err);
                            if (n == -2) { bok = 0; break; }
                            if (n == 0) break;
                            if (n < 0) { if (strstr(err, "timed out")) { err[0] = 0; break; } bok = 0; break; }
                            blen += (size_t)n;
                        }
                    }
                }
            }
            if (bok) { resp_body = (char *)bb; resp_len = blen; }
            else { free(bb); status = 0; }
        }
    } else if (!err[0]) snprintf(err, sizeof err, "incomplete HTTP response");
    free(hbuf);
    if (mad2_web_closing(&c->closing)) { free(resp_body); mad2_web_http_finish(c, 0, NULL, 0, ""); return NULL; }
    mad2_web_http_finish(c, status, resp_body, resp_len, err);
    return NULL;
}

/* ---- WebSocket plain worker ---- */
static void mad2_web_ws_exit(Mad2WebWs *c, int state, const char *err) {
    pthread_mutex_lock(&mad2_web_mu);
    if (c->fd != MAD2_NET_BAD) { mad2_net_closesock(c->fd); c->fd = MAD2_NET_BAD; }
    if (mad2_web_closing(&c->closing)) {
        for (int i = 0; i < MAD2_WEB_WS_MAX_FRAMES; i++) { free(c->frames[i]); c->frames[i] = NULL; }
        for (int i = 0; i < MAD2_WEB_WS_MAX_OUT; i++) { free(c->out[i].data); c->out[i].data = NULL; }
        free(c->headers);
        memset(c, 0, sizeof *c); c->fd = MAD2_NET_BAD;
    } else {
        if (c->state == MAD2_WEB_WS_CONNECTING || c->state == MAD2_WEB_WS_OPEN) c->state = state;
        if (err && *err) snprintf(c->error, sizeof c->error, "%s", err);
        for (int i = 0; i < MAD2_WEB_WS_MAX_OUT; i++) { free(c->out[i].data); c->out[i].data = NULL; }
        c->out_head = c->out_count = 0; c->out_bytes = 0;
        c->done = 1;
    }
    pthread_mutex_unlock(&mad2_web_mu);
}
static int mad2_web_ws_push_frame(Mad2WebWs *c, const char *data, size_t len) {
    if (len > MAD2_WEB_WS_MAX_MSG) return 0;
    char *s = (char *)malloc(len + 1);
    if (!s) return 0;
    memcpy(s, data, len); s[len] = 0;
    pthread_mutex_lock(&mad2_web_mu);
    if (c->frame_count >= MAD2_WEB_WS_MAX_FRAMES) {
        free(c->frames[c->frame_head]);
        c->frames[c->frame_head] = NULL;
        c->frame_head = (c->frame_head + 1) % MAD2_WEB_WS_MAX_FRAMES;
        c->frame_count--; c->dropped++;
    }
    int idx = (c->frame_head + c->frame_count) % MAD2_WEB_WS_MAX_FRAMES;
    c->frames[idx] = s; c->frame_count++;
    pthread_mutex_unlock(&mad2_web_mu);
    return 1;
}
static char *mad2_web_ws_pop_out(Mad2WebWs *c, size_t *len) {
    pthread_mutex_lock(&mad2_web_mu);
    if (c->out_count <= 0) { pthread_mutex_unlock(&mad2_web_mu); return NULL; }
    Mad2WebStr m = c->out[c->out_head];
    c->out_head = (c->out_head + 1) % MAD2_WEB_WS_MAX_OUT;
    c->out_count--; c->out_bytes -= m.len;
    pthread_mutex_unlock(&mad2_web_mu);
    *len = m.len;
    return m.data;
}
static int mad2_web_ws_frame_append(unsigned char **buf, size_t *len, size_t *cap, int opcode, int fin,
                                    const unsigned char *payload, size_t plen, int mask, unsigned char *maskkey) {
    size_t hl = 2;
    if (plen >= 126 && plen <= 65535) hl += 2;
    else if (plen > 65535) hl += 8;
    if (mask) hl += 4;
    if (*len + hl + plen > *cap) {
        size_t nc = *cap ? *cap : 4096;
        while (nc < *len + hl + plen) nc *= 2;
        unsigned char *q = (unsigned char *)realloc(*buf, nc);
        if (!q) return 0;
        *buf = q; *cap = nc;
    }
    unsigned char *p = *buf + *len;
    p[0] = (unsigned char)((fin ? 0x80 : 0) | (opcode & 0x0f));
    unsigned char mk = mask ? 0x80 : 0;
    if (plen < 126) { p[1] = (unsigned char)(mk | plen); p += 2; }
    else if (plen <= 65535) { p[1] = (unsigned char)(mk | 126); p[2] = (unsigned char)(plen >> 8); p[3] = (unsigned char)plen; p += 4; }
    else { p[1] = (unsigned char)(mk | 127); for (int i = 0; i < 8; i++) p[2 + i] = (unsigned char)(plen >> ((7 - i) * 8)); p += 10; }
    if (mask) { memcpy(p, maskkey, 4); p += 4; }
    for (size_t i = 0; i < plen; i++) p[i] = mask ? (unsigned char)(payload[i] ^ maskkey[i & 3]) : payload[i];
    *len += hl + plen;
    return 1;
}
static void *mad2_web_ws_plain_worker(void *arg) {
    Mad2WebWs *c = (Mad2WebWs *)arg;
    char host[128], path[1024], err[200] = "";
    int port;
    pthread_mutex_lock(&mad2_web_mu);
    snprintf(host, sizeof host, "%s", c->host);
    snprintf(path, sizeof path, "%s", c->path);
    port = c->port;
    char *headers = strdup(c->headers ? c->headers : "");
    pthread_mutex_unlock(&mad2_web_mu);
    if (!headers) { mad2_web_ws_exit(c, MAD2_WEB_WS_ERROR, "out of memory"); return NULL; }
    mad2_net_fd fd = mad2_web_connect(host, port, &c->closing, mad2_web_ws_publish, c, err, sizeof err);
    if (fd == MAD2_NET_BAD) { free(headers); mad2_web_ws_exit(c, MAD2_WEB_WS_ERROR, mad2_web_closing(&c->closing) ? "" : err); return NULL; }
    unsigned char keyraw[16]; char keyb64[32];
    mad2_web_rand(keyraw, sizeof keyraw);
    mad2_web_b64(keyraw, sizeof keyraw, keyb64);
    size_t rcap = 1024 + strlen(path) + strlen(host) + strlen(headers);
    char *req = (char *)malloc(rcap);
    if (!req) { free(headers); mad2_web_ws_exit(c, MAD2_WEB_WS_ERROR, "out of memory"); return NULL; }
    int rn = snprintf(req, rcap,
        "GET %s HTTP/1.1\r\nHost: %s:%d\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: %s\r\nSec-WebSocket-Version: 13\r\n%s\r\n",
        path, host, port, keyb64, headers);
    free(headers);
    if (rn < 0 || (size_t)rn >= rcap) { free(req); mad2_web_ws_exit(c, MAD2_WEB_WS_ERROR, "handshake request too large"); return NULL; }
    if (mad2_web_send_all(fd, req, (size_t)rn, &c->closing, 15000, err, sizeof err) < 0) {
        free(req); mad2_web_ws_exit(c, MAD2_WEB_WS_ERROR, mad2_web_closing(&c->closing) ? "" : err); return NULL;
    }
    free(req);
    size_t hcap = 65536, hlen = 0;
    char *hbuf = (char *)malloc(hcap);
    if (!hbuf) { mad2_web_ws_exit(c, MAD2_WEB_WS_ERROR, "out of memory"); return NULL; }
    char *hend = NULL;
    long long deadline = mad2_web_now_ms() + 15000;
    while (!hend) {
        int left = (int)(deadline - mad2_web_now_ms());
        if (left <= 0) { snprintf(err, sizeof err, "handshake timed out"); break; }
        if (hlen > hcap - 4096) { snprintf(err, sizeof err, "handshake response too large"); break; }
        int n = mad2_web_recv(fd, hbuf + hlen, hcap - 1 - hlen, &c->closing, left > 3000 ? 3000 : left, err, sizeof err);
        if (n == -2) break;
        if (n <= 0) { if (!err[0]) snprintf(err, sizeof err, "connection closed during handshake"); break; }
        hlen += (size_t)n; hbuf[hlen] = 0;
        hend = strstr(hbuf, "\r\n\r\n");
    }
    char accept[64] = ""; int status = 0;
    if (hend) {
        if (sscanf(hbuf, "HTTP/%*d.%*d %d", &status) == 1 && status == 101) {
            char *hdr = strstr(hbuf, "\r\n");
            if (hdr) mad2_web_find_header(hdr + 2, "Sec-WebSocket-Accept", accept, sizeof accept);
            char cat[128]; snprintf(cat, sizeof cat, "%s258EAFA5-E914-47DA-95CA-C5AB0DC85B11", keyb64);
            unsigned char digest[20]; char expect[32];
            mad2_web_sha1((const unsigned char *)cat, strlen(cat), digest);
            mad2_web_b64(digest, 20, expect);
            if (strcmp(accept, expect)) snprintf(err, sizeof err, "handshake accept mismatch");
        } else snprintf(err, sizeof err, "WebSocket upgrade failed");
    } else if (!err[0]) snprintf(err, sizeof err, "incomplete WebSocket handshake");
    if (err[0]) { free(hbuf); mad2_web_ws_exit(c, MAD2_WEB_WS_ERROR, err); return NULL; }
    pthread_mutex_lock(&mad2_web_mu);
    if (mad2_web_closing(&c->closing)) { pthread_mutex_unlock(&mad2_web_mu); free(hbuf); mad2_web_ws_exit(c, MAD2_WEB_WS_CLOSED, ""); return NULL; }
    c->state = MAD2_WEB_WS_OPEN;
    pthread_mutex_unlock(&mad2_web_mu);
    size_t in_len = hlen - (size_t)(hend + 4 - hbuf);
    size_t in_cap = 8192;
    unsigned char *inbuf = (unsigned char *)malloc(in_cap);
    if (!inbuf) { free(hbuf); mad2_web_ws_exit(c, MAD2_WEB_WS_ERROR, "out of memory"); return NULL; }
    if (in_len) memcpy(inbuf, hend + 4, in_len);
    free(hbuf);
    unsigned char *frag = NULL; size_t frag_len = 0, frag_cap = 0; int frag_active = 0;
    unsigned char *outbuf = NULL; size_t out_len = 0, out_cap = 0, out_off = 0;
    int peer_closed = 0;
    while (!mad2_web_closing(&c->closing) && !peer_closed) {
        char *msg = NULL; size_t mlen = 0;
        while ((msg = mad2_web_ws_pop_out(c, &mlen)) != NULL) {
            unsigned char mk[4]; mad2_web_rand(mk, 4);
            if (!mad2_web_ws_frame_append(&outbuf, &out_len, &out_cap, 1, 1, (const unsigned char *)msg, mlen, 1, mk)) { free(msg); break; }
            free(msg);
        }
        size_t at = 0;
        int need_more = 0;
        while (!peer_closed && !need_more && at + 2 <= in_len) {
            unsigned char *p = inbuf + at;
            int fin = p[0] & 0x80, op = p[0] & 0x0f, masked = p[1] & 0x80;
            unsigned long long plen = p[1] & 0x7f;
            size_t pos = 2;
            if (plen == 126) { if (at + 4 > in_len) { need_more = 1; break; } plen = (unsigned long long)p[2] << 8 | p[3]; pos = 4; }
            else if (plen == 127) { if (at + 10 > in_len) { need_more = 1; break; } plen = 0; for (int i = 0; i < 8; i++) plen = plen << 8 | p[2 + i]; pos = 10; }
            if (masked) { if (at + pos + 4 > in_len) { need_more = 1; break; } pos += 4; }
            if (plen > MAD2_WEB_WS_MAX_MSG) { snprintf(err, sizeof err, "WebSocket message too large"); break; }
            if (at + pos + (size_t)plen > in_len) { need_more = 1; break; }
            unsigned char *payload = p + pos;
            if (masked) { unsigned char mk[4]; memcpy(mk, p + pos - 4, 4); for (size_t i = 0; i < (size_t)plen; i++) payload[i] ^= mk[i & 3]; }
            if (op == 8) {
                unsigned char mk[4]; mad2_web_rand(mk, 4);
                const unsigned char *cp = payload; size_t cl = (size_t)plen > 2 ? 2 : (size_t)plen;
                mad2_web_ws_frame_append(&outbuf, &out_len, &out_cap, 8, 1, cp, cl, 1, mk);
                peer_closed = 1;
            } else if (op == 9) {
                unsigned char mk[4]; mad2_web_rand(mk, 4);
                if (plen <= 125) mad2_web_ws_frame_append(&outbuf, &out_len, &out_cap, 10, 1, payload, (size_t)plen, 1, mk);
            } else if (op == 10) {
            } else if (op == 1 || op == 2) {
                if (frag_active) { snprintf(err, sizeof err, "unexpected new message during fragment"); break; }
                if (fin) {
                    if (!mad2_web_ws_push_frame(c, (const char *)payload, (size_t)plen)) { snprintf(err, sizeof err, "WebSocket receive queue full"); break; }
                } else {
                    if (plen > MAD2_WEB_WS_MAX_MSG) { snprintf(err, sizeof err, "WebSocket fragmented message too large"); break; }
                    free(frag); frag = (unsigned char *)malloc((size_t)plen + 1); if (!frag) { snprintf(err, sizeof err, "out of memory"); break; }
                    memcpy(frag, payload, (size_t)plen); frag_len = (size_t)plen; frag_cap = frag_len + 1; frag_active = 1;
                }
            } else if (op == 0) {
                if (!frag_active) { snprintf(err, sizeof err, "unexpected continuation frame"); break; }
                if (frag_len + plen > MAD2_WEB_WS_MAX_MSG) { snprintf(err, sizeof err, "WebSocket fragmented message too large"); break; }
                if (frag_len + plen + 1 > frag_cap) { unsigned char *q = (unsigned char *)realloc(frag, frag_len + (size_t)plen + 1); if (!q) { snprintf(err, sizeof err, "out of memory"); break; } frag = q; frag_cap = frag_len + (size_t)plen + 1; }
                memcpy(frag + frag_len, payload, (size_t)plen); frag_len += (size_t)plen;
                if (fin) {
                    if (!mad2_web_ws_push_frame(c, (const char *)frag, frag_len)) { snprintf(err, sizeof err, "WebSocket receive queue full"); break; }
                    frag_active = 0; frag_len = 0;
                }
            } else { snprintf(err, sizeof err, "unsupported WebSocket opcode"); break; }
            if (err[0]) break;
            at += pos + (size_t)plen;
        }
        if (err[0]) break;
        if (at) { memmove(inbuf, inbuf + at, in_len - at); in_len -= at; }
        if (out_off == out_len) { out_off = out_len = 0; if (out_cap > 65536) { free(outbuf); outbuf = NULL; out_cap = 0; } }
        if (peer_closed) {
            char cerr[200] = "";
            if (out_off < out_len) mad2_web_send_all(fd, (const char *)outbuf + out_off, out_len - out_off, &c->closing, 1000, cerr, sizeof cerr);
            err[0] = 0;
            break;
        }
        if (out_off < out_len) {
            int n = mad2_net_send_raw(fd, (const char *)outbuf + out_off, out_len - out_off);
            if (n > 0) out_off += (size_t)n;
            else if (n < 0 && !mad2_net_wouldblock()) { mad2_net_os_error(err, sizeof err, "send failed"); break; }
        }
        int r = mad2_net_wait_fd(fd, 0, 0);
        if (r > 0) {
            if (in_len + 16384 > in_cap) {
                size_t nc = in_cap ? in_cap * 2 : 8192;
                while (nc < in_len + 16384) nc *= 2;
                unsigned char *q = (unsigned char *)realloc(inbuf, nc);
                if (!q) { snprintf(err, sizeof err, "out of memory"); break; }
                inbuf = q; in_cap = nc;
            }
            int n = mad2_net_recv_raw(fd, (char *)inbuf + in_len, in_cap - in_len);
            if (n > 0) in_len += (size_t)n;
            else if (n == 0) { peer_closed = 1; break; }
            else if (!mad2_net_wouldblock()) { mad2_net_os_error(err, sizeof err, "receive failed"); break; }
        } else if (r < 0) {
            mad2_net_os_error(err, sizeof err, "select failed");
            break;
        } else if (out_off == out_len) {
            int w = mad2_net_wait_fd(fd, 0, 20);
            if (w < 0) { mad2_net_os_error(err, sizeof err, "select failed"); break; }
        } else {
            int w = mad2_net_wait_fd(fd, 1, 20);
            if (w < 0) { mad2_net_os_error(err, sizeof err, "select failed"); break; }
        }
    }
    free(frag); free(outbuf); free(inbuf);
    if (mad2_web_closing(&c->closing)) mad2_web_ws_exit(c, MAD2_WEB_WS_CLOSED, "");
    else if (err[0]) mad2_web_ws_exit(c, MAD2_WEB_WS_ERROR, err);
    else mad2_web_ws_exit(c, MAD2_WEB_WS_CLOSED, "");
    return NULL;
}

#ifdef MAD2_WEB_WINHTTP
/* ---- Windows WinHTTP workers for https:// and wss:// ---- */
static int mad2_web_wide(const char *s, wchar_t **out) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    if (n <= 0) return 0;
    wchar_t *w = (wchar_t *)malloc((size_t)n * sizeof *w);
    if (!w) return 0;
    if (!MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n)) { free(w); return 0; }
    *out = w;
    return 1;
}
static void *mad2_web_http_win_worker(void *arg) {
    Mad2WebHttp *c = (Mad2WebHttp *)arg;
    wchar_t *wmethod = NULL, *whost = NULL, *wpath = NULL, *whdrs = NULL;
    if (!mad2_web_wide(c->method, &wmethod) || !mad2_web_wide(c->host, &whost) || !mad2_web_wide(c->path, &wpath)) {
        free(wmethod); free(whost); free(wpath); mad2_web_http_finish(c, 0, NULL, 0, "out of memory"); return NULL;
    }
    if (c->headers && *c->headers && !mad2_web_wide(c->headers, &whdrs)) { free(wmethod); free(whost); free(wpath); mad2_web_http_finish(c, 0, NULL, 0, "out of memory"); return NULL; }
    HINTERNET ses = WinHttpOpen(L"mad2recomp/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    HINTERNET con = ses ? WinHttpConnect(ses, whost, (INTERNET_PORT)c->port, 0) : NULL;
    HINTERNET req = con ? WinHttpOpenRequest(con, wmethod, wpath, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, c->secure ? WINHTTP_FLAG_SECURE : 0) : NULL;
    free(wmethod); free(whost); free(wpath);
    if (ses) WinHttpSetTimeouts(ses, 10000, 10000, 15000, 15000);
    int ok = 0; DWORD status = 0; char *body = NULL; size_t blen = 0; const char *err = "";
    if (!req) err = "WinHTTP setup failed";
    else if (!WinHttpSendRequest(req, whdrs ? whdrs : WINHTTP_NO_ADDITIONAL_HEADERS, whdrs ? (DWORD)-1L : 0,
                                 c->req_body, (DWORD)c->req_body_len, (DWORD)c->req_body_len, 0)) err = "WinHTTP send failed";
    else if (!WinHttpReceiveResponse(req, NULL)) err = "WinHTTP receive failed";
    else {
        DWORD sz = sizeof status;
        WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &status, &sz, NULL);
        size_t cap = 4096; body = (char *)calloc(1, cap);
        DWORD got = 0;
        while (body) {
            if (blen + 2048 + 1 > cap) { if (cap >= MAD2_WEB_HTTP_MAX_BODY) { free(body); body = NULL; err = "response body too large"; break; } cap *= 2; char *q = (char *)realloc(body, cap); if (!q) { free(body); body = NULL; err = "out of memory"; break; } body = q; }
            if (!WinHttpReadData(req, body + blen, (DWORD)(cap - blen - 1), &got)) { if (blen == 0) { free(body); body = NULL; err = "WinHTTP read failed"; } break; }
            if (got == 0) break;
            blen += got; body[blen] = 0;
        }
        ok = body != NULL;
    }
    free(whdrs);
    if (req) WinHttpCloseHandle(req);
    if (con) WinHttpCloseHandle(con);
    if (ses) WinHttpCloseHandle(ses);
    if (mad2_web_closing(&c->closing)) { free(body); mad2_web_http_finish(c, 0, NULL, 0, ""); return NULL; }
    mad2_web_http_finish(c, ok ? (int)status : 0, body, blen, ok ? "" : err);
    return NULL;
}
static void *mad2_web_ws_win_worker(void *arg) {
    Mad2WebWs *c = (Mad2WebWs *)arg;
    wchar_t *whost = NULL, *wpath = NULL, *whdrs = NULL;
    if (!mad2_web_wide(c->host, &whost) || !mad2_web_wide(c->path, &wpath)) { free(whost); free(wpath); mad2_web_ws_exit(c, MAD2_WEB_WS_ERROR, "out of memory"); return NULL; }
    if (c->headers && *c->headers && !mad2_web_wide(c->headers, &whdrs)) { free(whost); free(wpath); mad2_web_ws_exit(c, MAD2_WEB_WS_ERROR, "out of memory"); return NULL; }
    HINTERNET ses = WinHttpOpen(L"mad2recomp/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    HINTERNET con = ses ? WinHttpConnect(ses, whost, (INTERNET_PORT)c->port, 0) : NULL;
    HINTERNET req = con ? WinHttpOpenRequest(con, L"GET", wpath, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : NULL;
    free(whost); free(wpath);
    if (ses) WinHttpSetTimeouts(ses, 10000, 10000, 10000, 250);
    HINTERNET ws = NULL; char err[200] = "";
    if (!req || !WinHttpSetOption(req, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, NULL, 0) ||
        !WinHttpSendRequest(req, whdrs ? whdrs : WINHTTP_NO_ADDITIONAL_HEADERS, whdrs ? (DWORD)-1L : 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(req, NULL)) snprintf(err, sizeof err, "WebSocket upgrade failed");
    else {
        ws = WinHttpWebSocketCompleteUpgrade(req, 0);
        if (!ws) snprintf(err, sizeof err, "WebSocket upgrade failed");
    }
    free(whdrs);
    if (req) WinHttpCloseHandle(req);
    if (con) WinHttpCloseHandle(con);
    if (!ws) { if (ses) WinHttpCloseHandle(ses); mad2_web_ws_exit(c, MAD2_WEB_WS_ERROR, err[0] ? err : "WebSocket upgrade failed"); return NULL; }
    if (ses) WinHttpSetTimeouts(ses, 10000, 10000, 10000, 250);
    pthread_mutex_lock(&mad2_web_mu);
    if (mad2_web_closing(&c->closing)) { pthread_mutex_unlock(&mad2_web_mu); WinHttpWebSocketClose(ws, WINHTTP_WEB_SOCKET_SUCCESS_CLOSE_STATUS, NULL, 0); WinHttpCloseHandle(ws); WinHttpCloseHandle(ses); mad2_web_ws_exit(c, MAD2_WEB_WS_CLOSED, ""); return NULL; }
    c->state = MAD2_WEB_WS_OPEN;
    pthread_mutex_unlock(&mad2_web_mu);
    char *frag = (char *)malloc(MAD2_WEB_WS_MAX_MSG); size_t frag_len = 0;
    if (!frag) { WinHttpWebSocketClose(ws, WINHTTP_WEB_SOCKET_SUCCESS_CLOSE_STATUS, NULL, 0); WinHttpCloseHandle(ws); WinHttpCloseHandle(ses); mad2_web_ws_exit(c, MAD2_WEB_WS_ERROR, "out of memory"); return NULL; }
    while (!mad2_web_closing(&c->closing)) {
        char *msg = NULL; size_t mlen = 0;
        while ((msg = mad2_web_ws_pop_out(c, &mlen)) != NULL) {
            DWORD werr = WinHttpWebSocketSend(ws, WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, msg, (DWORD)mlen);
            free(msg);
            if (werr != ERROR_SUCCESS) { snprintf(err, sizeof err, "WebSocket send failed (%lu)", (unsigned long)werr); goto done; }
        }
        unsigned char buf[4096]; DWORD got = 0; WINHTTP_WEB_SOCKET_BUFFER_TYPE type;
        DWORD wr = WinHttpWebSocketReceive(ws, buf, sizeof buf, &got, &type);
        if (wr == ERROR_WINHTTP_TIMEOUT) continue;
        if (wr != ERROR_SUCCESS) { if (!mad2_web_closing(&c->closing)) snprintf(err, sizeof err, "WebSocket receive failed (%lu)", (unsigned long)wr); break; }
        if (type == WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE) break;
        if (got) {
            if (frag_len + got > MAD2_WEB_WS_MAX_MSG) { snprintf(err, sizeof err, "WebSocket message too large"); goto done; }
            memcpy(frag + frag_len, buf, got); frag_len += got;
        }
        if (type == WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE || type == WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE) {
            if (!mad2_web_ws_push_frame(c, frag, frag_len)) { snprintf(err, sizeof err, "WebSocket receive queue full"); goto done; }
            frag_len = 0;
        }
    }
done:
    free(frag);
    WinHttpWebSocketShutdown(ws, WINHTTP_WEB_SOCKET_SUCCESS_CLOSE_STATUS, NULL, 0);
    WinHttpCloseHandle(ws);
    WinHttpCloseHandle(ses);
    if (mad2_web_closing(&c->closing)) mad2_web_ws_exit(c, MAD2_WEB_WS_CLOSED, "");
    else mad2_web_ws_exit(c, err[0] ? MAD2_WEB_WS_ERROR : MAD2_WEB_WS_CLOSED, err);
    return NULL;
}
#endif

/* ---- public API ---- */
static int mad2_web_http_open(const char *owner, const char *method, const char *url, const char *headers,
                              const char *body, size_t body_len, long long *out_id, char *err, size_t errn) {
    int secure = 0, port = 0; char host[128], path[1024];
    if (!mad2_web_parse_url(url, &secure, host, sizeof host, &port, path, sizeof path, err, errn)) return 0;
#ifndef MAD2_WEB_WINHTTP
    if (secure) { snprintf(err, errn, "https:// is not available on this platform (use http:// for a local mock/proxy)"); return 0; }
#endif
    if (!method || !*method || strlen(method) >= 16) { snprintf(err, errn, "bad HTTP method"); return 0; }
    for (const char *p = method; *p; p++) if (!((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z'))) { snprintf(err, errn, "bad HTTP method"); return 0; }
    if (headers && strlen(headers) > MAD2_WEB_HTTP_MAX_HDRS) { snprintf(err, errn, "request headers too large"); return 0; }
    if (body_len > MAD2_WEB_HTTP_MAX_BODY) { snprintf(err, errn, "request body too large"); return 0; }
#ifdef MAD2_WEB_WINHTTP
    if (!mad2_net_wsa_done) { WSADATA w; if (WSAStartup(MAKEWORD(2, 2), &w) != 0) { snprintf(err, errn, "WSAStartup failed"); return 0; } mad2_net_wsa_done = 1; }
#endif
    pthread_mutex_lock(&mad2_web_mu);
    Mad2WebHttp *c = NULL;
    for (int i = 0; i < MAD2_WEB_HTTP_MAX; i++) if (!mad2_web_http_s[i].in_use) { c = &mad2_web_http_s[i]; break; }
    if (!c) { pthread_mutex_unlock(&mad2_web_mu); snprintf(err, errn, "too many HTTP requests (at most %d)", MAD2_WEB_HTTP_MAX); return 0; }
    memset(c, 0, sizeof *c);
    c->in_use = 1; c->id = mad2_web_next_id++; c->fd = MAD2_NET_BAD;
    c->secure = secure; c->port = port;
    snprintf(c->owner, sizeof c->owner, "%s", owner ? owner : "");
    snprintf(c->method, sizeof c->method, "%s", method);
    snprintf(c->host, sizeof c->host, "%s", host);
    snprintf(c->path, sizeof c->path, "%s", path);
    c->headers = strdup(headers ? headers : "");
    c->req_body = body_len ? (char *)malloc(body_len) : NULL;
    if (!c->headers || (body_len && !c->req_body)) { free(c->headers); free(c->req_body); c->in_use = 0; pthread_mutex_unlock(&mad2_web_mu); snprintf(err, errn, "out of memory"); return 0; }
    if (body_len) memcpy(c->req_body, body, body_len);
    c->req_body_len = body_len;
#ifdef MAD2_WEB_WINHTTP
    void *(*fn)(void *) = secure ? mad2_web_http_win_worker : mad2_web_http_plain_worker;
#else
    void *(*fn)(void *) = mad2_web_http_plain_worker;
#endif
    if (pthread_create(&c->th, NULL, fn, c) != 0) { free(c->headers); free(c->req_body); c->in_use = 0; pthread_mutex_unlock(&mad2_web_mu); snprintf(err, errn, "cannot start HTTP thread"); return 0; }
    pthread_detach(c->th);
    *out_id = c->id;
    pthread_mutex_unlock(&mad2_web_mu);
    return 1;
}
static int mad2_web_http_poll(long long id, int *done, int *status, char **body, char **error) {
    *done = 0; *status = 0; *body = NULL; *error = NULL;
    pthread_mutex_lock(&mad2_web_mu);
    Mad2WebHttp *c = NULL;
    for (int i = 0; i < MAD2_WEB_HTTP_MAX; i++) if (mad2_web_http_s[i].in_use && mad2_web_http_s[i].id == id) { c = &mad2_web_http_s[i]; break; }
    if (!c) { pthread_mutex_unlock(&mad2_web_mu); return 0; }
    if (!c->done) { pthread_mutex_unlock(&mad2_web_mu); return 1; }
    *done = 1; *status = c->status;
    if (c->resp_body) {
        *body = (char *)malloc(c->resp_len + 1);
        if (*body) { memcpy(*body, c->resp_body, c->resp_len); (*body)[c->resp_len] = 0; }
        else *body = strdup("");
    } else *body = strdup("");
    *error = strdup(c->error);
    free(c->headers); free(c->req_body); free(c->resp_body);
    memset(c, 0, sizeof *c); c->fd = MAD2_NET_BAD;
    pthread_mutex_unlock(&mad2_web_mu);
    return 1;
}
static int mad2_web_http_close(long long id) {
    int n = 0;
    pthread_mutex_lock(&mad2_web_mu);
    for (int i = 0; i < MAD2_WEB_HTTP_MAX; i++) {
        Mad2WebHttp *c = &mad2_web_http_s[i];
        if (!c->in_use || c->id != id) continue;
        if (c->done) { free(c->headers); free(c->req_body); free(c->resp_body); memset(c, 0, sizeof *c); c->fd = MAD2_NET_BAD; }
        else { mad2_web_set_closing(&c->closing); c->closing = 1; if (c->fd != MAD2_NET_BAD) mad2_web_shutdown(c->fd); }
        n = 1;
        break;
    }
    pthread_mutex_unlock(&mad2_web_mu);
    return n;
}
static int mad2_web_http_active(void) { int n = 0; pthread_mutex_lock(&mad2_web_mu); for (int i = 0; i < MAD2_WEB_HTTP_MAX; i++) if (mad2_web_http_s[i].in_use) n++; pthread_mutex_unlock(&mad2_web_mu); return n; }

static int mad2_web_ws_open(const char *owner, const char *url, const char *headers, long long *out_id, char *err, size_t errn) {
    int secure = 0, port = 0; char host[128], path[1024];
    if (!mad2_web_parse_url(url, &secure, host, sizeof host, &port, path, sizeof path, err, errn)) return 0;
#ifndef MAD2_WEB_WINHTTP
    if (secure) { snprintf(err, errn, "wss:// is not available on this platform (use ws:// for a local mock/proxy)"); return 0; }
#endif
    if (headers && strlen(headers) > MAD2_WEB_HTTP_MAX_HDRS) { snprintf(err, errn, "request headers too large"); return 0; }
#ifdef MAD2_WEB_WINHTTP
    if (!mad2_net_wsa_done) { WSADATA w; if (WSAStartup(MAKEWORD(2, 2), &w) != 0) { snprintf(err, errn, "WSAStartup failed"); return 0; } mad2_net_wsa_done = 1; }
#endif
    pthread_mutex_lock(&mad2_web_mu);
    Mad2WebWs *c = NULL;
    for (int i = 0; i < MAD2_WEB_WS_MAX; i++) if (!mad2_web_ws_s[i].in_use) { c = &mad2_web_ws_s[i]; break; }
    if (!c) { pthread_mutex_unlock(&mad2_web_mu); snprintf(err, errn, "too many WebSocket connections (at most %d)", MAD2_WEB_WS_MAX); return 0; }
    memset(c, 0, sizeof *c);
    c->in_use = 1; c->id = mad2_web_next_id++; c->fd = MAD2_NET_BAD; c->secure = secure; c->port = port; c->state = MAD2_WEB_WS_CONNECTING;
    snprintf(c->owner, sizeof c->owner, "%s", owner ? owner : "");
    snprintf(c->host, sizeof c->host, "%s", host);
    snprintf(c->path, sizeof c->path, "%s", path);
    c->headers = strdup(headers ? headers : "");
    if (!c->headers) { c->in_use = 0; pthread_mutex_unlock(&mad2_web_mu); snprintf(err, errn, "out of memory"); return 0; }
#ifdef MAD2_WEB_WINHTTP
    void *(*fn)(void *) = secure ? mad2_web_ws_win_worker : mad2_web_ws_plain_worker;
#else
    void *(*fn)(void *) = mad2_web_ws_plain_worker;
#endif
    if (pthread_create(&c->th, NULL, fn, c) != 0) { free(c->headers); c->in_use = 0; pthread_mutex_unlock(&mad2_web_mu); snprintf(err, errn, "cannot start WebSocket thread"); return 0; }
    pthread_detach(c->th);
    *out_id = c->id;
    pthread_mutex_unlock(&mad2_web_mu);
    return 1;
}
static int mad2_web_ws_send(long long id, const char *data, size_t len, char *err, size_t errn) {
    if (len > MAD2_WEB_WS_MAX_MSG) { snprintf(err, errn, "message too large"); return 0; }
    pthread_mutex_lock(&mad2_web_mu);
    Mad2WebWs *c = NULL;
    for (int i = 0; i < MAD2_WEB_WS_MAX; i++) if (mad2_web_ws_s[i].in_use && mad2_web_ws_s[i].id == id) { c = &mad2_web_ws_s[i]; break; }
    if (!c) { pthread_mutex_unlock(&mad2_web_mu); snprintf(err, errn, "bad WebSocket handle"); return 0; }
    if (c->closing || c->done || c->state == MAD2_WEB_WS_ERROR) { snprintf(err, errn, "%s", c->error[0] ? c->error : "connection is closed"); pthread_mutex_unlock(&mad2_web_mu); return 0; }
    if (c->out_count >= MAD2_WEB_WS_MAX_OUT || c->out_bytes + len > 256 * 1024) { pthread_mutex_unlock(&mad2_web_mu); snprintf(err, errn, "send queue full"); return 0; }
    char *copy = (char *)malloc(len + 1);
    if (!copy) { pthread_mutex_unlock(&mad2_web_mu); snprintf(err, errn, "out of memory"); return 0; }
    memcpy(copy, data, len); copy[len] = 0;
    int idx = (c->out_head + c->out_count) % MAD2_WEB_WS_MAX_OUT;
    c->out[idx].data = copy; c->out[idx].len = len; c->out_count++; c->out_bytes += len;
    pthread_mutex_unlock(&mad2_web_mu);
    return 1;
}
static char *mad2_web_ws_take_frame(long long id) {
    char *out = NULL;
    pthread_mutex_lock(&mad2_web_mu);
    for (int i = 0; i < MAD2_WEB_WS_MAX; i++) {
        Mad2WebWs *c = &mad2_web_ws_s[i];
        if (!c->in_use || c->id != id) continue;
        if (c->frame_count > 0) { out = c->frames[c->frame_head]; c->frames[c->frame_head] = NULL; c->frame_head = (c->frame_head + 1) % MAD2_WEB_WS_MAX_FRAMES; c->frame_count--; }
        break;
    }
    pthread_mutex_unlock(&mad2_web_mu);
    return out;
}
static int mad2_web_ws_status(long long id, char *st, size_t n, char *err, size_t errn) {
    int found = 0;
    if (st && n) snprintf(st, n, "closed"); if (err && errn) err[0] = 0;
    pthread_mutex_lock(&mad2_web_mu);
    for (int i = 0; i < MAD2_WEB_WS_MAX; i++) {
        Mad2WebWs *c = &mad2_web_ws_s[i];
        if (!c->in_use || c->id != id) continue;
        found = 1;
        const char *s = c->state == MAD2_WEB_WS_CONNECTING ? "connecting" : c->state == MAD2_WEB_WS_OPEN ? "open" : c->state == MAD2_WEB_WS_ERROR ? "error" : "closed";
        if (st && n) snprintf(st, n, "%s", s);
        if (err && errn) snprintf(err, errn, "%s", c->error);
        break;
    }
    pthread_mutex_unlock(&mad2_web_mu);
    return found;
}
static int mad2_web_ws_close(long long id) {
    int n = 0;
    pthread_mutex_lock(&mad2_web_mu);
    for (int i = 0; i < MAD2_WEB_WS_MAX; i++) {
        Mad2WebWs *c = &mad2_web_ws_s[i];
        if (!c->in_use || c->id != id) continue;
        if (c->done) {
            for (int k = 0; k < MAD2_WEB_WS_MAX_FRAMES; k++) { free(c->frames[k]); c->frames[k] = NULL; }
            for (int k = 0; k < MAD2_WEB_WS_MAX_OUT; k++) { free(c->out[k].data); c->out[k].data = NULL; }
            free(c->headers); memset(c, 0, sizeof *c); c->fd = MAD2_NET_BAD;
        } else { mad2_web_set_closing(&c->closing); c->closing = 1; if (c->fd != MAD2_NET_BAD) mad2_web_shutdown(c->fd); }
        n = 1;
        break;
    }
    pthread_mutex_unlock(&mad2_web_mu);
    return n;
}
static int mad2_web_ws_active(void) { int n = 0; pthread_mutex_lock(&mad2_web_mu); for (int i = 0; i < MAD2_WEB_WS_MAX; i++) if (mad2_web_ws_s[i].in_use) n++; pthread_mutex_unlock(&mad2_web_mu); return n; }
static int mad2_web_close_owner(const char *owner) {
    int n = 0;
    pthread_mutex_lock(&mad2_web_mu);
    for (int i = 0; i < MAD2_WEB_HTTP_MAX; i++) {
        Mad2WebHttp *c = &mad2_web_http_s[i];
        if (!c->in_use || strcmp(c->owner, owner ? owner : "")) continue;
        if (c->done) { free(c->headers); free(c->req_body); free(c->resp_body); memset(c, 0, sizeof *c); c->fd = MAD2_NET_BAD; }
        else { mad2_web_set_closing(&c->closing); c->closing = 1; if (c->fd != MAD2_NET_BAD) mad2_web_shutdown(c->fd); }
        n++;
    }
    for (int i = 0; i < MAD2_WEB_WS_MAX; i++) {
        Mad2WebWs *c = &mad2_web_ws_s[i];
        if (!c->in_use || strcmp(c->owner, owner ? owner : "")) continue;
        if (c->done) {
            for (int k = 0; k < MAD2_WEB_WS_MAX_FRAMES; k++) { free(c->frames[k]); c->frames[k] = NULL; }
            for (int k = 0; k < MAD2_WEB_WS_MAX_OUT; k++) { free(c->out[k].data); c->out[k].data = NULL; }
            free(c->headers); memset(c, 0, sizeof *c); c->fd = MAD2_NET_BAD;
        } else { mad2_web_set_closing(&c->closing); c->closing = 1; if (c->fd != MAD2_NET_BAD) mad2_web_shutdown(c->fd); }
        n++;
    }
    pthread_mutex_unlock(&mad2_web_mu);
    return n;
}
static long long mad2_web_stamp(void) {
    pthread_mutex_lock(&mad2_web_mu);
    long long s = mad2_web_next_id - 1;
    pthread_mutex_unlock(&mad2_web_mu);
    return s;
}
static void mad2_web_rollback_after(long long stamp) {
    pthread_mutex_lock(&mad2_web_mu);
    for (int i = 0; i < MAD2_WEB_HTTP_MAX; i++) {
        Mad2WebHttp *c = &mad2_web_http_s[i];
        if (!c->in_use || c->id <= stamp) continue;
        if (c->done) { free(c->headers); free(c->req_body); free(c->resp_body); memset(c, 0, sizeof *c); c->fd = MAD2_NET_BAD; }
        else { mad2_web_set_closing(&c->closing); c->closing = 1; if (c->fd != MAD2_NET_BAD) mad2_web_shutdown(c->fd); }
    }
    for (int i = 0; i < MAD2_WEB_WS_MAX; i++) {
        Mad2WebWs *c = &mad2_web_ws_s[i];
        if (!c->in_use || c->id <= stamp) continue;
        if (c->done) {
            for (int k = 0; k < MAD2_WEB_WS_MAX_FRAMES; k++) { free(c->frames[k]); c->frames[k] = NULL; }
            for (int k = 0; k < MAD2_WEB_WS_MAX_OUT; k++) { free(c->out[k].data); c->out[k].data = NULL; }
            free(c->headers); memset(c, 0, sizeof *c); c->fd = MAD2_NET_BAD;
        } else { mad2_web_set_closing(&c->closing); c->closing = 1; if (c->fd != MAD2_NET_BAD) mad2_web_shutdown(c->fd); }
    }
    pthread_mutex_unlock(&mad2_web_mu);
}
#endif /* !MAD2_UWP */
#endif
