#include "../common/papp_ui.h"

int main(void) {
    if (pui_app_begin() != 0) return 1;
    char dec[12] = "0";
    while (!pui_back) {
        int tx, ty;
        if (pui_poll(&tx, &ty)) {
            if (pui_back_hit(tx, ty)) break;
            if (tx >= 390 && tx < 552 && ty >= 32 && ty < 166) {
                int col = (tx - 390) / 54;
                int row = (ty - 32) / 34;
                if (col >= 0 && col < 3 && row >= 0 && row < 4) {
                    int k = row * 3 + col;
                    if (k == 9) {
                        strcpy(dec, "0");
                    } else if (k == 11) {
                        size_t l = strlen(dec);
                        if (l > 1) dec[l - 1] = 0;
                        else strcpy(dec, "0");
                    } else {
                        char d = 0;
                        if (k == 0) d = '7';
                        else if (k == 1) d = '8';
                        else if (k == 2) d = '9';
                        else if (k == 3) d = '4';
                        else if (k == 4) d = '5';
                        else if (k == 5) d = '6';
                        else if (k == 6) d = '1';
                        else if (k == 7) d = '2';
                        else if (k == 8) d = '3';
                        else if (k == 10) d = '0';
                        if (d) {
                            char add[2] = {d, 0};
                            if (!strcmp(dec, "0")) dec[0] = 0;
                            if (strlen(dec) < 9) strncat(dec, add, sizeof dec - strlen(dec) - 1);
                            if (!dec[0]) strcpy(dec, "0");
                        }
                    }
                }
            }
        }
        unsigned long long v = strtoull(dec, NULL, 10);
        char hex[32], bin[80];
        snprintf(hex, sizeof hex, "%llX", v);
        if (v == 0) {
            strcpy(bin, "0");
        } else {
            int bl = 0;
            int started = 0;
            for (int i = 31; i >= 0; i--) {
                int b = (int)((v >> i) & 1);
                if (b) started = 1;
                if (started && bl < (int)sizeof bin - 2) bin[bl++] = (char)('0' + b);
            }
            bin[bl] = 0;
            if (!bl) strcpy(bin, "0");
        }
        pui_bg();
        pui_topbar("进制转换");
        pui_rrect(8, 34, 376, 128, 16, COL_CARD);
        pui_text16(22, 42, "DEC", COL_MUTED);
        pui_text24(22, 60, dec, COL_TEXT);
        pui_text16(22, 94, "HEX", COL_MUTED);
        pui_text24(22, 112, hex, COL_PRIMARY);
        pui_text16(22, 142, "BIN", COL_MUTED);
        pui_text16(160, 142, bin, COL_PRIMARY);
        static const char *keys[12] = {"7", "8", "9", "4", "5", "6", "1", "2", "3", "清空", "0", "退格"};
        for (int row = 0; row < 4; row++) {
            for (int col = 0; col < 3; col++) {
                int k = row * 3 + col;
                const char *lb = keys[k];
                int small = (k == 9 || k == 11);
                pui_btn(390 + col * 54, 32 + row * 34, 50, 30, lb,
                        small ? COL_PRIMARY_CONTAINER : COL_SECONDARY_CONTAINER,
                        small ? COL_ON_PRIMARY_CONTAINER : COL_ON_SECONDARY_CONTAINER,
                        small ? 0 : 1);
            }
        }
        pui_flush();
        pui_sleep(40);
    }
    pui_app_end();
    return 0;
}
