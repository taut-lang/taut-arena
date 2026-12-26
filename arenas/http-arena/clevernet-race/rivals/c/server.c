// arenas/http-arena/clevernet-race/rivals/c/server.c
// Zero-dependency Clang -O3 single-core kqueue/epoll HTTP/1.1 + HTTP/2 (h2c) rival server
// implementing cleverNet's exact "Every answer different" 8-rotating-response contract.
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#if defined(__APPLE__) || defined(__FreeBSD__)
#include <sys/event.h>
#define USE_KQUEUE 1
#else
#include <sys/epoll.h>
#define USE_KQUEUE 0
#endif

#define MAX_CONNS 4096
#define RBUF_CAP  65536
#define WBUF_CAP  131072
#define H2_PREF   "PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n"
#define H2_PREF_LEN 24

static const char *VARIANTS[8] = {
    "aaaa",
    "bbbbbbbbbbb",
    "ccccccccccccccccccc",
    "dddddddddddddddddddddddddd",
    "eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee",
    "fffffffffffffffffffffffffffffffffffffffff",
    "gggggggggggggggggggggggggggggggggggggggggggggggggggg",
    "hhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhh",
};
static const size_t VARIANT_LENS[8] = {4, 11, 19, 26, 34, 41, 52, 60};
static uint8_t STATIC_16K[16384];
static uint8_t STATIC_1K[1024];

static time_t g_date_sec = 0;
static char g_date_str[40];
static size_t g_date_len = 0;

static void refresh_date(void) {
    time_t now = time(NULL);
    if (now != g_date_sec) {
        g_date_sec = now;
        struct tm gmt;
        gmtime_r(&now, &gmt);
        g_date_len = strftime(g_date_str, sizeof(g_date_str), "%a, %d %b %Y %H:%M:%S GMT", &gmt);
    }
}

typedef struct {
    int fd;
    int proto; // 0 = unknown, 1 = h1, 2 = h2c
    int h2_pref_done;
    uint8_t rbuf[RBUF_CAP];
    size_t rlen;
    uint8_t wbuf[WBUF_CAP];
    size_t wlen;
    size_t woff;
    int close_after;
} Conn;

static Conn *g_conns[MAX_CONNS];

static int set_nonblocking(int fd) {
    int fl = fcntl(fd, F_GETFL, 0);
    return (fl < 0) ? -1 : fcntl(fd, F_SETFL, fl | O_NONBLOCK);
}

static void wbuf_append(Conn *c, const void *src, size_t n) {
    if (c->wlen + n <= WBUF_CAP) {
        memcpy(c->wbuf + c->wlen, src, n);
        c->wlen += n;
    }
}

static int parse_u64(const uint8_t *p, size_t n, uint64_t *out) {
    if (n == 0 || n > 19) return 0;
    uint64_t v = 0;
    for (size_t i = 0; i < n; i++) {
        if (p[i] < '0' || p[i] > '9') return 0;
        v = v * 10 + (uint64_t)(p[i] - '0');
    }
    *out = v;
    return 1;
}

