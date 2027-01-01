#include "../common/papp_ui.h"

static const char *NAMES[4] = {"喝水", "阅读", "运动", "早起"};
static int counts[4] = {0, 0, 0, 0};
static const char *DATA = "/sys_data/panel/apps/habits/data/habits.txt";

static int today_str(char *out, size_t n) {
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    return snprintf(out, n, "%04d-%02d-%02d", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
}
static void load_counts(const char *day) {
    FILE *f = fopen(DATA, "r");
    if (!f) return;
    char d[32] = "";
    if (fgets(d, sizeof d, f)) {
        d[strcspn(d, "\r\n")] = 0;
        if (!strcmp(d, day)) {
            if (fscanf(f, "%d %d %d %d", &counts[0], &counts[1], &counts[2], &counts[3]) != 4)
                memset(counts, 0, sizeof counts);
        }
    }
    fclose(f);
    for (int i = 0; i < 4; i++) {
        if (counts[i] < 0) counts[i] = 0;
        if (counts[i] > 9) counts[i] = 9;
    }
}
static void save_counts(const char *day) {
    FILE *f = fopen(DATA, "w");
    if (!f) return;
    fprintf(f, "%s\n%d %d %d %d\n", day, counts[0], counts[1], counts[2], counts[3]);
    fclose(f);
}

int main(void) {
    if (pui_app_begin() != 0) return 1;
    char day[32];
    today_str(day, sizeof day);
    load_counts(day);
    save_counts(day);
    while (!pui_back) {
        int tx, ty;
        if (pui_poll(&tx, &ty)) {
            if (pui_back_hit(tx, ty)) break;
            today_str(day, sizeof day);
            for (int k = 0; k < 4; k++) {
                int y = 32 + k * 33;
                if (ty >= y && ty < y + 28) {
                    if (tx >= 440) {
                        if (counts[k] < 9) counts[k]++;
                        save_counts(day);
                    } else if (tx >= 300 && tx < 420) {
                        if (counts[k] > 0) counts[k]--;
                        save_counts(day);
                    }
                    break;
                }
            }
        }
        today_str(day, sizeof day);
        pui_bg();
        pui_topbar("习惯打卡");
        char db[48];
        snprintf(db, sizeof db, "%s", day + 5);
        pui_text16(468, 14, db, COL_MUTED);
        for (int k = 0; k < 4; k++) {
            int y = 32 + k * 33;
            pui_rrect(8, y, 544, 28, 14, COL_CARD);
            pui_text24(24, y + 2, NAMES[k], COL_TEXT);
            char cb[8];
            snprintf(cb, sizeof cb, "%d", counts[k]);
            pui_digits(316, y + 2, cb, 24, COL_PRIMARY);
            pui_btn(446, y + 3, 88, 22, "+", COL_PRIMARY, COL_ON_PRIMARY, 1);
        }
        pui_flush();
        pui_sleep(60);
    }
    pui_app_end();
    return 0;
}
