/* native_net.h - non-blocking TCP line client for Lua mods (table `net`, docs/MODS.md).
 *
 * Each connection owns one detached host thread that resolves/connects (bounded 10 s connect wait), splits incoming
 * bytes into lines and flushes queued outgoing bytes; the game thread only drains/queues under a mutex and never
 * blocks. Closing shuts the socket down so the worker wakes and frees the slot; mod unload/disable closes all
 * connections owned by that mod. UWP builds stub this out (plain Winsock is outside the UWP import allowlist). */
#ifndef MAD2_NATIVE_NET_H
#define MAD2_NATIVE_NET_H

#define MAD2_NET_MAX 8
#define MAD2_NET_MAX_LINES 256
#define MAD2_NET_LINE_MAX 4096
#define MAD2_NET_OUT_MAX (256 * 1024)
#define MAD2_NET_OWNER_MAX 64

#ifdef MAD2_UWP
static int mad2_net_open(const char *owner, const char *host, int port, long long *out_id, char *err, size_t errn) {
    (void)owner; (void)host; (void)port; (void)out_id;
    snprintf(err, errn, "network sockets are not available in the UWP build");
    return 0;
}
static int mad2_net_send(long long id, const char *data, size_t len, char *err, size_t errn) {
    (void)id; (void)data; (void)len;
    snprintf(err, errn, "network sockets are not available in the UWP build");
    return 0;
}
static int mad2_net_status(long long id, char *status, size_t n, char *error, size_t errn) {
    (void)id; if (status && n) snprintf(status, n, "closed"); if (error && errn) error[0] = 0; return 0;
}
static int mad2_net_poll(long long id, char **lines, int max, int *count) {
    (void)id; (void)lines; (void)max; *count = 0; return 0;
}
static int mad2_net_close(long long id) { (void)id; return 0; }
static int mad2_net_close_owner(const char *owner) { (void)owner; return 0; }
static int mad2_net_active(void) { return 0; }
static long long mad2_net_stamp(void) { return 0; }
static void mad2_net_rollback_after(long long stamp) { (void)stamp; }
#else

#ifdef _WIN32
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET mad2_net_fd;
#define MAD2_NET_BAD ((SOCKET)INVALID_SOCKET)
#define mad2_net_closesock closesocket
#elif defined(__ANDROID__)
/* The packaged Android sysroot (tools/ship/android_sysroot.sh) only carries the headers the runtime uses; bionic
 * has the socket API, so declare the pieces used here instead of requiring sys/socket.h/netdb.h. */
#include <sys/types.h>
#include <sys/select.h>
#include <sys/time.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <time.h>
struct sockaddr;
struct addrinfo {
    int ai_flags, ai_family, ai_socktype, ai_protocol;
    socklen_t ai_addrlen;
    struct sockaddr *ai_addr;
    char *ai_canonname;
    struct addrinfo *ai_next;
};
extern int socket(int, int, int);
extern int connect(int, const struct sockaddr *, socklen_t);
extern int getaddrinfo(const char *, const char *, const struct addrinfo *, struct addrinfo **);
extern void freeaddrinfo(struct addrinfo *);
extern const char *gai_strerror(int);
extern int send(int, const void *, size_t, int);
extern int recv(int, void *, size_t, int);
extern int shutdown(int, int);
extern int getsockopt(int, int, int, void *, socklen_t *);
#ifndef AF_UNSPEC
#define AF_UNSPEC 0
#endif
#ifndef SOCK_STREAM
#define SOCK_STREAM 1
#endif
#ifndef IPPROTO_TCP
#define IPPROTO_TCP 6
#endif
#ifndef SOL_SOCKET
#define SOL_SOCKET 1
#endif
#ifndef SO_ERROR
#define SO_ERROR 4
#endif
#ifndef SHUT_RDWR
#define SHUT_RDWR 2
#endif
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif
typedef int mad2_net_fd;
#define MAD2_NET_BAD (-1)
#define mad2_net_closesock close
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <netdb.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <time.h>
typedef int mad2_net_fd;
#define MAD2_NET_BAD (-1)
#define mad2_net_closesock close
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif
#endif
#include <pthread.h>

enum { MAD2_NET_CONNECTING = 0, MAD2_NET_CONNECTED = 1, MAD2_NET_CLOSED = 2, MAD2_NET_ERROR = 3 };