static void write_h1_response(Conn *c, const uint8_t *path, size_t plen, int ka) {
    char tmp[384];
    const char *conn_hdr = ka ? "keep-alive" : "close";
    if (plen > 6 && memcmp(path, "/vary/", 6) == 0) {
        uint64_t id = 0;
        parse_u64(path + 6, plen - 6, &id);
        int vid = (int)(id & 7);
        int n = snprintf(tmp, sizeof(tmp),
            "HTTP/1.1 200 OK\r\nServer: c-kqueue\r\nDate: %.*s\r\nContent-Type: text/plain\r\n"
            "X-Variant: %s\r\nContent-Length: 13\r\nConnection: %s\r\n\r\nHello, World!",
            (int)g_date_len, g_date_str, VARIANTS[vid], conn_hdr);
        wbuf_append(c, tmp, (size_t)n);
    } else if ((plen == 10 && memcmp(path, "/plaintext", 10) == 0) || (plen == 1 && path[0] == '/')) {
        int n = snprintf(tmp, sizeof(tmp),
            "HTTP/1.1 200 OK\r\nServer: c-kqueue\r\nDate: %.*s\r\nContent-Type: text/plain\r\n"
            "Content-Length: 13\r\nConnection: %s\r\n\r\nHello, World!",
            (int)g_date_len, g_date_str, conn_hdr);
        wbuf_append(c, tmp, (size_t)n);
    } else if (plen > 7 && memcmp(path, "/users/", 7) == 0) {
        uint64_t id = 0;
        if (!parse_u64(path + 7, plen - 7, &id)) {
            int n = snprintf(tmp, sizeof(tmp),
                "HTTP/1.1 400 Bad Request\r\nContent-Type: text/plain\r\nContent-Length: 11\r\nConnection: %s\r\n\r\nbad request",
                conn_hdr);
            wbuf_append(c, tmp, (size_t)n);
            return;
        }
        char body[64];
        int blen = snprintf(body, sizeof(body), "{\"id\":%llu,\"name\":\"%llu\"}",
            (unsigned long long)id, (unsigned long long)id);
        int n = snprintf(tmp, sizeof(tmp),
            "HTTP/1.1 200 OK\r\nServer: c-kqueue\r\nDate: %.*s\r\nContent-Type: application/json\r\n"
            "Content-Length: %d\r\nConnection: %s\r\n\r\n%s",
            (int)g_date_len, g_date_str, blen, conn_hdr, body);
        wbuf_append(c, tmp, (size_t)n);
    } else if (plen == 15 && memcmp(path, "/static/16k.bin", 15) == 0) {
        int n = snprintf(tmp, sizeof(tmp),
            "HTTP/1.1 200 OK\r\nServer: c-kqueue\r\nDate: %.*s\r\nContent-Type: application/octet-stream\r\n"
            "Content-Length: 16384\r\nConnection: %s\r\n\r\n",
            (int)g_date_len, g_date_str, conn_hdr);
        wbuf_append(c, tmp, (size_t)n);
        wbuf_append(c, STATIC_16K, sizeof(STATIC_16K));
    } else if (plen == 14 && memcmp(path, "/static/1k.bin", 14) == 0) {
        int n = snprintf(tmp, sizeof(tmp),
            "HTTP/1.1 200 OK\r\nServer: c-kqueue\r\nDate: %.*s\r\nContent-Type: application/octet-stream\r\n"
            "Content-Length: 1024\r\nConnection: %s\r\n\r\n",
            (int)g_date_len, g_date_str, conn_hdr);
        wbuf_append(c, tmp, (size_t)n);
        wbuf_append(c, STATIC_1K, sizeof(STATIC_1K));
    } else if (plen == 5 && memcmp(path, "/json", 5) == 0) {
        int n = snprintf(tmp, sizeof(tmp),
            "HTTP/1.1 200 OK\r\nServer: c-kqueue\r\nDate: %.*s\r\nContent-Type: application/json\r\n"
            "Content-Length: 27\r\nConnection: %s\r\n\r\n{\"message\":\"Hello, World!\"}",
            (int)g_date_len, g_date_str, conn_hdr);
        wbuf_append(c, tmp, (size_t)n);
    } else {
        int n = snprintf(tmp, sizeof(tmp),
            "HTTP/1.1 404 Not Found\r\nContent-Type: text/plain\r\nContent-Length: 9\r\nConnection: %s\r\n\r\nnot found",
            conn_hdr);
        wbuf_append(c, tmp, (size_t)n);
    }
}

static void h2_push_hdr(Conn *c, uint32_t len, uint8_t type, uint8_t flags, uint32_t sid) {
    uint8_t h[9];
    h[0] = (uint8_t)((len >> 16) & 255);
    h[1] = (uint8_t)((len >> 8) & 255);
    h[2] = (uint8_t)(len & 255);
    h[3] = type;
    h[4] = flags;
    h[5] = (uint8_t)((sid >> 24) & 127);
    h[6] = (uint8_t)((sid >> 16) & 255);
    h[7] = (uint8_t)((sid >> 8) & 255);
    h[8] = (uint8_t)(sid & 255);
    wbuf_append(c, h, 9);
}

static size_t h2_push_int(uint8_t *dst, uint32_t val, int prefix, uint8_t mask) {
    uint32_t maxp = (1u << prefix) - 1u;
    if (val < maxp) {
        dst[0] = (uint8_t)(mask | val);
        return 1;
    }
    dst[0] = (uint8_t)(mask | maxp);
    size_t k = 1;
    uint32_t rem = val - maxp;
    while (rem >= 128) {
        dst[k++] = (uint8_t)((rem & 127) | 128);
        rem >>= 7;
    }
    dst[k++] = (uint8_t)(rem & 127);
    return k;
}

