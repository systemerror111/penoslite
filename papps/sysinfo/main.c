#include "../common/papp_ui.h"
#include "../../sdk/penos_sdk.h"

static int json_int(const char *j, const char *key, int def) {
    char pat[48];
    snprintf(pat, sizeof pat, "\"%s\":", key);
    const char *p = strstr(j, pat);
    if (!p) return def;
    return atoi(p + strlen(pat));
}
static void json_str(const char *j, const char *key, char *out, size_t n) {
    out[0] = 0;
    char pat[48];
    snprintf(pat, sizeof pat, "\"%s\":\"", key);
    const char *p = strstr(j, pat);
    if (!p) return;
    p += strlen(pat);
    size_t i = 0;
    while (*p && *p != '"' && i + 1 < n) out[i++] = *p++;
    out[i] = 0;
}
static int read_meminfo(int *total_mb, int *avail_mb) {
    FILE *f = fopen("/proc/meminfo", "r");
    if (!f) return -1;
    char line[256];
    int total = 0, avail = 0;
    while (fgets(line, sizeof line, f)) {
        if (!strncmp(line, "MemTotal:", 9)) total = atoi(line + 9);
        else if (!strncmp(line, "MemAvailable:", 13)) avail = atoi(line + 13);
    }
    fclose(f);
    *total_mb = total / 1024;
    *avail_mb = avail / 1024;
    return 0;
}
static long long uptime_sec(void) {
    FILE *f = fopen("/proc/uptime", "r");
    if (!f) return 0;
    double up = 0;
    if (fscanf(f, "%lf", &up) != 1) up = 0;
    fclose(f);
    return (long long)up;
}
static void fmt_size(long long mb, char *out, size_t n) {
    if (mb >= 1024) snprintf(out, n, "%.1fG", (double)mb / 1024.0);
    else snprintf(out, n, "%lldM", mb);
}

int main(void) {
    if (pui_app_begin() != 0) return 1;
    char status[2048] = "";
    int battery = -1, charging = 0, temp = -1;
    char ip[64] = "", ver[24] = "", model[64] = "";
    int mem_tot = 0, mem_avail = 0;
    long long st_tot_mb = 0, st_used_mb = 0;
    time_t last_fetch = 0;
    while (!pui_back) {
        int tx, ty;
        if (pui_poll(&tx, &ty)) {
            if (pui_back_hit(tx, ty)) break;
        }
        time_t now = time(NULL);
        if (now != last_fetch) {
            last_fetch = now;
            if (penos_status(status, sizeof status) > 0) {
                battery = json_int(status, "battery", battery);
                const char *ch = strstr(status, "\"charging\":");
                if (ch) charging = (strstr(ch, "true") && strstr(ch, "true") < ch + 16) ? 1 : 0;
                temp = json_int(status, "temp", temp);
                json_str(status, "ip", ip, sizeof ip);
                json_str(status, "version", ver, sizeof ver);
                json_str(status, "model", model, sizeof model);
            }
            read_meminfo(&mem_tot, &mem_avail);
            struct statvfs sv;
            if (statvfs("/sys_data", &sv) == 0) {
                st_tot_mb = (long long)sv.f_blocks * (long long)sv.f_frsize / (1024 * 1024);
                st_used_mb = (long long)(sv.f_blocks - sv.f_bavail) * (long long)sv.f_frsize / (1024 * 1024);
            }
        }
        pui_bg();
        pui_topbar("系统信息");
        if (ver[0]) {
            char vb[32];
            snprintf(vb, sizeof vb, "v%s", ver);
            pui_text16(188, 14, vb, COL_MUTED);
        }
        /* card 1: battery + temp */
        pui_rrect(8, 38, 268, 56, 14, COL_CARD);
        {
            char b[64];
            if (battery < 0) snprintf(b, sizeof b, "电量 --");
            else snprintf(b, sizeof b, "电量 %d%%%s", battery, charging ? " 充电" : "");
            pui_text16(22, 46, b, COL_TEXT);
            char tb[32];
            snprintf(tb, sizeof tb, "%dC", temp);
            pui_text16(248 - (int)strlen(tb) * 10, 46, tb, COL_MUTED);
            int bw = 240;
            pui_rrect(22, 74, bw, 10, 5, 0xE7E0EC);
            int fill = 0;
            if (battery > 0) fill = bw * battery / 100;
            if (fill > bw) fill = bw;
            if (fill < 10) fill = 10;
            pui_rrect(22, 74, fill, 10, 5, charging ? COL_GREEN : COL_PRIMARY);
        }
        /* card 2: uptime + memory */
        pui_rrect(284, 38, 268, 56, 14, COL_CARD);
        {
            long long up = uptime_sec();
            char ub[80];
            long long days = up / 86400, hrs = (up % 86400) / 3600, mins = (up % 3600) / 60;
            if (days > 0) snprintf(ub, sizeof ub, "运行时间 %lld天 %lld小时", days, hrs);
            else snprintf(ub, sizeof ub, "运行时间 %lld小时 %lld分", hrs, mins);
            pui_text16(298, 46, ub, COL_TEXT);
            char mb[80];
            int used = mem_tot - mem_avail;
            if (used < 0) used = 0;
            snprintf(mb, sizeof mb, "内存 已用 %dM / %dM", used, mem_tot);
            pui_text16(298, 70, mb, COL_TEXT);
        }
        /* card 3: storage + network */
        pui_rrect(8, 102, 544, 62, 14, COL_CARD);
        {
            char s1[96], s2[96], u2[32], t2[32];
            fmt_size(st_used_mb, u2, sizeof u2);
            fmt_size(st_tot_mb, t2, sizeof t2);
            snprintf(s1, sizeof s1, "存储 已用 %s / %s", u2, t2);
            pui_text16(22, 110, s1, COL_TEXT);
            int bw = 516;
            int pct = st_tot_mb > 0 ? (int)(st_used_mb * 100 / st_tot_mb) : 0;
            pui_rrect(22, 130, bw, 8, 4, 0xE7E0EC);
            int fill = bw * pct / 100;
            if (fill < 8) fill = 8;
            if (fill > bw) fill = bw;
            pui_rrect(22, 130, fill, 8, 4, COL_PRIMARY);
            if (ip[0]) snprintf(s2, sizeof s2, "网络 %s:%d", ip, PENOS_HTTP_PORT);
            else snprintf(s2, sizeof s2, "网络 未连接");
            pui_text16(22, 144, s2, ip[0] ? COL_TEXT : COL_DANGER);
            if (model[0]) pui_text16(374, 144, model, COL_MUTED);
        }
        pui_flush();
        pui_sleep(50);
    }
    pui_app_end();
    return 0;
}
