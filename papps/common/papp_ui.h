/* papp_ui.h - header-only UI helpers for PenOS papp apps (560x170 RGB565 framebuffer).
 * Uses the same HarmonyOS alpha fonts as the panel (cnfont 24px, latin16, digfont).
 */
#ifndef PAPP_UI_H
#define PAPP_UI_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <time.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <linux/fb.h>
#include <linux/input.h>

#include "../../src/cnfont.h"
#include "../../src/latin16.h"
#include "../../src/digfont.h"

#define PUI_W 560
#define PUI_H 170

#define COL_BG 0xF3EDF7
#define COL_SURFACE 0xFEF7FF
#define COL_CARD 0xFFFFFF
#define COL_PRIMARY 0x6750A4
#define COL_ON_PRIMARY 0xFFFFFF
#define COL_PRIMARY_CONTAINER 0xEADDFF
#define COL_ON_PRIMARY_CONTAINER 0x21005D
#define COL_SECONDARY_CONTAINER 0xE8DEF8
#define COL_ON_SECONDARY_CONTAINER 0x1D192B
#define COL_TEXT 0x1D1B20
#define COL_MUTED 0x49454F
#define COL_OUTLINE 0xCAC4D0
#define COL_DANGER 0xB3261E
#define COL_GREEN 0x146C2E
#define COL_AMBER 0xF2B33D

static uint8_t *pui_fb = NULL;
static int pui_fd = -1;
static int pui_fb_w = 0, pui_fb_h = 0, pui_stride = 0, pui_rot = 0, pui_fb_virtual_h = 0;
static size_t pui_size = 0;

static inline uint16_t pui_rgb565(uint32_t rgb) {
    uint32_t r = (rgb >> 16) & 0xFF, g = (rgb >> 8) & 0xFF, b = rgb & 0xFF;
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

static int pui_open_fb(void) {
    pui_fd = open("/dev/fb0", O_RDWR);
    if (pui_fd < 0) return -1;
    struct fb_var_screeninfo v;
    if (ioctl(pui_fd, FBIOGET_VSCREENINFO, &v) != 0) {
        close(pui_fd);
        pui_fd = -1;
        return -2;
    }
    pui_fb_w = v.xres;
    pui_fb_h = v.yres;
    pui_stride = v.xres_virtual * (v.bits_per_pixel / 8);
    pui_rot = (pui_fb_w == 170 && pui_fb_h == 560);
    pui_fb_virtual_h = v.yres_virtual;
    pui_size = (size_t)pui_stride * (size_t)pui_fb_h;
    {
        struct fb_fix_screeninfo f;
        memset(&f, 0, sizeof f);
        if (ioctl(pui_fd, FBIOGET_FSCREENINFO, &f) == 0 && f.smem_len > pui_size)
            pui_size = (size_t)f.smem_len;
    }
    pui_fb = mmap(NULL, pui_size, PROT_READ | PROT_WRITE, MAP_SHARED, pui_fd, 0);
    if (pui_fb == MAP_FAILED) {
        pui_fb = NULL;
        close(pui_fd);
        pui_fd = -1;
        return -3;
    }
    {
        struct fb_var_screeninfo pv;
        memset(&pv, 0, sizeof pv);
        if (ioctl(pui_fd, FBIOGET_VSCREENINFO, &pv) == 0) {
            pv.yoffset = 0;
            ioctl(pui_fd, FBIOPAN_DISPLAY, &pv);
        }
    }
    return 0;
}

static void pui_flush(void) {
    if (!pui_fb) return;
    /* Mirror page 0 -> page 1 and pan to page 0, exactly like the panel's fb_present().
     * This guarantees the app frame is visible regardless of which fb page the driver shows. */
    {
        size_t buf_bytes = (size_t)pui_stride * (size_t)pui_fb_h;
        if (pui_fb_virtual_h >= pui_fb_h * 2 && pui_size >= buf_bytes * 2) {
            memcpy(pui_fb + buf_bytes, pui_fb, buf_bytes);
        }
    }
    msync(pui_fb, pui_size, MS_ASYNC);
    if (pui_fd >= 0) {
        struct fb_var_screeninfo v;
        memset(&v, 0, sizeof v);
        if (ioctl(pui_fd, FBIOGET_VSCREENINFO, &v) == 0) {
            v.yoffset = 0;
            ioctl(pui_fd, FBIOPAN_DISPLAY, &v);
        }
    }
}

static void pui_close_fb(void) {
    if (pui_fb) munmap(pui_fb, pui_size);
    if (pui_fd >= 0) close(pui_fd);
    pui_fb = NULL;
    pui_fd = -1;
}

static uint16_t *pui_addr(int x, int y) {
    if (!pui_fb || x < 0 || y < 0 || x >= PUI_W || y >= PUI_H) return NULL;
    int px, py;
    if (pui_rot) {
        px = y;
        py = pui_fb_h - 1 - x;
    } else {
        px = x;
        py = y;
    }
    if (px < 0 || py < 0 || px >= pui_fb_w || py >= pui_fb_h) return NULL;
    return (uint16_t *)(pui_fb + (size_t)py * pui_stride) + px;
}

static void pui_px(int x, int y, uint16_t c) {
    uint16_t *p = pui_addr(x, y);
    if (p) *p = c;
}

static uint16_t pui_getpx(int x, int y) {
    uint16_t *p = pui_addr(x, y);
    return p ? *p : 0;
}

static void pui_blend(int x, int y, uint32_t rgb, int a) {
    if (a <= 0) return;
    if (a >= 255) {
        pui_px(x, y, pui_rgb565(rgb));
        return;
    }
    uint16_t d = pui_getpx(x, y);
    int dr = ((d >> 11) & 31) * 255 / 31;
    int dg = ((d >> 5) & 63) * 255 / 63;
    int db = (d & 31) * 255 / 31;
    int sr = (rgb >> 16) & 255, sg = (rgb >> 8) & 255, sb = rgb & 255;
    int nr = (dr * (255 - a) + sr * a) / 255;
    int ng = (dg * (255 - a) + sg * a) / 255;
    int nb = (db * (255 - a) + sb * a) / 255;
    pui_px(x, y, (uint16_t)(((nr & 0xF8) << 8) | ((ng & 0xFC) << 3) | (nb >> 3)));
}

static void pui_fill(int x, int y, int w, int h, uint32_t rgb) {
    uint16_t c = pui_rgb565(rgb);
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > PUI_W) w = PUI_W - x;
    if (y + h > PUI_H) h = PUI_H - y;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) pui_px(x + i, y + j, c);
}