static size_t h2_read_int(const uint8_t *buf, size_t off, size_t end, int prefix, uint32_t *out) {
    if (off >= end) return 0;
    uint32_t maxp = (1u << prefix) - 1u;
    uint32_t v = buf[off] & maxp;
    if (v < maxp) {
        *out = v;
        return off + 1;
    }
    size_t pos = off + 1;
    uint32_t shift = 0;
    while (pos < end && shift <= 28) {
        uint8_t b = buf[pos++];
        v += ((uint32_t)(b & 127)) << shift;
        if ((b & 128) == 0) {
            *out = v;
            return pos;
        }
        shift += 7;
    }
    return 0;
}

static void write_h2_response(Conn *c, uint32_t sid, const uint8_t *path, size_t plen) {
    uint8_t hb[256];
    size_t hl = 0;
    const uint8_t *body = (const uint8_t *)"Hello, World!";
    size_t blen = 13;
    char jbuf[64];

    hb[hl++] = 0x88; // :status 200
    if (plen > 6 && memcmp(path, "/vary/", 6) == 0) {
        uint64_t id = 0;
        parse_u64(path + 6, plen - 6, &id);
        int vid = (int)(id & 7);
        // content-type (static 31)
        hl += h2_push_int(hb + hl, 31, 4, 0);
        hl += h2_push_int(hb + hl, 10, 7, 0);
        memcpy(hb + hl, "text/plain", 10); hl += 10;
        // x-variant literal
        hb[hl++] = 0;
        hl += h2_push_int(hb + hl, 9, 7, 0);
        memcpy(hb + hl, "x-variant", 9); hl += 9;
        hl += h2_push_int(hb + hl, (uint32_t)VARIANT_LENS[vid], 7, 0);
        memcpy(hb + hl, VARIANTS[vid], VARIANT_LENS[vid]); hl += VARIANT_LENS[vid];
        // content-length (static 28)
        hl += h2_push_int(hb + hl, 28, 4, 0);
        hl += h2_push_int(hb + hl, 2, 7, 0);
        memcpy(hb + hl, "13", 2); hl += 2;
    } else if (plen > 7 && memcmp(path, "/users/", 7) == 0) {
        uint64_t id = 0;
        parse_u64(path + 7, plen - 7, &id);
        blen = (size_t)snprintf(jbuf, sizeof(jbuf), "{\"id\":%llu,\"name\":\"%llu\"}",
            (unsigned long long)id, (unsigned long long)id);
        body = (const uint8_t *)jbuf;
        hl += h2_push_int(hb + hl, 31, 4, 0);
        hl += h2_push_int(hb + hl, 16, 7, 0);
        memcpy(hb + hl, "application/json", 16); hl += 16;
    } else if (plen == 15 && memcmp(path, "/static/16k.bin", 15) == 0) {
        body = STATIC_16K;
        blen = sizeof(STATIC_16K);
        hl += h2_push_int(hb + hl, 31, 4, 0);
        hl += h2_push_int(hb + hl, 24, 7, 0);
        memcpy(hb + hl, "application/octet-stream", 24); hl += 24;
    } else {
        hl += h2_push_int(hb + hl, 31, 4, 0);
        hl += h2_push_int(hb + hl, 10, 7, 0);
        memcpy(hb + hl, "text/plain", 10); hl += 10;
    }
    h2_push_hdr(c, (uint32_t)hl, 1, 4, sid); // HEADERS END_HEADERS
    wbuf_append(c, hb, hl);
    h2_push_hdr(c, (uint32_t)blen, 0, 1, sid); // DATA END_STREAM
    wbuf_append(c, body, blen);
}

