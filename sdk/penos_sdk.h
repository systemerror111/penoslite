/* PenOS Lite SDK v1.0 (header-only, POSIX C, static-musl friendly).
 * Compile with: zig cc -target arm-linux-musleabi -O2 -static \
 *     -DPENOS_PPK_ID='"com.example.hello"' -I<sdk> hello.c -o hello
 */
#ifndef PENOS_SDK_H
#define PENOS_SDK_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define PENOS_SDK_VERSION "1.0"
#define PENOS_PANEL_VERSION "0.6"
#define PENOS_ROOT "/sys_data/panel"
#define PENOS_HTTP_PORT 8080

#ifndef PENOS_PPK_ID
#define PENOS_PPK_ID "unknown"
#endif

/* Directory of the running package (PPK_DIR env, else /sys_data/panel/ppk/<id>/current). */
static const char *penos_dir(void) {
    const char *d = getenv("PPK_DIR");
    if (d && *d) return d;
    static char buf[256];
    snprintf(buf, sizeof buf, "%s/ppk/%s/current", PENOS_ROOT, PENOS_PPK_ID);
    return buf;
}

/* Append a line to /sys_data/panel/logs/<id>.log */
static void penos_log(const char *msg) {
    char p[256];
    snprintf(p, sizeof p, "%s/logs/%s.log", PENOS_ROOT, PENOS_PPK_ID);
    FILE *f = fopen(p, "a");
    if (f) {
        fprintf(f, "%s\n", msg ? msg : "");
        fclose(f);
    }
}

static void penos_urlencode(const char *in, char *out, size_t n) {
    static const char hex[] = "0123456789ABCDEF";
    size_t o = 0;
    for (const unsigned char *p = (const unsigned char *)in; *p && o + 4 < n; p++) {
        if ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
            (*p >= '0' && *p <= '9') || *p == '-' || *p == '_' || *p == '.' || *p == '~') {
            out[o++] = (char)*p;
        } else {
            out[o++] = '%';
            out[o++] = hex[*p >> 4];
            out[o++] = hex[*p & 15];
        }
    }
    out[o] = 0;
}

/* Simple HTTP/1.1 request to the local panel API (127.0.0.1:8080).
 * Returns response body length, or -1. body may be NULL for GET.
 */
static int penos_http(const char *method, const char *path, const char *ctype,
                      const char *body, char *out, size_t outn) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons(PENOS_HTTP_PORT);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(fd, (struct sockaddr *)&a, sizeof a) != 0) {
        close(fd);
        return -1;
    }
    size_t blen = body ? strlen(body) : 0;
    char hdr[1024];
    int hn = snprintf(hdr, sizeof hdr,
                      "%s %s HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n"
                      "Content-Type: %s\r\nContent-Length: %zu\r\n\r\n",
                      method, path, ctype ? ctype : "application/x-www-form-urlencoded",
                      blen);
    if (hn > 0) (void)!write(fd, hdr, (size_t)hn);
    if (blen) (void)!write(fd, body, blen);
    char buf[2048];
    size_t n = 0, total = 0;
    int in_body = 0, header_done = 0;
    char hbuf[4096];
    size_t hlen = 0;
    ssize_t r;
    while ((r = read(fd, buf, sizeof buf)) > 0) {
        for (ssize_t i = 0; i < r; i++) {
            if (!header_done) {
                if (hlen < sizeof hbuf - 1) hbuf[hlen++] = buf[i];
                hbuf[hlen] = 0;
                char *end = strstr(hbuf, "\r\n\r\n");
                if (end) {
                    header_done = 1;
                    in_body = 1;
                    size_t used = (size_t)(end + 4 - hbuf);
                    size_t extra = hlen - used;
                    if (extra && out && n < outn - 1) {
                        size_t c = extra < outn - 1 - n ? extra : outn - 1 - n;
                        memcpy(out + n, hbuf + used, c);
                        n += c;
                    }
                    hlen = 0;
                }
            } else if (in_body && out && n < outn - 1) {
                out[n++] = buf[i];
            }
            total++;
        }
    }
    close(fd);
    if (out && outn) out[n] = 0;
    return in_body ? (int)n : -1;
}

/* Show a toast/notification on the pen (POST /api/push). */
static int penos_notify(const char *text) {
    char enc[512], body[600], out[256];
    penos_urlencode(text ? text : "", enc, sizeof enc);
    snprintf(body, sizeof body, "text=%s", enc);
    return penos_http("POST", "/api/push", "application/x-www-form-urlencoded",
                      body, out, sizeof out) >= 0 ? 0 : -1;
}

/* Simple persistent key/value store under /sys_data/panel/config/sdk_<key>. */
static int penos_state_set(const char *key, const char *val) {
    char p[256];
    snprintf(p, sizeof p, "%s/config/sdk_%s", PENOS_ROOT, key);
    FILE *f = fopen(p, "w");
    if (!f) return -1;
    fputs(val ? val : "", f);
    fclose(f);
    return 0;
}
static int penos_state_get(const char *key, char *out, size_t n) {
    char p[256];
    snprintf(p, sizeof p, "%s/config/sdk_%s", PENOS_ROOT, key);
    FILE *f = fopen(p, "r");
    if (!f) return -1;
    if (!fgets(out, (int)n, f)) {
        fclose(f);
        return -1;
    }
    fclose(f);
    out[strcspn(out, "\r\n")] = 0;
    return 0;
}

/* Read panel status JSON (GET /api/status). */
static int penos_status(char *out, size_t n) {
    return penos_http("GET", "/api/status", NULL, NULL, out, n);
}

#endif /* PENOS_SDK_H */