static void pui_blend_fill(int x, int y, int w, int h, uint32_t rgb, int a) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) pui_blend(x + i, y + j, rgb, a);
}

static void pui_rrect(int x, int y, int w, int h, int r, uint32_t rgb) {
    if (w <= 0 || h <= 0) return;
    if (r > h / 2) r = h / 2;
    if (r > w / 2) r = w / 2;
    if (r <= 0) {
        pui_fill(x, y, w, h, rgb);
        return;
    }
    for (int i = 0; i < h; i++) {
        int ins = 0;
        if (i < r) {
            int dy = r - 1 - i;
            int k = r;
            while (k > 0 && k * k + dy * dy > r * r) k--;
            ins = r - k;
        } else if (i >= h - r) {
            int dy = i - (h - r);
            int k = r;
            while (k > 0 && k * k + dy * dy > r * r) k--;
            ins = r - k;
        }
        pui_fill(x + ins, y + i, w - 2 * ins, 1, rgb);
    }
}

static void pui_disc(int cx, int cy, int r, uint32_t rgb) {
    for (int dy = -r; dy <= r; dy++)
        for (int dx = -r; dx <= r; dx++)
            if (dx * dx + dy * dy <= r * r) pui_px(cx + dx, cy + dy, pui_rgb565(rgb));
}

static void pui_line(int x0, int y0, int x1, int y1, int thick, uint32_t rgb) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        int t = thick / 2;
        for (int j = -t; j <= t; j++)
            for (int i = -t; i <= t; i++) pui_px(x0 + i, y0 + j, pui_rgb565(rgb));
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

/* ---------- UTF-8 + fonts ---------- */
static int pui_utf8(const char **ps, uint32_t *out) {
    const unsigned char *p = (const unsigned char *)*ps;
    if (!*p) return 0;
    uint32_t cp;
    if (p[0] < 0x80) { cp = p[0]; *ps += 1; }
    else if ((p[0] & 0xE0) == 0xC0 && p[1]) { cp = ((p[0] & 0x1F) << 6) | (p[1] & 0x3F); *ps += 2; }
    else if ((p[0] & 0xF0) == 0xE0 && p[1] && p[2]) { cp = ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F); *ps += 3; }
    else if ((p[0] & 0xF8) == 0xF0 && p[1] && p[2] && p[3]) { cp = ((p[0] & 7) << 18) | ((p[1] & 0x3F) << 12) | ((p[2] & 0x3F) << 6) | (p[3] & 0x3F); *ps += 4; }
    else { cp = '?'; *ps += 1; }
    *out = cp;
    return 1;
}