static void process_h2(Conn *c) {
    size_t pos = 0;
    if (!c->h2_pref_done) {
        if (c->rlen < H2_PREF_LEN) return;
        c->h2_pref_done = 1;
        pos = H2_PREF_LEN;
        // Server SETTINGS (HEADER_TABLE_SIZE=0, MAX_CONCURRENT_STREAMS=256, INITIAL_WINDOW_SIZE=1048576)
        uint8_t sp[18] = {0,1,0,0,0,0, 0,3,0,0,1,0, 0,4,0,16,0,0};
        h2_push_hdr(c, 18, 4, 0, 0);
        wbuf_append(c, sp, 18);
        uint8_t wu[4] = {0,16,0,0};
        h2_push_hdr(c, 4, 8, 0, 0);
        wbuf_append(c, wu, 4);
    }
    while (c->rlen - pos >= 9) {
        const uint8_t *f = c->rbuf + pos;
        uint32_t flen = ((uint32_t)f[0] << 16) | ((uint32_t)f[1] << 8) | f[2];
        uint8_t ftype = f[3];
        uint8_t flags = f[4];
        uint32_t sid = (((uint32_t)(f[5] & 127)) << 24) | ((uint32_t)f[6] << 16) | ((uint32_t)f[7] << 8) | f[8];
        if (9 + flen > c->rlen - pos) break;
        const uint8_t *pay = f + 9;
        pos += 9 + flen;
        if (ftype == 4 && !(flags & 1)) {
            h2_push_hdr(c, 0, 4, 1, 0); // SETTINGS ACK
        } else if (ftype == 6 && !(flags & 1) && flen == 8) {
            h2_push_hdr(c, 8, 6, 1, 0);
            wbuf_append(c, pay, 8);
        } else if (ftype == 1) {
            size_t hpos = 0, hend = flen;
            if ((flags & 8) && hpos < hend) { uint8_t pad = pay[hpos++]; if (pad <= hend - hpos) hend -= pad; }
            if ((flags & 32) && hend - hpos >= 5) hpos += 5;
            const uint8_t *path = (const uint8_t *)"/";
            size_t plen = 1;
            while (hpos < hend) {
                uint8_t b = pay[hpos];
                uint32_t idx = 0;
                if (b & 128) {
                    hpos = h2_read_int(pay, hpos, hend, 7, &idx);
                    if (!hpos) break;
                    if (idx == 4) { path = (const uint8_t *)"/"; plen = 1; }
                } else if (b & 64) {
                    hpos = h2_read_int(pay, hpos, hend, 6, &idx);
                    if (!hpos) break;
                    int is_p = (idx == 4 || idx == 5);
                    if (idx == 0) {
                        uint32_t nl = 0;
                        hpos = h2_read_int(pay, hpos, hend, 7, &nl);
                        if (!hpos || nl > hend - hpos) break;
                        is_p = (nl == 5 && memcmp(pay + hpos, ":path", 5) == 0);
                        hpos += nl;
                    }
                    uint32_t vl = 0;
                    hpos = h2_read_int(pay, hpos, hend, 7, &vl);
                    if (!hpos || vl > hend - hpos) break;
                    if (is_p) { path = pay + hpos; plen = vl; }
                    hpos += vl;
                } else if (b & 32) {
                    hpos = h2_read_int(pay, hpos, hend, 5, &idx);
                    if (!hpos) break;
                } else {
                    hpos = h2_read_int(pay, hpos, hend, 4, &idx);
                    if (!hpos) break;
                    int is_p = (idx == 4 || idx == 5);
                    if (idx == 0) {
                        uint32_t nl = 0;
                        hpos = h2_read_int(pay, hpos, hend, 7, &nl);
                        if (!hpos || nl > hend - hpos) break;
                        is_p = (nl == 5 && memcmp(pay + hpos, ":path", 5) == 0);
                        hpos += nl;
                    }
                    uint32_t vl = 0;
                    hpos = h2_read_int(pay, hpos, hend, 7, &vl);
                    if (!hpos || vl > hend - hpos) break;
                    if (is_p) { path = pay + hpos; plen = vl; }
                    hpos += vl;
                }
            }
            write_h2_response(c, sid, path, plen);
        }
    }
    if (pos > 0) {
        if (pos < c->rlen) memmove(c->rbuf, c->rbuf + pos, c->rlen - pos);
        c->rlen -= pos;
    }
}

static void process_h1(Conn *c) {
    size_t pos = 0;
    while (pos < c->rlen) {
        uint8_t *start = c->rbuf + pos;
        size_t rem = c->rlen - pos;
        // Find \r\n\r\n
        size_t end = 0;
        int found = 0;
        for (size_t i = 0; i + 3 < rem; i++) {
            if (start[i] == '\r' && start[i + 1] == '\n' && start[i + 2] == '\r' && start[i + 3] == '\n') {
                end = i + 4;
                found = 1;
                break;
            }
        }
        if (!found) break;
        // Extract path between first two spaces
        size_t sp1 = 0;
        while (sp1 < end && start[sp1] != ' ') sp1++;
        size_t pstart = sp1 + 1;
        size_t sp2 = pstart;
        while (sp2 < end && start[sp2] != ' ' && start[sp2] != '?') sp2++;
        write_h1_response(c, start + pstart, (sp2 > pstart) ? (sp2 - pstart) : 0, 1);
        pos += end;
        if (c->wlen > WBUF_CAP - 32768) break;
    }
    if (pos > 0) {
        if (pos < c->rlen) memmove(c->rbuf, c->rbuf + pos, c->rlen - pos);
        c->rlen -= pos;
    }
}

