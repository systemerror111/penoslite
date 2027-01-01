#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

typedef struct ssl_st SSL;
typedef struct ssl_ctx_st SSL_CTX;
typedef struct ssl_method_st SSL_METHOD;
extern const SSL_METHOD *TLS_client_method(void);
extern SSL_CTX *SSL_CTX_new(const SSL_METHOD *);
extern void SSL_CTX_free(SSL_CTX *);
extern SSL *SSL_new(SSL_CTX *);
extern void SSL_free(SSL *);
extern int SSL_set_fd(SSL *, int);
extern long SSL_ctrl(SSL *, int, long, void *);
extern int SSL_connect(SSL *);
extern int SSL_write(SSL *, const void *, int);
extern int SSL_read(SSL *, void *, int);
extern int SSL_get_error(SSL *, int);
extern void SSL_CTX_set_verify(SSL_CTX *, int, void *);
extern int SSL_shutdown(SSL *);

static int hexval(int c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static char *dechunk(const char *body, size_t len) {
    char *out = malloc(len + 1);
    if (!out) return NULL;
    size_t oi = 0, i = 0;
    while (i < len) {
        size_t start = i;
        while (i < len && body[i] != '\r' && body[i] != '\n') i++;
        if (i <= start) break;
        size_t n = 0;
        for (size_t k = start; k < i; k++) {
            int h = hexval((unsigned char)body[k]);
            if (h < 0) break;
            n = n * 16 + (size_t)h;
        }
        if (n == 0) break;
        while (i < len && body[i] != '\n') i++;
        if (i < len) i++;
        if (i + n > len) n = len - i;
        memcpy(out + oi, body + i, n);
        oi += n;
        i += n;
        while (i < len && body[i] != '\n') i++;
        if (i < len) i++;
    }
    out[oi] = 0;
    return out;
}

int main(int argc, char **argv) {
    if (argc != 3 && argc != 4) {
        fprintf(stderr, "usage: store_get URL OUT [timeout_sec]\n");
        return 2;
    }
    int timeout = argc == 4 ? atoi(argv[3]) : 90;
    if (timeout <= 0) timeout = 90;
    signal(SIGALRM, SIG_DFL);
    alarm((unsigned)timeout);
    const char *url = argv[1];
    if (strncmp(url, "https://", 8) != 0) {
        fprintf(stderr, "only https supported\n");
        return 2;
    }
    const char *hostp = url + 8;
    const char *slash = strchr(hostp, '/');
    char host[256], path[1024];
    if (slash) {
        size_t hl = (size_t)(slash - hostp);
        if (hl >= sizeof host) return 2;
        memcpy(host, hostp, hl);
        host[hl] = 0;
        strncpy(path, slash, sizeof path - 1);
        path[sizeof path - 1] = 0;
    } else {
        strncpy(host, hostp, sizeof host - 1);
        host[sizeof host - 1] = 0;
        strcpy(path, "/");
    }
    char *colon = strchr(host, ':');
    if (colon) *colon = 0;

    struct addrinfo hints;
    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    struct addrinfo *res = NULL;
    int gr = getaddrinfo(host, "443", &hints, &res);
    if (gr != 0 || !res) {
        fprintf(stderr, "dns failed: %s\n", gai_strerror(gr));
        return 3;
    }
    int fd = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (fd < 0) {
        fprintf(stderr, "socket: %s\n", strerror(errno));
        freeaddrinfo(res);
        return 3;
    }
    if (connect(fd, res->ai_addr, res->ai_addrlen) != 0) {
        fprintf(stderr, "connect: %s\n", strerror(errno));
        close(fd);
        freeaddrinfo(res);
        return 3;
    }
    freeaddrinfo(res);

    SSL_CTX *ctx = SSL_CTX_new(TLS_client_method());
    if (!ctx) { fprintf(stderr, "SSL_CTX_new failed\n"); close(fd); return 4; }
    SSL_CTX_set_verify(ctx, 0, NULL);
    SSL *ssl = SSL_new(ctx);
    if (!ssl) { fprintf(stderr, "SSL_new failed\n"); close(fd); return 4; }
    SSL_set_fd(ssl, fd);
    SSL_ctrl(ssl, 55, 0, (void *)host);
    if (SSL_connect(ssl) != 1) {
        fprintf(stderr, "SSL_connect failed: %d\n", SSL_get_error(ssl, 0));
        SSL_free(ssl); SSL_CTX_free(ctx); close(fd);
        return 4;
    }

    char req[2048];
    int rn = snprintf(req, sizeof req,
        "GET %s HTTP/1.1\r\n"
        "Host: %s\r\n"
        "User-Agent: XiangsuPanel/0.6.0\r\n"
        "Accept: application/json, */*\r\n"
        "Connection: close\r\n\r\n", path, host);
    if (rn <= 0 || rn >= (int)sizeof req) return 4;
    size_t off = 0;
    while (off < (size_t)rn) {
        int w = SSL_write(ssl, req + off, rn - (int)off);
        if (w <= 0) { fprintf(stderr, "SSL_write: %d\n", SSL_get_error(ssl, w)); return 4; }
        off += (size_t)w;
    }

    size_t cap = 65536, have = 0;
    char *resp = malloc(cap);
    if (!resp) return 5;
    for (;;) {
        if (have + 8192 > cap) {
            cap *= 2;
            char *np = realloc(resp, cap);
            if (!np) break;
            resp = np;
        }
        int r = SSL_read(ssl, resp + have, 8192);
        if (r > 0) { have += (size_t)r; continue; }
        int e = SSL_get_error(ssl, r);
        if (e == 6) break;
        if (e == 2 || e == 3) continue;
        break;
    }
    SSL_shutdown(ssl);
    SSL_free(ssl);
    SSL_CTX_free(ctx);
    close(fd);
    resp[have] = 0;

    {
        int status = 0;
        if (!strncmp(resp, "HTTP/", 5)) {
            char *sp = strchr(resp, ' ');
            if (sp) status = atoi(sp + 1);
        }
        if (status != 200) {
            fprintf(stderr, "http status %d\n", status);
            free(resp);
            return 7;
        }
    }
    char *hdr_end = strstr(resp, "\r\n\r\n");
    if (!hdr_end) {
        fprintf(stderr, "no http headers (len=%zu)\n", have);
        FILE *fo = fopen(argv[2], "wb");
        if (fo) { fwrite(resp, 1, have, fo); fclose(fo); }
        free(resp);
        return 6;
    }
    int chunked = (strstr(resp, "Transfer-Encoding: chunked") ||
                   strstr(resp, "transfer-encoding: chunked")) ? 1 : 0;
    char *body = hdr_end + 4;
    size_t blen = have - (size_t)(body - resp);
    FILE *fo = fopen(argv[2], "wb");
    if (!fo) { fprintf(stderr, "open output failed\n"); free(resp); return 5; }
    if (chunked) {
        char *dec = dechunk(body, blen);
        if (dec) { fwrite(dec, 1, strlen(dec), fo); free(dec); }
        else fwrite(body, 1, blen, fo);
    } else {
        fwrite(body, 1, blen, fo);
    }
    fclose(fo);
    free(resp);
    return 0;
}