static const CnGlyph *pui_cn(uint32_t cp) {
    for (int i = 0; i < CN_FONT_COUNT; i++)
        if (CN_FONT[i].cp == cp) return &CN_FONT[i];
    return NULL;
}

static inline int pui_a4(const uint8_t *row, int x) {
    uint8_t b = row[x >> 1];
    return (x & 1) ? (b & 15) : (b >> 4);
}

static void pui_draw_cn24(int x, int y, const CnGlyph *g, uint32_t rgb, int scale) {
    const uint8_t *px = (const uint8_t *)g->w;
    if (scale == 1) {
        for (int r = 0; r < 24; r++)
            for (int c = 0; c < 24; c++) {
                uint8_t a = px[r * 24 + c];
                if (a) pui_blend(x + c, y + r, rgb, a);
            }
    } else {
        int sz = 16;
        for (int ty = 0; ty < sz; ty++) {
            int sy = ty * 24 / sz;
            for (int tx = 0; tx < sz; tx++) {
                int sx = tx * 24 / sz;
                uint8_t a = px[sy * 24 + sx];
                if (a) pui_blend(x + tx, y + ty, rgb, a);
            }
        }
    }
}

static void pui_draw_latin(int x, int y, uint32_t cp, int size, uint32_t rgb) {
    if (cp < 0x20 || cp > 0x7E) return;
    const LatinGlyph *g = &LATIN_FONT[cp - 0x20];
    const uint8_t *px = (const uint8_t *)g->w;
    if (size == 16) {
        for (int r = 0; r < 16; r++) {
            const uint8_t *row = px + r * 5;
            for (int c = 0; c < 10; c++) {
                int a = pui_a4(row, c);
                if (a) pui_blend(x + c, y + r, rgb, a * 17);
            }
        }
        return;
    }
    int tw = 10 * size / 16, th = size;
    if (tw < 1) tw = 1;
    for (int ty = 0; ty < th; ty++) {
        int sy = ty * 16 / th;
        const uint8_t *row = px + sy * 5;
        for (int tx = 0; tx < tw; tx++) {
            int sx = tx * 10 / tw;
            int a = pui_a4(row, sx);
            if (a) pui_blend(x + tx, y + ty, rgb, a * 17);
        }
    }
}

static int pui_text24_w(const char *s) {
    const char *p = s;
    uint32_t cp;
    int w = 0;
    while (pui_utf8(&p, &cp)) w += (cp < 0x80) ? 15 : 24;
    return w;
}

static void pui_text24(int x, int y, const char *s, uint32_t rgb) {
    const char *p = s;
    uint32_t cp;
    while (pui_utf8(&p, &cp)) {
        if (cp < 0x80) {
            pui_draw_latin(x, y, cp, 24, rgb);
            x += 15;
        } else {
            const CnGlyph *g = pui_cn(cp);
            if (g) pui_draw_cn24(x, y, g, rgb, 1);
            x += 24;
        }
    }
}

static int pui_text16_w(const char *s) {
    const char *p = s;
    uint32_t cp;
    int w = 0;
    while (pui_utf8(&p, &cp)) w += (cp < 0x80) ? 10 : 17;
    return w;
}

static void pui_text16(int x, int y, const char *s, uint32_t rgb) {
    const char *p = s;
    uint32_t cp;
    while (pui_utf8(&p, &cp)) {
        if (cp < 0x80) {
            pui_draw_latin(x, y, cp, 16, rgb);
            x += 10;
        } else {
            const CnGlyph *g = pui_cn(cp);
            if (g) pui_draw_cn24(x, y, g, rgb, 0);
            x += 17;
        }
    }
}

static void pui_text16_center(int cx, int y, const char *s, uint32_t rgb) {
    pui_text16(cx - pui_text16_w(s) / 2, y, s, rgb);
}

static void pui_text24_center(int cx, int y, const char *s, uint32_t rgb) {
    pui_text24(cx - pui_text24_w(s) / 2, y, s, rgb);
}

