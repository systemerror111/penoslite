#include "../common/papp_ui.h"

static int days_in_month(int y, int m) {
    static const int d[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (m == 2) {
        int leap = (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
        return leap ? 29 : 28;
    }
    return d[m - 1];
}
static int first_wday(int y, int m) {
    struct tm t;
    memset(&t, 0, sizeof t);
    t.tm_year = y - 1900;
    t.tm_mon = m - 1;
    t.tm_mday = 1;
    t.tm_hour = 12;
    t.tm_isdst = -1;
    mktime(&t);
    return t.tm_wday;
}

int main(void) {
    if (pui_app_begin() != 0) return 1;
    time_t now = time(NULL);
    struct tm tmv;
    localtime_r(&now, &tmv);
    int today_y = tmv.tm_year + 1900, today_m = tmv.tm_mon + 1, today_d = tmv.tm_mday;
    int cy = today_y, cm = today_m;
    while (!pui_back) {
        int tx, ty;
        if (pui_poll(&tx, &ty)) {
            if (pui_back_hit(tx, ty)) break;
            if (tx >= 466 && tx < 552 && ty >= 6 && ty < 36) {
                cy = today_y;
                cm = today_m;
            } else if (ty >= 30 && ty < 62) {
                if (tx >= 6 && tx < 54) {
                    cm--;
                    if (cm < 1) { cm = 12; cy--; }
                } else if (tx >= 506 && tx < 554) {
                    cm++;
                    if (cm > 12) { cm = 1; cy++; }
                }
            }
        }
        pui_bg();
        pui_topbar("日历");
        pui_btn(464, 6, 88, 28, "今天", COL_SECONDARY_CONTAINER, COL_ON_SECONDARY_CONTAINER, 0);
        /* month nav */
        pui_btn(6, 32, 48, 28, "<", COL_SECONDARY_CONTAINER, COL_ON_SECONDARY_CONTAINER, 1);
        pui_btn(506, 32, 48, 28, ">", COL_SECONDARY_CONTAINER, COL_ON_SECONDARY_CONTAINER, 1);
        {
            char mt[48];
            snprintf(mt, sizeof mt, "%d年%d月", cy, cm);
            pui_text24_center(PUI_W / 2, 34, mt, COL_TEXT);
        }
        static const char *WD[7] = {"日", "一", "二", "三", "四", "五", "六"};
        for (int c = 0; c < 7; c++) {
            int cx = 8 + c * 78 + 39;
            pui_text16_center(cx, 62, WD[c], COL_MUTED);
        }
        int fw = first_wday(cy, cm);
        int days = days_in_month(cy, cm);
        int prev_days = days_in_month(cm == 1 ? cy - 1 : cy, cm == 1 ? 12 : cm - 1);
        for (int i = 0; i < 42; i++) {
            int cell = i - fw;
            int day, other = 0;
            if (cell < 0) { day = prev_days + cell + 1; other = 1; }
            else if (cell >= days) { day = cell - days + 1; other = 1; }
            else day = cell + 1;
            int col = i % 7, row = i / 7;
            int cx = 8 + col * 78 + 39;
            int y = 78 + row * 15;
            int is_today = (!other && cy == today_y && cm == today_m && day == today_d);
            char db[4];
            snprintf(db, sizeof db, "%d", day);
            if (is_today) {
                pui_disc(cx, y + 8, 8, COL_PRIMARY);
                pui_text16_center(cx, y, db, COL_ON_PRIMARY);
            } else {
                pui_text16_center(cx, y, db, other ? 0x9E9A9F : COL_TEXT);
            }
        }
        pui_flush();
        pui_sleep(60);
    }
    pui_app_end();
    return 0;
}