typedef struct {
    int in_use, done, closing, started;
    long long id;
    char owner[MAD2_NET_OWNER_MAX];
    char host[128];
    int port;
    mad2_net_fd fd;
    int state;
    char error_msg[160];
    char *out;
    size_t out_off, out_len, out_cap;
    char *lines[MAD2_NET_MAX_LINES];
    int line_head, line_count, dropped;
    char linebuf[MAD2_NET_LINE_MAX + 1];
    size_t linebuf_len;
    int line_discard;
    pthread_t th;
    char status[16];
    char status_error[160];
} Mad2NetConn;

static Mad2NetConn mad2_net_c[MAD2_NET_MAX];
static pthread_mutex_t mad2_net_mu = PTHREAD_MUTEX_INITIALIZER;
static long long mad2_net_next_id = 1;
#ifdef _WIN32
static int mad2_net_wsa_done;
#endif

static int mad2_net_wouldblock(void) {
#ifdef _WIN32
    int e = WSAGetLastError();
    return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS;
#else
    return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS;
#endif
}
static void mad2_net_os_error(char *buf, size_t n, const char *what) {
#ifdef _WIN32
    int e = WSAGetLastError();
    snprintf(buf, n, "%s (WSA error %d)", what, e);
#else
    snprintf(buf, n, "%s (%s)", what, strerror(errno));
#endif
}
static int mad2_net_wait_fd(mad2_net_fd fd, int want_write, int ms) {
    fd_set rd, wr;
    FD_ZERO(&rd); FD_ZERO(&wr);
    if (want_write) FD_SET(fd, &wr); else FD_SET(fd, &rd);
    struct timeval tv;
    tv.tv_sec = ms / 1000; tv.tv_usec = (ms % 1000) * 1000;
#ifdef _WIN32
    int r = select(0, want_write ? NULL : &rd, want_write ? &wr : NULL, NULL, &tv);
#else
    int r = select(fd + 1, want_write ? NULL : &rd, want_write ? &wr : NULL, NULL, &tv);
#endif
    return r;
}
static int mad2_net_set_nonblock(mad2_net_fd fd) {
#ifdef _WIN32
    u_long one = 1;
    return ioctlsocket(fd, FIONBIO, &one) == 0;
#else
    int fl = fcntl(fd, F_GETFL, 0);
    return fl >= 0 && fcntl(fd, F_SETFL, fl | O_NONBLOCK) == 0;
#endif
}
static int mad2_net_send_raw(mad2_net_fd fd, const char *p, size_t n) {
#ifdef _WIN32
    return send(fd, p, (int)n, 0);
#else
    return (int)send(fd, p, n, MSG_NOSIGNAL);
#endif
}
static int mad2_net_recv_raw(mad2_net_fd fd, char *p, size_t n) {
#ifdef _WIN32
    return recv(fd, p, (int)n, 0);
#else
    return (int)recv(fd, p, n, 0);
#endif
}
static void mad2_net_free_data_locked(Mad2NetConn *c) {
    free(c->out); c->out = NULL; c->out_off = c->out_len = c->out_cap = 0;
    for (int i = 0; i < MAD2_NET_MAX_LINES; i++) { free(c->lines[i]); c->lines[i] = NULL; }
    c->line_head = c->line_count = 0;
}
static void mad2_net_clear_locked(Mad2NetConn *c) {
    mad2_net_free_data_locked(c);
    memset(c, 0, sizeof *c);
    c->fd = MAD2_NET_BAD;
    c->state = MAD2_NET_CLOSED;
}
static void mad2_net_push_line_locked(Mad2NetConn *c, const char *line) {
    if (c->line_count >= MAD2_NET_MAX_LINES) {
        int h = c->line_head;
        free(c->lines[h]); c->lines[h] = NULL;
        c->line_head = (h + 1) % MAD2_NET_MAX_LINES;
        c->line_count--; c->dropped++;
    }
    int idx = (c->line_head + c->line_count) % MAD2_NET_MAX_LINES;
    c->lines[idx] = strdup(line);
    if (c->lines[idx]) c->line_count++;
}
static void mad2_net_feed_locked(Mad2NetConn *c, const char *data, size_t n) {
    for (size_t i = 0; i < n; i++) {
        char ch = data[i];
        if (ch == '\n') {
            if (!c->line_discard) {
                size_t l = c->linebuf_len;
                if (l && c->linebuf[l - 1] == '\r') l--;
                c->linebuf[l] = 0;
                mad2_net_push_line_locked(c, c->linebuf);
            }
            c->linebuf_len = 0; c->line_discard = 0;
            continue;
        }
        if (c->line_discard) continue;
        if (c->linebuf_len >= MAD2_NET_LINE_MAX) { c->line_discard = 1; continue; }
        c->linebuf[c->linebuf_len++] = ch;
    }
}
static void mad2_net_flush_locked(Mad2NetConn *c) {
    while (c->state == MAD2_NET_CONNECTED && c->out_len > c->out_off && !c->closing) {
        int n = mad2_net_send_raw(c->fd, c->out + c->out_off, c->out_len - c->out_off);
        if (n > 0) {
            c->out_off += (size_t)n;
            continue;
        }
        if (n < 0 && mad2_net_wouldblock()) return;
        mad2_net_os_error(c->error_msg, sizeof c->error_msg, "send failed");
        c->state = MAD2_NET_ERROR;
        return;
    }
    if (c->out_off == c->out_len) c->out_off = c->out_len = 0;
    else if (c->out_off > 32768) {
        memmove(c->out, c->out + c->out_off, c->out_len - c->out_off);
        c->out_len -= c->out_off; c->out_off = 0;
    }
}
static void mad2_net_worker_exit(Mad2NetConn *c, mad2_net_fd sock) {
    pthread_mutex_lock(&mad2_net_mu);
    if (sock != MAD2_NET_BAD) mad2_net_closesock(sock);
    c->fd = MAD2_NET_BAD;
    if (c->state == MAD2_NET_CONNECTING || c->state == MAD2_NET_CONNECTED)
        c->state = c->error_msg[0] ? MAD2_NET_ERROR : MAD2_NET_CLOSED;
    free(c->out); c->out = NULL; c->out_off = c->out_len = c->out_cap = 0;
    c->done = 1;
    if (c->closing) mad2_net_clear_locked(c);
    pthread_mutex_unlock(&mad2_net_mu);
}
static void *mad2_net_worker(void *arg) {
    Mad2NetConn *c = (Mad2NetConn *)arg;
    char host[128], portbuf[16];
    int port;
    pthread_mutex_lock(&mad2_net_mu);
    snprintf(host, sizeof host, "%s", c->host);
    port = c->port;
    pthread_mutex_unlock(&mad2_net_mu);
    snprintf(portbuf, sizeof portbuf, "%d", port);

    struct addrinfo hints, *res = NULL;
    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    int gr = getaddrinfo(host, portbuf, &hints, &res);
    if (gr != 0 || !res) {
        pthread_mutex_lock(&mad2_net_mu);
        snprintf(c->error_msg, sizeof c->error_msg, "cannot resolve %s: %s", host, gr ? gai_strerror(gr) : "no address");
        c->state = MAD2_NET_ERROR;
        c->done = 1;
        if (c->closing) mad2_net_clear_locked(c);
        pthread_mutex_unlock(&mad2_net_mu);
        return NULL;
    }

    mad2_net_fd sock = MAD2_NET_BAD;
    for (struct addrinfo *ai = res; ai && sock == MAD2_NET_BAD; ai = ai->ai_next) {
        mad2_net_fd s = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (s == MAD2_NET_BAD) continue;
        int closing = 0;
        pthread_mutex_lock(&mad2_net_mu);
        if (c->closing) closing = 1;
        else c->fd = s;
        pthread_mutex_unlock(&mad2_net_mu);
        if (closing) { mad2_net_closesock(s); s = MAD2_NET_BAD; break; }
        if (!mad2_net_set_nonblock(s)) {
            pthread_mutex_lock(&mad2_net_mu);
            if (c->fd == s) c->fd = MAD2_NET_BAD;
            c->error_msg[0] = 0; mad2_net_os_error(c->error_msg, sizeof c->error_msg, "nonblocking socket failed");
            pthread_mutex_unlock(&mad2_net_mu);
            mad2_net_closesock(s); s = MAD2_NET_BAD; continue;
        }
        int cr = connect(s, ai->ai_addr, (int)ai->ai_addrlen);
        int ok = 0;
        if (cr == 0) ok = 1;
        else if (mad2_net_wouldblock()) {
            for (int waited = 0; waited < 10000; waited += 50) {
                pthread_mutex_lock(&mad2_net_mu);
                closing = c->closing;
                pthread_mutex_unlock(&mad2_net_mu);
                if (closing) break;
                int wr = mad2_net_wait_fd(s, 1, 50);
                if (wr > 0) {
                    int soerr = 0; int sl = (int)sizeof soerr;
                    if (getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&soerr, &sl) == 0 && soerr == 0) ok = 1;
                    else if (soerr) {
                        pthread_mutex_lock(&mad2_net_mu);
                        snprintf(c->error_msg, sizeof c->error_msg, "connect failed (%s)", strerror(soerr));
                        pthread_mutex_unlock(&mad2_net_mu);
                    }
                    break;
                }
                if (wr < 0) {
                    pthread_mutex_lock(&mad2_net_mu);
                    mad2_net_os_error(c->error_msg, sizeof c->error_msg, "connect wait failed");
                    pthread_mutex_unlock(&mad2_net_mu);
                    break;
                }
            }
        } else {
            pthread_mutex_lock(&mad2_net_mu);
            mad2_net_os_error(c->error_msg, sizeof c->error_msg, "connect failed");
            pthread_mutex_unlock(&mad2_net_mu);
        }
        if (ok) { sock = s; break; }
        pthread_mutex_lock(&mad2_net_mu);
        if (c->fd == s) c->fd = MAD2_NET_BAD;
        int cl = c->closing;
        pthread_mutex_unlock(&mad2_net_mu);
        mad2_net_closesock(s);
        s = MAD2_NET_BAD;
        if (cl) break;
        if (c->error_msg[0]) break;
    }
    freeaddrinfo(res);

    if (sock == MAD2_NET_BAD) {
        pthread_mutex_lock(&mad2_net_mu);
        if (!c->error_msg[0]) snprintf(c->error_msg, sizeof c->error_msg, "connect failed");
        c->state = MAD2_NET_ERROR;
        c->fd = MAD2_NET_BAD;
        pthread_mutex_unlock(&mad2_net_mu);
        mad2_net_worker_exit(c, MAD2_NET_BAD);
        return NULL;
    }

    int stop = 0;
    char buf[4096];
    while (!stop) {
        pthread_mutex_lock(&mad2_net_mu);
        if (c->closing) { pthread_mutex_unlock(&mad2_net_mu); break; }
        if (c->state == MAD2_NET_CONNECTING) c->state = MAD2_NET_CONNECTED;
        mad2_net_flush_locked(c);
        int state = c->state;
        pthread_mutex_unlock(&mad2_net_mu);
        if (state != MAD2_NET_CONNECTED) break;

        int want_write = 0;
        pthread_mutex_lock(&mad2_net_mu);
        want_write = c->out_len > c->out_off;
        pthread_mutex_unlock(&mad2_net_mu);
        int wr = mad2_net_wait_fd(sock, want_write, 25);
        if (wr < 0) {
#ifndef _WIN32
            if (errno == EINTR) continue;
#endif
            pthread_mutex_lock(&mad2_net_mu);
            mad2_net_os_error(c->error_msg, sizeof c->error_msg, "select failed");
            c->state = MAD2_NET_ERROR;
            pthread_mutex_unlock(&mad2_net_mu);
            break;
        }
        if (wr == 0) continue;
        pthread_mutex_lock(&mad2_net_mu);
        int closing = c->closing;
        if (!closing && c->state == MAD2_NET_CONNECTED) mad2_net_flush_locked(c);
        if (c->state != MAD2_NET_CONNECTED) { pthread_mutex_unlock(&mad2_net_mu); break; }
        int n = mad2_net_recv_raw(sock, buf, sizeof buf);
        if (n > 0) {
            mad2_net_feed_locked(c, buf, (size_t)n);
            pthread_mutex_unlock(&mad2_net_mu);
            continue;
        }
        if (n == 0) {
            if (c->state == MAD2_NET_CONNECTED) c->state = MAD2_NET_CLOSED;
            pthread_mutex_unlock(&mad2_net_mu);
            break;
        }
        if (mad2_net_wouldblock()) { pthread_mutex_unlock(&mad2_net_mu); continue; }
        mad2_net_os_error(c->error_msg, sizeof c->error_msg, "recv failed");
        c->state = MAD2_NET_ERROR;
        pthread_mutex_unlock(&mad2_net_mu);
        break;
    }
    mad2_net_worker_exit(c, sock);
    return NULL;
}