static int flush_conn(Conn *c) {
    while (c->woff < c->wlen) {
        ssize_t n = write(c->fd, c->wbuf + c->woff, c->wlen - c->woff);
        if (n > 0) {
            c->woff += (size_t)n;
        } else if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            return 1;
        } else {
            return -1;
        }
    }
    c->wlen = 0;
    c->woff = 0;
    return c->close_after ? 0 : 1;
}

static void close_conn(int evfd, Conn *c) {
    if (!c) return;
    int fd = c->fd;
#if !USE_KQUEUE
    epoll_ctl(evfd, EPOLL_CTL_DEL, fd, NULL);
#else
    (void)evfd;
#endif
    close(fd);
    if (fd >= 0 && fd < MAX_CONNS) g_conns[fd] = NULL;
    free(c);
}

int main(int argc, char **argv) {
    const char *host = "127.0.0.1";
    int port = 8080;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--listen") == 0 && i + 1 < argc) {
            const char *arg = argv[++i];
            const char *colon = strrchr(arg, ':');
            if (colon) port = atoi(colon + 1);
        } else if (strcmp(argv[i], "--port") == 0 && i + 1 < argc) {
            port = atoi(argv[++i]);
        }
    }
    signal(SIGPIPE, SIG_IGN);
    for (size_t i = 0; i < sizeof(STATIC_16K); i++) STATIC_16K[i] = (uint8_t)('A' + (i % 26));
    for (size_t i = 0; i < sizeof(STATIC_1K); i++) STATIC_1K[i] = (uint8_t)('A' + (i % 26));
    refresh_date();

    int lfd = socket(AF_INET, SOCK_STREAM, 0);
    if (lfd < 0) return 1;
    int one = 1;
    setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
#ifdef SO_REUSEPORT
    setsockopt(lfd, SOL_SOCKET, SO_REUSEPORT, &one, sizeof(one));
#endif
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)port);
    inet_pton(AF_INET, host, &addr.sin_addr);
    if (bind(lfd, (struct sockaddr *)&addr, sizeof(addr)) < 0) return 1;
    if (listen(lfd, 4096) < 0) return 1;
    set_nonblocking(lfd);