static const DigGlyph *pui_dig(char c) {
    for (int i = 0; i < DIG_FONT_COUNT; i++)
        if (DIG_FONT[i].ch == (uint8_t)c) return &DIG_FONT[i];
    return NULL;
}

static int pui_digits_w(const char *s, int cell_h) {
    return (int)strlen(s) * (80 * cell_h / 100);
}

static void pui_digits(int x, int y, const char *s, int cell_h, uint32_t rgb) {
    int cell_w = 80 * cell_h / 100;
    if (cell_w < 1) cell_w = 1;
    for (; *s; s++) {
        if (*s == ':') {
            int cx = x + cell_w / 2;
            int r = cell_h / 16;
            if (r < 2) r = 2;
            pui_disc(cx, y + cell_h * 36 / 100, r, rgb);
            pui_disc(cx, y + cell_h * 64 / 100, r, rgb);
            x += cell_w;
            continue;
        }
        if (*s == '.') {
            int cx = x + cell_w / 2;
            int r = cell_h / 18;
            if (r < 2) r = 2;
            pui_disc(cx, y + cell_h * 84 / 100, r, rgb);
            x += cell_w;
            continue;
        }
        if (*s == ' ') {
            x += cell_w;
            continue;
        }
        const DigGlyph *g = pui_dig(*s);
        if (!g) {
            x += cell_w;
            continue;
        }
        const uint8_t *px = (const uint8_t *)g->w;
        for (int ry = 0; ry < cell_h; ry++) {
            int sy = ry * 100 / cell_h;
            const uint8_t *row = px + sy * 40;
            for (int rx = 0; rx < cell_w; rx++) {
                int sx = rx * 80 / cell_w;
                int a = pui_a4(row, sx);
                if (a) pui_blend(x + rx, y + ry, rgb, a * 17);
            }
        }
        x += cell_w;
    }
}

/* ---------- widgets ---------- */
static void pui_btn(int x, int y, int w, int h, const char *label, uint32_t fill, uint32_t fg, int big) {
    pui_rrect(x, y, w, h, h / 2, fill);
    if (big) {
        int tw = pui_text24_w(label);
        pui_text24(x + (w - tw) / 2, y + (h - 24) / 2, label, fg);
    } else {
        int tw = pui_text16_w(label);
        pui_text16(x + (w - tw) / 2, y + (h - 16) / 2, label, fg);
    }
}

static void pui_bg(void) {
    pui_fill(0, 0, PUI_W, PUI_H, COL_BG);
}

static void pui_topbar(const char *title) {
    pui_rrect(8, 6, 68, 28, 14, COL_SECONDARY_CONTAINER);
    pui_text16_center(42, 12, "返回", COL_TEXT);
    pui_text24(88, 8, title, COL_TEXT);
}

static int pui_back_hit(int tx, int ty) {
    return tx >= 6 && tx < 78 && ty >= 4 && ty < 36;
}

/* ---------- input ---------- */
static int pui_tfd = -1, pui_kfd = -1;
static int pui_down = 0, pui_tx = 0, pui_ty = 0;
static int pui_back = 0, pui_pen = 0;

static void pui_input_init(void) {
    pui_tfd = open("/dev/input/event2", O_RDONLY | O_NONBLOCK);
    pui_kfd = open("/dev/input/event3", O_RDONLY | O_NONBLOCK);
    pui_down = 0;
    pui_back = 0;
    pui_pen = 0;
}

static int pui_poll(int *tap_x, int *tap_y) {
    struct input_event ev;
    int tap = 0;
    while (pui_tfd >= 0 && read(pui_tfd, &ev, sizeof ev) == (ssize_t)sizeof ev) {
        if (ev.type == EV_ABS) {
            if (ev.code == ABS_MT_POSITION_X) pui_tx = ev.value;
            else if (ev.code == ABS_MT_POSITION_Y) pui_ty = ev.value;
        } else if (ev.type == EV_KEY && ev.code == BTN_TOUCH) {
            if (ev.value == 1) {
                pui_down = 1;
            } else if (ev.value == 0 && pui_down) {
                pui_down = 0;
                if (tap_x) *tap_x = pui_tx;
                if (tap_y) *tap_y = pui_ty;
                tap = 1;
            }
        }
    }
    while (pui_kfd >= 0 && read(pui_kfd, &ev, sizeof ev) == (ssize_t)sizeof ev) {
        if (ev.type == EV_KEY && ev.value == 1) {
            if (ev.code == 115) pui_back = 1;
            else if (ev.code == 106) pui_pen = 1;
        }
    }
    return tap;
}

