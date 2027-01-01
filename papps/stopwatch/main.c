#include "../common/papp_ui.h"

static long long ms_now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000LL + ts.tv_nsec / 1000000LL;
}
static void fmt_stop(long long ms, char *out, size_t n) {
    if (ms < 0) ms = 0;
    long long min = ms / 60000;
    long long sec = (ms / 1000) % 60;
    long long cs = (ms / 10) % 100;
    if (min > 99) min = 99;
    snprintf(out, n, "%02lld:%02lld.%02lld", min, sec, cs);
}

int main(void) {
    if (pui_app_begin() != 0) return 1;
    long long acc = 0, start = 0, lap_start = 0, last_lap = -1;
    int running = 0, laps = 0;
    while (!pui_back) {
        int tx, ty;
        if (pui_poll(&tx, &ty)) {
            if (pui_back_hit(tx, ty)) break;
            if (ty >= 118 && ty <= 160) {
                if (tx >= 60 && tx < 232) {
                    if (running) {
                        acc += ms_now() - start;
                        running = 0;
                    } else {
                        start = ms_now();
                        running = 1;
                    }
                } else if (tx >= 240 && tx < 334) {
                    if (running || acc > 0) {
                        long long total = acc + (running ? ms_now() - start : 0);
                        last_lap = total - lap_start;
                        lap_start = total;
                        laps++;
                    }
                } else if (tx >= 342 && tx < 490) {
                    running = 0;
                    acc = 0;
                    lap_start = 0;
                    last_lap = -1;
                    laps = 0;
                }
            }
        }
        long long total = acc + (running ? ms_now() - start : 0);
        pui_bg();
        pui_topbar("秒表");
        char tbuf[32];
        fmt_stop(total, tbuf, sizeof tbuf);
        int cw = pui_digits_w(tbuf, 56);
        pui_digits((PUI_W - cw) / 2, 34, tbuf, 56, COL_TEXT);
        if (last_lap >= 0) {
            char lbuf[72], lb[32];
            fmt_stop(last_lap, lb, sizeof lb);
            snprintf(lbuf, sizeof lbuf, "上一圈 %s", lb);
            pui_text16_center(PUI_W / 2, 94, lbuf, COL_MUTED);
        }
        if (laps > 0) {
            char nb[32];
            snprintf(nb, sizeof nb, "圈 %d", laps);
            pui_text16(494, 14, nb, COL_MUTED);
        }
        pui_btn(70, 120, 160, 38, running ? "暂停" : "开始", COL_PRIMARY, COL_ON_PRIMARY, 1);
        pui_btn(240, 120, 92, 38, "单圈", COL_SECONDARY_CONTAINER, COL_ON_SECONDARY_CONTAINER, 1);
        pui_btn(342, 120, 148, 38, "重置", COL_SECONDARY_CONTAINER, COL_ON_SECONDARY_CONTAINER, 1);
        pui_flush();
        pui_sleep(running ? 30 : 80);
    }
    pui_app_end();
    return 0;
}
