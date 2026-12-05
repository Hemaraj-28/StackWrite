/* Minimal single-threaded HTTP server (POSIX sockets, no libraries).
   Requests are handled one at a time, so editor state needs no locks. */
#ifdef _WIN32                     /* Windows (MinGW): Winsock */
#include <winsock2.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define strncasecmp _strnicmp
#define close closesocket
#else                             /* Linux, macOS */
#define _POSIX_C_SOURCE 200809L
#include <arpa/inet.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#endif
#include "editor.h"

#define SESSIONS 64
#define REQ_MAX (DOC_MAX + 8192)

/* One editor per browser tab; the least recently used slot is recycled. */
typedef struct { char id[33]; unsigned long used; Editor ed; } Session;
static Session sessions[SESSIONS];
static unsigned long ticks;

static Editor *session_get(const char *id) {
    Session *lru = &sessions[0];
    for (int i = 0; i < SESSIONS; i++) {
        if (strcmp(sessions[i].id, id) == 0) {
            sessions[i].used = ++ticks;
            return &sessions[i].ed;
        }
        if (sessions[i].used < lru->used) lru = &sessions[i];
    }
    editor_free(&lru->ed);
    editor_init(&lru->ed);
    snprintf(lru->id, sizeof lru->id, "%s", id);
    lru->used = ++ticks;
    return &lru->ed;
}

/* ---- growable string for responses ---- */
typedef struct { char *p; size_t n, cap; } Buf;

static void put(Buf *b, const char *s, size_t n) {
    if (b->n + n + 1 > b->cap) {
        b->cap = (b->n + n + 1) * 2;
        b->p = realloc(b->p, b->cap);
        if (!b->p) exit(1);
    }
    memcpy(b->p + b->n, s, n);
    b->n += n;
    b->p[b->n] = '\0';
}
static void puts_(Buf *b, const char *s) { put(b, s, strlen(s)); }

static void json_str(Buf *b, const char *s, size_t max) {
    size_t n = strlen(s), cut = n > max ? max : n;
    while (cut < n && cut > 0 && ((unsigned char)s[cut] & 0xC0) == 0x80) cut--;
    puts_(b, "\"");
    for (size_t i = 0; i < cut; i++) {
        unsigned char c = (unsigned char)s[i];
        char esc[8];
        if (c == '"' || c == '\\') { esc[0] = '\\'; esc[1] = (char)c; put(b, esc, 2); }
        else if (c < 0x20) { snprintf(esc, sizeof esc, "\\u%04x", c); puts_(b, esc); }
        else put(b, s + i, 1);
    }
    if (cut < n) puts_(b, "...");
    puts_(b, "\"");
}

static void json_stack(Buf *b, const Stack *s) {
    char num[80];
    puts_(b, "[");
    for (int d = 0; d < s->size; d++) {          /* top first */
        Operation *op = stack_peek(s, d);
        if (d) puts_(b, ",");
        snprintf(num, sizeof num, "{\"t\":%ld,\"pos\":%zu,\"removed\":", op->when, op->pos);
        puts_(b, num);
        json_str(b, op->removed, 24);
        puts_(b, ",\"inserted\":");
        json_str(b, op->inserted, 24);
        puts_(b, "}");
    }
    puts_(b, "]");
}

static void send_all(int fd, const char *p, size_t n) {
    while (n) {
        int w = (int)send(fd, p, (int)n, 0);
        if (w <= 0) return;
        p += w; n -= (size_t)w;
    }
}

static void respond(int fd, const char *status, const char *type,
                    const char *body, size_t n) {
    char h[256];
    int m = snprintf(h, sizeof h,
        "HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\n"
        "Cache-Control: no-store\r\nConnection: close\r\n\r\n", status, type, n);
    send_all(fd, h, (size_t)m);
    send_all(fd, body, n);
}

static void error(int fd, const char *status) {
    respond(fd, status, "text/plain", status, strlen(status));
}

static void send_state(int fd, const Editor *e, const char *status) {
    Buf b = {0};
    puts_(&b, "{\"text\":");
    json_str(&b, e->text, DOC_MAX);
    puts_(&b, ",\"undo\":");
    json_stack(&b, &e->undo);
    puts_(&b, ",\"redo\":");
    json_stack(&b, &e->redo);
    puts_(&b, "}");
    respond(fd, status, "application/json; charset=utf-8", b.p, b.n);
    free(b.p);
}

static int param(const char *query, const char *key, char *out, size_t cap) {
    size_t k = strlen(key);
    for (const char *p = query; p && *p; ) {
        if (strncmp(p, key, k) == 0 && p[k] == '=') {
            size_t n = strcspn(p + k + 1, "&");
            if (n >= cap) return 0;
            memcpy(out, p + k + 1, n);
            out[n] = '\0';
            return 1;
        }
        p = strchr(p, '&');
        if (p) p++;
    }
    return 0;
}

static int num_param(const char *q, const char *key, size_t *out) {
    char v[16];
    if (!param(q, key, v, sizeof v) || !*v || v[strspn(v, "0123456789")]) return 0;
    *out = strtoul(v, NULL, 10);
    return 1;
}

static void serve_index(int fd) {
    FILE *f = fopen("public/index.html", "rb");
    if (!f) { error(fd, "404 Not Found"); return; }
    Buf b = {0};
    char chunk[4096];
    size_t n;
    while ((n = fread(chunk, 1, sizeof chunk, f)) > 0) put(&b, chunk, n);
    fclose(f);
    respond(fd, "200 OK", "text/html; charset=utf-8", b.p ? b.p : "", b.n);
    free(b.p);
}