static void pui_input_close(void) {
    if (pui_tfd >= 0) close(pui_tfd);
    if (pui_kfd >= 0) close(pui_kfd);
    pui_tfd = pui_kfd = -1;
}

static void pui_sleep(int ms) { usleep((useconds_t)ms * 1000); }

/* ---------- small WAV + aplay helper ---------- */
static void pui_w16(FILE *f, uint16_t v) {
    fputc(v & 0xFF, f);
    fputc((v >> 8) & 0xFF, f);
}
static void pui_w32(FILE *f, uint32_t v) {
    fputc(v & 0xFF, f);
    fputc((v >> 8) & 0xFF, f);
    fputc((v >> 16) & 0xFF, f);
    fputc((v >> 24) & 0xFF, f);
}
static void pui_alarm_async(void) {
    const char *path = "/tmp/pui_alarm.wav";
    FILE *f = fopen(path, "wb");
    if (!f) return;
    const int rate = 22050;
    int beeps = 3, tone_ms = 140, gap_ms = 90;
    int tone_n = rate * tone_ms / 1000, gap_n = rate * gap_ms / 1000;
    uint32_t data_n = (uint32_t)(beeps * (tone_n + gap_n));
    fwrite("RIFF", 1, 4, f);
    pui_w32(f, 36 + data_n * 2);
    fwrite("WAVEfmt ", 1, 8, f);
    pui_w32(f, 16);
    pui_w16(f, 1);
    pui_w16(f, 1);
    pui_w32(f, rate);
    pui_w32(f, rate * 2);
    pui_w16(f, 2);
    pui_w16(f, 16);
    fwrite("data", 1, 4, f);
    pui_w32(f, data_n * 2);
    int freq = 1400;
    int half = rate / freq / 2;
    if (half < 1) half = 1;
    for (int b = 0; b < beeps; b++) {
        for (int i = 0; i < tone_n; i++) {
            int16_t s = ((i / half) & 1) ? 9000 : -9000;
            pui_w16(f, (uint16_t)s);
        }
        for (int i = 0; i < gap_n; i++) pui_w16(f, 0);
    }
    fclose(f);
    pid_t p = fork();
    if (p == 0) {
        setpgid(0, 0);
        pid_t q = fork();
        if (q == 0) {
            execlp("aplay", "aplay", "-q", path, (char *)NULL);
            _exit(1);
        }
        _exit(0);
    }
}


static void pui_tick_async(void) {
    const char *path = "/tmp/pui_tick.wav";
    FILE *f = fopen(path, "wb");
    if (!f) return;
    const int rate = 22050;
    int tone_n = rate * 30 / 1000;
    uint32_t data_n = (uint32_t)tone_n;
    fwrite("RIFF", 1, 4, f);
    pui_w32(f, 36 + data_n * 2);
    fwrite("WAVEfmt ", 1, 8, f);
    pui_w32(f, 16);
    pui_w16(f, 1);
    pui_w16(f, 1);
    pui_w32(f, rate);
    pui_w32(f, rate * 2);
    pui_w16(f, 2);
    pui_w16(f, 16);
    fwrite("data", 1, 4, f);
    pui_w32(f, data_n * 2);
    int half = rate / 1500 / 2;
    if (half < 1) half = 1;
    for (int i = 0; i < tone_n; i++) {
        int env = 9 - (i * 9 / tone_n);
        int16_t s = ((i / half) & 1) ? (int16_t)(1000 * env) : (int16_t)(-1000 * env);
        pui_w16(f, (uint16_t)s);
    }
    fclose(f);
    pid_t p = fork();
    if (p == 0) {
        setpgid(0, 0);
        pid_t q = fork();
        if (q == 0) {
            execlp("aplay", "aplay", "-q", path, (char *)NULL);
            _exit(1);
        }
        _exit(0);
    }
}

/* standard app prologue/epilogue helpers */
static int pui_app_begin(void) {
    signal(SIGPIPE, SIG_IGN);
    if (pui_open_fb() != 0) return -1;
    pui_input_init();
    return 0;
}
static void pui_app_end(void) {
    pui_input_close();
    pui_close_fb();
}

#endif /* PAPP_UI_H */