static Mad2NetConn *mad2_net_find_locked(long long id) {
    for (int i = 0; i < MAD2_NET_MAX; i++)
        if (mad2_net_c[i].in_use && mad2_net_c[i].id == id) return &mad2_net_c[i];
    return NULL;
}
static int mad2_net_open(const char *owner, const char *host, int port, long long *out_id, char *err, size_t errn) {
    if (!host || !*host || strlen(host) >= 128) { snprintf(err, errn, "bad host name"); return 0; }
    if (port < 1 || port > 65535) { snprintf(err, errn, "bad port"); return 0; }
#ifdef _WIN32
    if (!mad2_net_wsa_done) {
        WSADATA w;
        if (WSAStartup(MAKEWORD(2, 2), &w) != 0) { snprintf(err, errn, "WSAStartup failed"); return 0; }
        mad2_net_wsa_done = 1;
    }
#endif
    pthread_mutex_lock(&mad2_net_mu);
    Mad2NetConn *c = NULL;
    for (int i = 0; i < MAD2_NET_MAX; i++)
        if (!mad2_net_c[i].in_use) { c = &mad2_net_c[i]; break; }
    if (!c) {
        pthread_mutex_unlock(&mad2_net_mu);
        snprintf(err, errn, "too many connections (at most %d)", MAD2_NET_MAX);
        return 0;
    }
    memset(c, 0, sizeof *c);
    c->in_use = 1;
    c->id = mad2_net_next_id++;
    c->fd = MAD2_NET_BAD;
    c->state = MAD2_NET_CONNECTING;
    snprintf(c->owner, sizeof c->owner, "%s", owner ? owner : "");
    snprintf(c->host, sizeof c->host, "%s", host);
    c->port = port;
    int pr = pthread_create(&c->th, NULL, mad2_net_worker, c);
    if (pr != 0) {
        c->in_use = 0;
        pthread_mutex_unlock(&mad2_net_mu);
        snprintf(err, errn, "cannot start network thread");
        return 0;
    }
    pthread_detach(c->th);
    *out_id = c->id;
    pthread_mutex_unlock(&mad2_net_mu);
    return 1;
}
static int mad2_net_send(long long id, const char *data, size_t len, char *err, size_t errn) {
    pthread_mutex_lock(&mad2_net_mu);
    Mad2NetConn *c = mad2_net_find_locked(id);
    if (!c) { pthread_mutex_unlock(&mad2_net_mu); snprintf(err, errn, "bad connection"); return 0; }
    if (c->closing || c->done) { pthread_mutex_unlock(&mad2_net_mu); snprintf(err, errn, "connection is closed"); return 0; }
    if (c->state == MAD2_NET_ERROR) { snprintf(err, errn, "%s", c->error_msg[0] ? c->error_msg : "connection failed"); pthread_mutex_unlock(&mad2_net_mu); return 0; }
    size_t pending = c->out_len - c->out_off;
    if (len > MAD2_NET_OUT_MAX - pending) {
        pthread_mutex_unlock(&mad2_net_mu);
        snprintf(err, errn, "send queue full");
        return 0;
    }
    if (c->out_off > 0 && c->out_off == c->out_len) c->out_off = c->out_len = 0;
    if (c->out_off > 0 && c->out_off + pending + len > c->out_cap) {
        memmove(c->out, c->out + c->out_off, pending);
        c->out_len = pending; c->out_off = 0;
    }
    size_t need = c->out_len + len;
    if (need > c->out_cap) {
        size_t cap = c->out_cap ? c->out_cap : 4096;
        while (cap < need) cap *= 2;
        if (cap > MAD2_NET_OUT_MAX) cap = MAD2_NET_OUT_MAX;
        char *q = realloc(c->out, cap);
        if (!q) { pthread_mutex_unlock(&mad2_net_mu); snprintf(err, errn, "out of memory"); return 0; }
        c->out = q; c->out_cap = cap;
    }
    if (len) memcpy(c->out + c->out_len, data, len);
    c->out_len += len;
    if (c->state == MAD2_NET_CONNECTED) mad2_net_flush_locked(c);
    if (c->state == MAD2_NET_ERROR) { snprintf(err, errn, "%s", c->error_msg[0] ? c->error_msg : "send failed"); pthread_mutex_unlock(&mad2_net_mu); return 0; }
    pthread_mutex_unlock(&mad2_net_mu);
    return 1;
}
static void mad2_net_status_locked(Mad2NetConn *c, char *status, size_t n, char *error, size_t errn) {
    const char *s = "closed";
    if (c->state == MAD2_NET_CONNECTING) s = "connecting";
    else if (c->state == MAD2_NET_CONNECTED) s = "connected";
    else if (c->state == MAD2_NET_ERROR) s = "error";
    else if (c->state == MAD2_NET_CLOSED) s = "closed";
    if (status && n) snprintf(status, n, "%s", s);
    if (error && errn) snprintf(error, errn, "%s", c->error_msg);
}
static int mad2_net_status(long long id, char *status, size_t n, char *error, size_t errn) {
    pthread_mutex_lock(&mad2_net_mu);
    Mad2NetConn *c = mad2_net_find_locked(id);
    if (!c) { pthread_mutex_unlock(&mad2_net_mu); if (status && n) snprintf(status, n, "closed"); if (error && errn) error[0] = 0; return 0; }
    mad2_net_status_locked(c, status, n, error, errn);
    pthread_mutex_unlock(&mad2_net_mu);
    return 1;
}
static int mad2_net_poll(long long id, char **lines, int max, int *count) {
    *count = 0;
    pthread_mutex_lock(&mad2_net_mu);
    Mad2NetConn *c = mad2_net_find_locked(id);
    if (!c) { pthread_mutex_unlock(&mad2_net_mu); return 0; }
    while (c->line_count > 0 && *count < max) {
        char *s = c->lines[c->line_head];
        c->lines[c->line_head] = NULL;
        c->line_head = (c->line_head + 1) % MAD2_NET_MAX_LINES;
        c->line_count--;
        lines[(*count)++] = s;
    }
    pthread_mutex_unlock(&mad2_net_mu);
    return 1;
}
static void mad2_net_close_slot_locked(Mad2NetConn *c) {
    if (c->done) {
        if (c->fd != MAD2_NET_BAD) { mad2_net_closesock(c->fd); c->fd = MAD2_NET_BAD; }
        mad2_net_clear_locked(c);
    } else {
        c->closing = 1;
        if (c->fd != MAD2_NET_BAD) {
#ifdef _WIN32
            shutdown(c->fd, SD_BOTH);
#else
            shutdown(c->fd, SHUT_RDWR);
#endif
        }
    }
}
static int mad2_net_close(long long id) {
    int n = 0;
    pthread_mutex_lock(&mad2_net_mu);
    Mad2NetConn *c = mad2_net_find_locked(id);
    if (c) { mad2_net_close_slot_locked(c); n = 1; }
    pthread_mutex_unlock(&mad2_net_mu);
    return n;
}
static int mad2_net_close_owner(const char *owner) {
    int n = 0;
    pthread_mutex_lock(&mad2_net_mu);
    for (int i = 0; i < MAD2_NET_MAX; i++) {
        Mad2NetConn *c = &mad2_net_c[i];
        if (!c->in_use || strcmp(c->owner, owner ? owner : "")) continue;
        mad2_net_close_slot_locked(c);
        n++;
    }
    pthread_mutex_unlock(&mad2_net_mu);
    return n;
}
static int mad2_net_active(void) {
    int n = 0;
    pthread_mutex_lock(&mad2_net_mu);
    for (int i = 0; i < MAD2_NET_MAX; i++) if (mad2_net_c[i].in_use) n++;
    pthread_mutex_unlock(&mad2_net_mu);
    return n;
}
static long long mad2_net_stamp(void) {
    pthread_mutex_lock(&mad2_net_mu);
    long long s = mad2_net_next_id - 1;
    pthread_mutex_unlock(&mad2_net_mu);
    return s;
}
static void mad2_net_rollback_after(long long stamp) {
    pthread_mutex_lock(&mad2_net_mu);
    for (int i = 0; i < MAD2_NET_MAX; i++)
        if (mad2_net_c[i].in_use && mad2_net_c[i].id > stamp) mad2_net_close_slot_locked(&mad2_net_c[i]);
    pthread_mutex_unlock(&mad2_net_mu);
}
#endif /* !MAD2_UWP */
#endif
