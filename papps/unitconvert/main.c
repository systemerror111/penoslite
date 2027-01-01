#include "../common/papp_ui.h"

static const char *CAT[3] = {"长度", "重量", "温度"};
static const char *UNIT_A[3] = {"厘米", "千克", "摄氏度"};
static const char *UNIT_B[3] = {"英寸", "磅", "华氏度"};

static double convert(int cat, int rev, double v) {
    if (cat == 0) {
        return rev ? v * 2.54 : v / 2.54;
    } else if (cat == 1) {
        return rev ? v / 2.20462262 : v * 2.20462262;
    } else {
        return rev ? (v - 32.0) * 5.0 / 9.0 : v * 9.0 / 5.0 + 32.0;
    }
}
static void fmt_num(double v, char *out, size_t n) {
    char t[64];
    snprintf(t, sizeof t, "%.4f", v);
    char *dot = strchr(t, '.');
    if (dot) {
        char *e = t + strlen(t) - 1;
        while (e > dot && *e == '0') *e-- = 0;
        if (e == dot) *e = 0;
    }
    snprintf(out, n, "%s", t);
}

int main(void) {
    if (pui_app_begin() != 0) return 1;
    char num[16] = "0";
    int cat = 0, rev = 0;
    while (!pui_back) {
        int tx, ty;
        if (pui_poll(&tx, &ty)) {
            if (pui_back_hit(tx, ty)) break;
            if (tx >= 352 && tx < 548 && ty >= 32 && ty < 166) {
                int col = (tx - 352) / 50;
                int row = (ty - 32) / 34;
                if (col < 0 || col > 3 || row < 0 || row > 3) {
                    /* outside */
                } else {
                    int k = row * 4 + col;
                    /* layout: 7 8 9 C / 4 5 6 < / 1 2 3 类别 / 0 . - 交换 */
                    if (k == 3) {
                        strcpy(num, "0");
                    } else if (k == 7) {
                        size_t l = strlen(num);
                        if (l > 1) num[l - 1] = 0;
                        else strcpy(num, "0");
                    } else if (k == 11) {
                        cat = (cat + 1) % 3;
                        rev = 0;
                        strcpy(num, "0");
                    } else if (k == 13) {
                        if (!strchr(num, '.')) {
                            if (!num[0]) strcpy(num, "0");
                            if (strlen(num) < 9) strcat(num, ".");
                        }
                    } else if (k == 14) {
                        if (num[0] != '-') {
                            char t[16];
                            snprintf(t, sizeof t, "-%s", num);
                            snprintf(num, sizeof num, "%s", t);
                        } else {
                            memmove(num, num + 1, strlen(num));
                            if (!num[0]) strcpy(num, "0");
                        }
                    } else if (k == 15) {
                        double v = strtod(num, NULL);
                        double r = convert(cat, rev, v);
                        char rb[32];
                        fmt_num(r, rb, sizeof rb);
                        snprintf(num, sizeof num, "%s", rb);
                        rev = !rev;
                    } else {
                        char d = 0;
                        switch (k) {
                        case 0: d = '7'; break;
                        case 1: d = '8'; break;
                        case 2: d = '9'; break;
                        case 4: d = '4'; break;
                        case 5: d = '5'; break;
                        case 6: d = '6'; break;
                        case 8: d = '1'; break;
                        case 9: d = '2'; break;
                        case 10: d = '3'; break;
                        case 12: d = '0'; break;
                        default: d = 0; break;
                        }
                        if (d) {
                            char add[2] = {d, 0};
                            if (strcmp(num, "0") == 0) num[0] = 0;
                            else if (strcmp(num, "-0") == 0) num[1] = 0;
                            if (strlen(num) < 10) strncat(num, add, sizeof num - strlen(num) - 1);
                            if (!num[0]) strcpy(num, "0");
                        }
                    }
                }
            }
        }
        double v = strtod(num, NULL);
        double r = convert(cat, rev, v);
        char res[40];
        fmt_num(r, res, sizeof res);
        pui_bg();
        char title[64];
        snprintf(title, sizeof title, "单位换算 %s", CAT[cat]);
        pui_topbar(title);
        pui_rrect(8, 36, 330, 126, 16, COL_CARD);
        pui_text16(24, 46, rev ? UNIT_B[cat] : UNIT_A[cat], COL_MUTED);
        pui_text24(24, 66, num, COL_TEXT);
        pui_text16(24, 104, rev ? UNIT_A[cat] : UNIT_B[cat], COL_MUTED);
        pui_text24(24, 124, res, COL_PRIMARY);
        const char *keys[16] = {"7", "8", "9", "清空", "4", "5", "6", "退格",
                                "1", "2", "3", "类别", "0", ".", "-", "交换"};
        for (int row = 0; row < 4; row++) {
            for (int col = 0; col < 4; col++) {
                const char *lb = keys[row * 4 + col];
                int big = (row * 4 + col == 3 || row * 4 + col == 7 || row * 4 + col == 11 || row * 4 + col == 15) ? 0 : 1;
                int isop = (row * 4 + col == 3 || row * 4 + col == 7 || row * 4 + col == 11 || row * 4 + col == 15);
                pui_btn(352 + col * 50, 32 + row * 34, 46, 30, lb,
                        isop ? COL_PRIMARY_CONTAINER : COL_SECONDARY_CONTAINER,
                        isop ? COL_ON_PRIMARY_CONTAINER : COL_ON_SECONDARY_CONTAINER, big);
            }
        }
        pui_flush();
        pui_sleep(40);
    }
    pui_app_end();
    return 0;
}