#if USE_KQUEUE
    int kq = kqueue();
    struct kevent kev;
    EV_SET(&kev, lfd, EVFILT_READ, EV_ADD, 0, 0, NULL);
    kevent(kq, &kev, 1, NULL, 0, NULL);
    struct kevent events[256];
    for (;;) {
        refresh_date();
        struct timespec ts = {0, 10000000};
        int nev = kevent(kq, NULL, 0, events, 256, &ts);
        for (int i = 0; i < nev; i++) {
            int fd = (int)events[i].ident;
            if (fd == lfd) {
                for (;;) {
                    int cfd = accept(lfd, NULL, NULL);
                    if (cfd < 0) break;
                    if (cfd >= MAX_CONNS) { close(cfd); continue; }
                    set_nonblocking(cfd);
                    setsockopt(cfd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
                    Conn *c = (Conn *)calloc(1, sizeof(Conn));
                    c->fd = cfd;
                    g_conns[cfd] = c;
                    EV_SET(&kev, cfd, EVFILT_READ, EV_ADD, 0, 0, NULL);
                    kevent(kq, &kev, 1, NULL, 0, NULL);
                }
            } else if (fd >= 0 && fd < MAX_CONNS && g_conns[fd]) {
                Conn *c = g_conns[fd];
                if (events[i].filter == EVFILT_WRITE) {
                    int wr = flush_conn(c);
                    if (wr <= 0) { close_conn(kq, c); continue; }
                    if (c->wlen == 0) {
                        EV_SET(&kev, fd, EVFILT_WRITE, EV_DELETE, 0, 0, NULL);
                        kevent(kq, &kev, 1, NULL, 0, NULL);
                    }
                } else {
                    int closed = 0;
                    for (;;) {
                        if (c->rlen >= RBUF_CAP) break;
                        ssize_t n = read(fd, c->rbuf + c->rlen, RBUF_CAP - c->rlen);
                        if (n > 0) {
                            c->rlen += (size_t)n;
                        } else if (n == 0) {
                            closed = 1;
                            break;
                        } else {
                            if (errno != EAGAIN && errno != EWOULDBLOCK) closed = 1;
                            break;
                        }
                    }
                    if (c->rlen > 0) {
                        if (c->proto == 0) {
                            if (c->rlen >= H2_PREF_LEN && memcmp(c->rbuf, H2_PREF, H2_PREF_LEN) == 0) {
                                c->proto = 2;
                            } else if (c->rlen >= H2_PREF_LEN || memcmp(c->rbuf, H2_PREF, c->rlen) != 0) {
                                c->proto = 1;
                            }
                        }
                        if (c->proto == 1) process_h1(c);
                        else if (c->proto == 2) process_h2(c);
                        int wr = flush_conn(c);
                        if (wr <= 0) { close_conn(kq, c); continue; }
                        if (c->wlen > c->woff) {
                            EV_SET(&kev, fd, EVFILT_WRITE, EV_ADD, 0, 0, NULL);
                            kevent(kq, &kev, 1, NULL, 0, NULL);
                        }
                    }
                    if (closed) close_conn(kq, c);
                }
            }
        }
    }
#else
    int ep = epoll_create1(0);
    struct epoll_event ev;
    ev.events = EPOLLIN;
    ev.data.fd = lfd;
    epoll_ctl(ep, EPOLL_CTL_ADD, lfd, &ev);
    struct epoll_event events[256];
    for (;;) {
        refresh_date();
        int nev = epoll_wait(ep, events, 256, 10);
        for (int i = 0; i < nev; i++) {
            int fd = events[i].data.fd;
            if (fd == lfd) {
                for (;;) {
                    int cfd = accept(lfd, NULL, NULL);
                    if (cfd < 0) break;
                    if (cfd >= MAX_CONNS) { close(cfd); continue; }
                    set_nonblocking(cfd);
                    setsockopt(cfd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
                    Conn *c = (Conn *)calloc(1, sizeof(Conn));
                    c->fd = cfd;
                    g_conns[cfd] = c;
                    ev.events = EPOLLIN;
                    ev.data.fd = cfd;
                    epoll_ctl(ep, EPOLL_CTL_ADD, cfd, &ev);
                }
            } else if (fd >= 0 && fd < MAX_CONNS && g_conns[fd]) {
                Conn *c = g_conns[fd];
                if (events[i].events & EPOLLOUT) {
                    int wr = flush_conn(c);
                    if (wr <= 0) { close_conn(ep, c); continue; }
                    if (c->wlen == 0) {
                        ev.events = EPOLLIN;
                        ev.data.fd = fd;
                        epoll_ctl(ep, EPOLL_CTL_MOD, fd, &ev);
                    }
                }
                if (events[i].events & EPOLLIN) {
                    int closed = 0;
                    for (;;) {
                        if (c->rlen >= RBUF_CAP) break;
                        ssize_t n = read(fd, c->rbuf + c->rlen, RBUF_CAP - c->rlen);
                        if (n > 0) c->rlen += (size_t)n;
                        else if (n == 0) { closed = 1; break; }
                        else { if (errno != EAGAIN && errno != EWOULDBLOCK) closed = 1; break; }
                    }
                    if (c->rlen > 0) {
                        if (c->proto == 0) {
                            if (c->rlen >= H2_PREF_LEN && memcmp(c->rbuf, H2_PREF, H2_PREF_LEN) == 0) c->proto = 2;
                            else if (c->rlen >= H2_PREF_LEN || memcmp(c->rbuf, H2_PREF, c->rlen) != 0) c->proto = 1;
                        }
                        if (c->proto == 1) process_h1(c);
                        else if (c->proto == 2) process_h2(c);
                        int wr = flush_conn(c);
                        if (wr <= 0) { close_conn(ep, c); continue; }
                        if (c->wlen > c->woff) {
                            ev.events = EPOLLIN | EPOLLOUT;
                            ev.data.fd = fd;
                            epoll_ctl(ep, EPOLL_CTL_MOD, fd, &ev);
                        }
                    }
                    if (closed) close_conn(ep, c);
                }
            }
        }
    }
#endif
    return 0;
}
