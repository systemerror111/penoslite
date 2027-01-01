#include "../common/papp_ui.h"

#define CW 560
#define CH 170
static uint16_t canvas[CH * CW];
static const uint32_t COLORS[5] = {0x1D1B20, 0x6750A4, 0xB3261E, 0x146C2E, 0x2E6FD9};

static void canvas_init(void) {
    uint16_t bg = pui_rgb565(COL_BG);
    for (int i = 0; i < CH * CW; i++) canvas[i] = bg;
}
static void canvas_blit(void) {
    for (int y = 0; y < CH; y++)
        for (int x = 0; x < CW; x++) pui_px(x, y, canvas[y * CW + x]);
}
static void canvas_line(int x0, int y0, int x1, int y1, uint32_t rgb) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    uint16_t c = pui_rgb565(rgb);
    for (;;) {
        for (int j = -1; j <= 1; j++)
            for (int i = -1; i <= 1; i++) {
                int x = x0 + i, y = y0 + j;
                if (x >= 0 && x < CW && y >= 34 && y < CH) canvas[y * CW + x] = c;
            }
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

int main(void) {
    if (pui_app_begin() != 0) return 1;
    canvas_init();
    int color = 0;
    int last_x = -1, last_y = -1;
    while (!pui_back) {
        int tx, ty;
        int tap = pui_poll(&tx, &ty);
        if (pui_down && pui_ty >= 36) {
            if (last_x >= 0) canvas_line(last_x, last_y, pui_tx, pui_ty, COLORS[color]);
            last_x = pui_tx;
            last_y = pui_ty;
        } else {
            last_x = -1;
            last_y = -1;
        }
        if (tap) {
            if (pui_back_hit(tx, ty)) break;
            if (ty < 34) {
                for (int i = 0; i < 5; i++) {
                    int cx = 300 + i * 34;
                    if (tx >= cx - 12 && tx < cx + 12) {
                        color = i;
                        break;
                    }
                }
                if (tx >= 474 && tx < 548 && ty >= 6 && ty < 30) {
                    canvas_init();
                }
            }
        }
        canvas_blit();
        pui_rrect(0, 0, PUI_W, 32, 0, COL_BG);
        pui_topbar("画板");
        for (int i = 0; i < 5; i++) {
            int cx = 300 + i * 34;
            pui_disc(cx, 16, 10, COLORS[i]);
            if (i == color) {
                pui_disc(cx, 16, 13, COL_TEXT);
                pui_disc(cx, 16, 10, COLORS[i]);
            }
        }
        pui_btn(474, 4, 74, 24, "清空", COL_PRIMARY_CONTAINER, COL_ON_PRIMARY_CONTAINER, 0);
        pui_flush();
        pui_sleep(25);
    }
    pui_app_end();
    return 0;
}
