#include "../common/papp_ui.h"

static long long ms_now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000LL + ts.tv_nsec / 1000000LL;
}

int main(void) {
    if (pui_app_begin() != 0) return 1;
    int bpm = 120, running = 0, beat = 0;
    long long next = 0;
    while (!pui_back) {
        int tx, ty;
        if (pui_poll(&tx, &ty)) {
            if (pui_back_hit(tx, ty)) break;
            if (ty >= 102 && ty < 142) {
                if (tx >= 70 && tx < 180) {
                    if (bpm > 40) bpm -= 5;
                    if (bpm < 40) bpm = 40;
                    if (running) next = ms_now() + 60000 / bpm;
                } else if (tx >= 380 && tx < 490) {
                    if (bpm < 240) bpm += 5;
                    if (bpm > 240) bpm = 240;
                    if (running) next = ms_now() + 60000 / bpm;
                } else if (tx >= 200 && tx < 360) {
                    running = !running;
                    beat = 0;
                    if (running) next = ms_now();
                }
            }
        }
        long long now = ms_now();
        if (running && now >= next) {
            pui_tick_async();
            beat = (beat + 1) % 4;
            next = now + 60000 / bpm;
        }
        pui_bg();
        pui_topbar("节拍器");
        char tb[8];
        snprintf(tb, sizeof tb, "%d", bpm);
        int tw = pui_digits_w(tb, 48);
        pui_digits((PUI_W - tw) / 2, 34, tb, 48, COL_TEXT);
        pui_text16_center(PUI_W / 2, 84, "BPM", COL_MUTED);
        for (int i = 0; i < 4; i++) {
            int cx = 244 + i * 24;
            pui_disc(cx, 92, 6, (running && i == beat) ? COL_PRIMARY : 0xE7E0EC);
        }
        pui_btn(70, 104, 110, 38, "-5", COL_SECONDARY_CONTAINER, COL_ON_SECONDARY_CONTAINER, 1);
        pui_btn(380, 104, 110, 38, "+5", COL_SECONDARY_CONTAINER, COL_ON_SECONDARY_CONTAINER, 1);
        pui_btn(200, 104, 160, 38, running ? "停止" : "开始", COL_PRIMARY, COL_ON_PRIMARY, 1);
        pui_flush();
        pui_sleep(25);
    }
    pui_app_end();
    return 0;
}
