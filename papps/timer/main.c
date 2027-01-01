#include "../common/papp_ui.h"

static long long ms_now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000LL + ts.tv_nsec / 1000000LL;
}

static const int PRESETS[5] = {60, 180, 300, 600, 1500};
static const char *PLABEL[5] = {"1分", "3分", "5分", "10分", "25分"};

int main(void) {
    if (pui_app_begin() != 0) return 1;
    int preset = 2;
    long long remain = (long long)PRESETS[preset] * 1000;
    long long end_ms = 0;
    int running = 0, done = 0;
    while (!pui_back) {
        int tx, ty;
        if (pui_poll(&tx, &ty)) {
            if (pui_back_hit(tx, ty)) break;
            if (ty >= 30 && ty <= 60) {
                for (int i = 0; i < 5; i++) {
                    int x = 10 + i * 108;
                    if (tx >= x && tx < x + 100) {
                        preset = i;
                        remain = (long long)PRESETS[i] * 1000;
                        running = 0;
                        done = 0;
                    }
                }
            } else if (ty >= 126) {
                if (tx >= 100 && tx < 290) {
                    if (done) {
                        remain = (long long)PRESETS[preset] * 1000;
                        done = 0;
                    }
                    if (running) {
                        running = 0;
                        done = 0;
                    } else if (remain > 0) {
                        end_ms = ms_now() + remain;
                        running = 1;
                    }
                } else if (tx >= 300 && tx < 460) {
                    running = 0;
                    done = 0;
                    remain = (long long)PRESETS[preset] * 1000;
                }
            }
        }
        if (running) {
            long long now = ms_now();
            long long r = end_ms - now;
            if (r <= 0) {
                remain = 0;
                running = 0;
                done = 1;
                pui_alarm_async();
            } else {
                remain = r;
            }
        }
        pui_bg();
        if (done) {
            long flash = (long)(time(NULL) / 1);
            if (flash & 1) pui_fill(0, 0, PUI_W, PUI_H, COL_PRIMARY_CONTAINER);
        }
        pui_topbar("倒计时");
        for (int i = 0; i < 5; i++) {
            int x = 10 + i * 108;
            int sel = (preset == i && !done);
            pui_btn(x, 32, 100, 28, PLABEL[i], sel ? COL_PRIMARY : COL_SECONDARY_CONTAINER,
                    sel ? COL_ON_PRIMARY : COL_ON_SECONDARY_CONTAINER, 0);
        }
        if (done) {
            pui_text24_center(PUI_W / 2, 80, "时间到", COL_DANGER);
        } else {
            long long secs = (remain + 999) / 1000;
            char tbuf[16];
            snprintf(tbuf, sizeof tbuf, "%02lld:%02lld", secs / 60, secs % 60);
            int cw = pui_digits_w(tbuf, 56);
            pui_digits((PUI_W - cw) / 2, 66, tbuf, 56, COL_TEXT);
        }
        pui_btn(100, 128, 190, 32, running ? "暂停" : "开始", COL_PRIMARY, COL_ON_PRIMARY, 0);
        pui_btn(300, 128, 160, 32, "重置", COL_SECONDARY_CONTAINER, COL_ON_SECONDARY_CONTAINER, 0);
        pui_flush();
        pui_sleep(running ? 50 : 80);
    }
    pui_app_end();
    return 0;
}