static void handle(int fd) {
    static char req[REQ_MAX + 1];
    size_t got = 0, need = 0, clen = 0;
    char *body = NULL;
    time_t start = time(NULL);

    while (got < REQ_MAX) {
        int r = (int)recv(fd, req + got, (int)(REQ_MAX - got), 0);
        if (r <= 0 || time(NULL) - start > 5) return;
        got += (size_t)r;
        req[got] = '\0';
        if (!body) {
            char *end = strstr(req, "\r\n\r\n");
            if (!end) continue;
            body = end + 4;
            for (char *l = strstr(req, "\r\n"); l && l < end; l = strstr(l + 2, "\r\n"))
                if (strncasecmp(l + 2, "Content-Length:", 15) == 0)
                    clen = strtoul(l + 17, NULL, 10);
            if (clen > DOC_MAX) { error(fd, "413 Payload Too Large"); return; }
            need = (size_t)(body - req) + clen;
        }
        if (got >= need) break;
    }
    if (!body || got < need) { error(fd, "400 Bad Request"); return; }

    char method[8], url[512];
    if (sscanf(req, "%7s %511s", method, url) != 2) { error(fd, "400 Bad Request"); return; }
    char *query = strchr(url, '?');
    if (query) *query++ = '\0';

    if (strcmp(method, "GET") == 0 && strcmp(url, "/") == 0) { serve_index(fd); return; }
    if (strncmp(url, "/api/", 5) != 0) { error(fd, "404 Not Found"); return; }

    char sid[33];
    if (!query || !param(query, "sid", sid, sizeof sid) || !*sid) {
        error(fd, "400 Bad Request"); return;
    }
    Editor *e = session_get(sid);
    const char *status = "200 OK";

    if (strcmp(method, "GET") == 0 && strcmp(url, "/api/state") == 0) {
        /* just return the state */
    } else if (strcmp(method, "POST") != 0) {
        error(fd, "405 Method Not Allowed"); return;
    } else if (strcmp(url, "/api/edit") == 0) {
        size_t pos, del, base;
        if (!num_param(query, "pos", &pos) || !num_param(query, "del", &del) ||
            !num_param(query, "base", &base)) { error(fd, "400 Bad Request"); return; }
        /* `base` = document length the client thinks we have */
        if (base != e->len || editor_edit(e, pos, del, body, clen) != 0)
            status = "409 Conflict";
    } else if (strcmp(url, "/api/undo") == 0) {
        editor_undo(e);
    } else if (strcmp(url, "/api/redo") == 0) {
        editor_redo(e);
    } else if (strcmp(url, "/api/jump") == 0) {
        size_t to;
        if (!num_param(query, "to", &to)) { error(fd, "400 Bad Request"); return; }
        if (editor_jump(e, to) != 0) status = "409 Conflict";
    } else {
        error(fd, "404 Not Found"); return;
    }
    send_state(fd, e, status);
}

#define PENDING 32

static void set_timeouts(int fd) {
#ifdef _WIN32
    DWORD t = 2000;
#else
    struct timeval t = {2, 0};
#endif
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, (const char *)&t, sizeof t);
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, (const char *)&t, sizeof t);
}

int main(void) {
    const char *env = getenv("PORT");
    int port = env ? atoi(env) : 8080;
#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return 1;
#else
    signal(SIGPIPE, SIG_IGN);
#endif
    int srv = (int)socket(AF_INET, SOCK_STREAM, 0);
    if (srv < 0) { perror("socket"); return 1; }

    struct sockaddr_in a = {0};
    a.sin_family = AF_INET;
    a.sin_port = htons((unsigned short)port);
#ifdef _WIN32
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);   /* this laptop only */
#else
    int yes = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
    a.sin_addr.s_addr = htonl(INADDR_ANY);
#endif
    if (bind(srv, (struct sockaddr *)&a, sizeof a) != 0 || listen(srv, 64) != 0) {
        fprintf(stderr, "Cannot use port %d. Is the server already running?\n", port);
        return 1;
    }

    for (int i = 0; i < SESSIONS; i++) editor_init(&sessions[i].ed);
    printf("Open http://localhost:%d in your browser (Ctrl+C to stop)\n", port);
    fflush(stdout);

    /* Browsers open spare connections that stay silent. select() lets us
       serve only the ones that have actually sent something. */
    int fds[PENDING];
    time_t since[PENDING];
    int count = 0;
    for (;;) {
        fd_set ready;
        FD_ZERO(&ready);
        FD_SET(srv, &ready);
        int top = srv;
        for (int i = 0; i < count; i++) {
            FD_SET(fds[i], &ready);
            if (fds[i] > top) top = fds[i];
        }
        struct timeval tick = {1, 0};
        if (select(top + 1, &ready, NULL, NULL, &tick) < 0) continue;

        time_t now = time(NULL);
        for (int i = count - 1; i >= 0; i--) {
            int readable = FD_ISSET(fds[i], &ready);
            if (readable) handle(fds[i]);
            if (readable || now - since[i] > 30) {
                close(fds[i]);
                count--;
                fds[i] = fds[count];
                since[i] = since[count];
            }
        }
        if (FD_ISSET(srv, &ready)) {
            int fd = (int)accept(srv, NULL, NULL);
            if (fd < 0) continue;
            if (count == PENDING) { close(fds[0]); fds[0] = fds[--count]; since[0] = since[count]; }
            set_timeouts(fd);
            fds[count] = fd;
            since[count++] = now;
        }
    }
}
