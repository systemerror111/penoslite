#include "../common/papp_ui.h"

struct City {
    const char *name;
    int off;
};
static const struct City CITIES[4] = {
    {"北京", 8}, {"东京", 9}, {"伦敦", 0}, {"纽约", -5},
};

int main(void) {
    if (pui_app_begin() != 0) return 1;
    while (!pui_back) {
        int tx, ty;
        if (pui_poll(&tx, &ty)) {
            if (pui_back_hit(tx, ty)) break;
        }
        time_t now = time(NULL);
        pui_bg();
        pui_topbar("世界时钟");
        for (int k = 0; k < 4; k++) {
            int y = 34 + k * 32;
            pui_rrect(8, y, 544, 28, 14, COL_CARD);
            pui_text24(24, y + 2, CITIES[k].name, COL_TEXT);
            time_t t = now + (time_t)CITIES[k].off * 3600;
            struct tm tm;
            gmtime_r(&t, &tm);
            char tb[8];
            snprintf(tb, sizeof tb, "%02d%02d", tm.tm_hour, tm.tm_min);
            pui_digits(300, y + 2, tb, 24, COL_TEXT);
            char ob[24];
            if (CITIES[k].off >= 0)
                snprintf(ob, sizeof ob, "UTC+%d", CITIES[k].off);
            else
                snprintf(ob, sizeof ob, "UTC%d", CITIES[k].off);
            pui_text16(458, y + 6, ob, COL_MUTED);
        }
        pui_flush();
        pui_sleep(200);
    }
    pui_app_end();
    return 0;
}
