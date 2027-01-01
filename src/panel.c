#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <strings.h>
#include <stdarg.h>
#include <ctype.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>
#include <dirent.h>
#include <limits.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <sys/time.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/select.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/reboot.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <net/if.h>
#include <linux/fb.h>
#include <linux/input.h>

#include "font5x7.h"
#include "cnfont.h"
#include "cjkfont.h"
#include "latin16.h"
#include "digfont.h"
#include "bigfont.h"
#define MINIMP3_IMPLEMENTATION
#include "minimp3.h"

#define ROOT "/sys_data/panel"
#define MEDIA_MUSIC ROOT "/media/music"
#define MEDIA_IMAGES ROOT "/media/images"
#define DIR_BOOKS ROOT "/media/books"
#define SCHED_FILE ROOT "/config/schedule"
#define DIR_CONFIG ROOT "/config"
#define CONFIG_FILE DIR_CONFIG "/settings"
#define LOG_FILE ROOT "/logs/panel.log"
#define WWW_INDEX ROOT "/www/index.html"
#define BOOT_STOCK_FLAG ROOT "/boot_stock"
#define PRE_RUN "/data/pre_run.sh"
#define WALLPAPER_FILE ROOT "/wallpaper.rgb565"
#define WALLPAPER_BLUR_FILE ROOT "/wallpaper_blur.rgb565"
#define TOUCH_DEV "/dev/input/event2"
#define TILE_W 166
#define TILE_H 58
#define TILE_X0 16
#define TILE_X1 192
#define TILE_X2 368
#define TILE_Y0 34
#define TILE_Y1 98
/* Material Design 3 (baseline light scheme, purple primary) */
#define C_BG_TOP 0xFEF7FFu
#define C_BG_BOTTOM 0xF3EDF7u
#define C_TEXT 0x1D1B20u
#define C_MUTED 0x49454Fu
#define C_ACCENT 0x6750A4u
#define C_ACCENT2 0xE8DEF8u
#define C_CARD 0xF7F2FAu
#define C_CARD_BORDER 0xCAC4D0u
#define C_WHITE 0xFFFFFFu
#define C_DANGER 0xB3261Eu
#define C_GREEN 0x146C2Eu
#define C_MD3_PRIMARY_CONTAINER 0xEADDFFu
#define C_MD3_SECONDARY_CONTAINER 0xE8DEF8u
#define C_MD3_SURFACE 0xFEF7FFu
#define C_MD3_SURFACE_LOW 0xF7F2FAu
#define C_MD3_OUTLINE 0x79747Eu

typedef struct {
    int x, y, w, h;
    int icon;
    int action;
    const char *label;
} HomeTile;
static const HomeTile HOME_TILES[] = {
    {8, 34, 130, 58, 0, 0, "查词"},
    {146, 34, 130, 58, 1, 1, "音乐"},
    {284, 34, 130, 58, 6, 4, "原厂"},
    {422, 34, 130, 58, 2, 2, "文件"},
    {8, 98, 130, 58, 3, 3, "设置"},
    {146, 98, 130, 58, 14, 9, "商店"},
    {284, 98, 130, 58, 8, 7, "游戏"},
    {422, 98, 130, 58, 9, 8, "应用"},
};
#define HOME_TILES_COUNT ((int)(sizeof(HOME_TILES) / sizeof(HOME_TILES[0])))
#define PANEL_MODEL "作业帮词典笔D2"
#define MAX_MUSIC_TRACKS 64
#define MUSIC_LINE_CHARS 34
#define SNAKE_W 28
#define SNAKE_H 11
#define SNAKE_CELL 11

static volatile sig_atomic_t running = 1;
static int listen_fd = -1;
static int wd_fd = -1;
static int fb_fd = -1;
static uint8_t *fb_base = NULL;
static int fb_w = 0, fb_h = 0, fb_bpp = 0, fb_stride = 0, fb_yoff = 0;
static size_t fb_size = 0;
static int fb_virtual_h = 0;
static int fb_rot = 0;
static int ui_w = 0, ui_h = 0;
static int port_num = 8080;
static int brightness = 10;
static int volume = 80;
static pid_t play_pid = -1;
static pid_t dict_pid = -1;
static char play_name[256] = "";
static int ui_suspended = 0;
static int dirty = 1;
static time_t last_ui_sec = 0;
static time_t last_count_time = 0;
static int music_count = 0;
static int images_count = 0;
static uint16_t *wallpaper = NULL;
static uint16_t *wallpaper_blur = NULL;
static uint16_t *ocl_clock_img = NULL;
static uint16_t *ocl_lock_img = NULL;
static int ocl_clock_overlay = 1;
static int ocl_clock_html = 0, ocl_lock_html = 0;
static int ocl_clock_live = 1;
static char ocl_clock_rel[160] = "", ocl_lock_rel[160] = "";
static char ocl_clock_entry[128] = "index.html", ocl_lock_entry[128] = "index.html";
static char home_custom[160] = "";
static int ui_view = 0;
static int last_render_view = -1;
static int anim_force = 0;
static unsigned char *ui_prev_frame = NULL;
static unsigned char *ui_anim_new = NULL;
static int confirm_action = 0;
static char ui_msg[160] = "";
static char pin[8] = "";
static int locked = 0;
static int lock_prev_view = 0;
static int lock_entry_visible = 0;
static char pin_entry[8] = "";
static time_t ui_msg_until = 0;
static int touch_fd = -1;
static int touch_minx = 0, touch_maxx = 170;
static int touch_miny = 0, touch_maxy = 540;
static int touch_raw_x = 0, touch_raw_y = 0;
static int touch_slot = 0;
static int touch_down = 0, touch_pending_down = 0, touch_pending_up = 0;
static int touch_start_x = 0, touch_start_y = 0;
static long touch_start_ms = 0;
static int suspend_touch_down = 0;
static long suspend_touch_ms = 0;
static int key_fd0 = -1, key_fd3 = -1;
static char music_tracks[MAX_MUSIC_TRACKS][256];
static int music_tracks_count = 0;
static int music_sel = 0;
static char wifi_ssid[64] = "";
static char wifi_pass[64] = "";
static int wifi_field = 0;
static int kb_shift = 0;
static int kb_symbols = 0;
static int kb_mode = 0;
static char ai_key[256] = "";
static char ai_model[64] = "deepseek-chat";
static char ai_prompt[512] = "";
static char ai_answer[4096] = "";
static char ai_status[128] = "";
static pid_t ai_pid = -1;
static int ai_loading = 0;
static pid_t ext_pid = -1;
static char ext_name[64] = "";
static int screen_off = 0;
static int screen_off_counting = 0;
static long screen_off_ms = 0;
static long last_activity_ms = 0;
static int power_key_down = 0;
static long power_key_down_ms = 0;
static char fg_app_id[64] = "";
static pid_t stock_pid = -1;
static long last_stock_render = 0;
static int clock_flip = 1;
static int auto_off_sec = 10;
static int auto_lock = 1;
static int low_batt_warned = 0;
static uint32_t clock_color = 0x1D1B20;
static int am_tab = 0;
static int am_page = 0;
static char am_pkg_names[32][128];
static long long am_pkg_sizes[32];
static int am_pkg_count = 0;
static char am_del_id[80] = "";
static long am_del_ms = 0;
static CnGlyph *cust_cn = NULL;
static int cust_cn_count = 0;
static CjkGlyph *cust_cjk = NULL;
static int cust_cjk_count = 0;
static int g2048[4][4];
static int g2048_score = 0;
static int g2048_over = 0;
static int g2048_started = 0;
static int snake_x[512], snake_y[512];
static int snake_len = 0;
static int snake_dir = 0;
static int snake_food_x = 0, snake_food_y = 0;
static int snake_score = 0;
static int snake_over = 0;
static int snake_started = 0;
static long snake_last_ms = 0;
static int ttt[3][3];
static int ttt_result = 0;
static int ttt_started = 0;

/* ---------- store ---------- */
#define STORE_CATALOG_URL "https://xiangsudev.cn/plugin-center/api/pen_apps.json"
#define STORE_GH_CATALOG_URL "https://ghproxy.net/https://raw.githubusercontent.com/systemerror111/penoslite/store/xs.json"
static const char *STORE_GH_URLS[] = {
    "https://ghproxy.net/https://raw.githubusercontent.com/systemerror111/penoslite/store/xs.json",
    "https://gh-proxy.com/https://raw.githubusercontent.com/systemerror111/penoslite/store/xs.json",
    "https://raw.githubusercontent.com/systemerror111/penoslite/store/xs.json",
};
#define STORE_JSON "/tmp/pen_store.json"
#define STORE_TMP "/tmp/pen_store.tmp"
#define STORE_GH_JSON "/tmp/pen_store_gh.json"
#define STORE_GH_TMP "/tmp/pen_store_gh.tmp"
#define STORE_STATUS "/tmp/pen_store_status"
#define MAX_STORE_APPS 32
#define MAX_STORE_SRC_APPS 32
#define STORE_ROWS 3
#define STORE_SRC_XS 0
#define STORE_SRC_GH 1
typedef struct {
    char id[64];
    char name[128];
    char summary[256];
    char category[32];
    char version[32];
    char minver[32];
    char download[256];
    char sha256[80];
    long long size;
    int source;
} StoreApp;
static StoreApp store_apps[MAX_STORE_APPS];
static StoreApp store_xs_apps[MAX_STORE_SRC_APPS];
static StoreApp store_gh_apps[MAX_STORE_SRC_APPS];
static int store_xs_count = 0;
static int store_gh_count = 0;
static int store_count = 0;
static int store_loaded = 0;
static int store_page = 0;
static int store_loading = 0;
static pid_t store_fetch_pid = -1;
static pid_t store_gh_pid = -1;
static int store_gh_try = 0;
static pid_t store_install_pid = -1;
static char store_installing[64] = "";
static char store_status[64] = "";
static long store_status_ms = 0;

/* ---------- pen-side NetEase ---------- */
#define NE_SONGS_MAX 24
#define NE_ROWS 3
typedef struct {
    long long id;
    char name[96];
    char artist[64];
    int fee;
} NeSong;
static NeSong ne_songs[NE_SONGS_MAX];
static int ne_count = 0;
static int ne_page = 0;
static int ne_loading = 0;
static pid_t ne_fetch_pid = -1;
static pid_t ne_dl_pid = -1;
static int ne_dl_index = -1;
static char ne_status[96] = "";
static int ne_chart = 0;
static const long NE_CHART_IDS[3] = {3778678, 3779629, 19723756};
static const char *NE_CHART_NAMES[3] = {"热歌榜", "新歌榜", "飙升榜"};

/* ---------- TXT reader ---------- */
#define MAX_BOOKS 32
#define TXT_LINES 6
#define TXT_MAX_BYTES (2 * 1024 * 1024)
static char book_names[MAX_BOOKS][128];
static int book_count = 0;
static int book_page = 0;
static char *txt_data = NULL;
static size_t txt_len = 0;
static int *txt_offsets = NULL;
static int txt_pages = 1;
static int txt_page = 0;
static char txt_name[160] = "";
static char txt_path[PATH_MAX] = "";

/* ---------- schedule / alarms ---------- */
#define MAX_COURSES 32
#define MAX_ALARMS 16
typedef struct {
    int weekday;
    char time[8];
    char title[64];
} Course;
typedef struct {
    char time[8];
    char title[64];
    int enabled;
} Alarm;
typedef struct {
    char time[8];
    char title[64];
    int kind;
} SchedItem;
static Course courses[MAX_COURSES];
static int course_count = 0;
static Alarm alarms[MAX_ALARMS];
static int alarm_count = 0;
static SchedItem sched_items[MAX_COURSES + MAX_ALARMS];
static int sched_item_count = 0;
static int sched_page = 0;
static int sched_last_min = -1;
static int sched_last_yday = -1;
static int sched_calendar = 0;
static int cal_year = 0;
static int cal_month = 0;

/* ---------- weather ---------- */
static char weather_text[96] = "";
static char weather_cn[64] = "";
static char weather_raw[192] = "";
static pid_t weather_pid = -1;
static int weather_loading = 0;
static long weather_last = 0;

/* ---------- temp / flashlight / ftp ---------- */
static int cpu_temp_c = 0;
static int flash_on = 0;
static pid_t ftp_pid = -1;
static int ftp_on = 0;
static int battery_pct = -1;
static int charging = 0;
static int standby = 0;
static int cc_prev_view = 0;
static int anim_mode = 0;
static int key_back_down = 0;
static int shot_combo = 0;
static int off_tap_pending = 0;
static long off_tap_ms = 0;
static int wake_ignore_touch = 0;

/* ---------- on-pen file manager ---------- */
#define MAX_FM_FILES 64
static char fm_names[MAX_FM_FILES][128];
static long long fm_sizes[MAX_FM_FILES];
static int fm_count = 0;
static int fm_dir = 0; /* 0 music, 1 images, 2 books */
static int fm_page = 0;
static int txt_back_view = 17;
static pid_t img_pid = -1;
static int img_index = 0;
static uint16_t *img_pixels = NULL;
static int img_w = 0, img_h = 0;
static int img_loading = 0;
static int img_error = 0;
static char term_cmd[256] = "";
static char term_out[2048] = "";
static pid_t term_pid = -1;
static long term_start_ms = 0;
static char pack_status[256] = "";
static pid_t pack_pid = -1;

/* ---------- pomodoro ---------- */
static int pomo_running = 0;
static int pomo_mode = 0; /* 0 focus 25min, 1 break 5min */
static int pomo_remaining = 25 * 60;
static long pomo_end_ms = 0;
static int pomo_done = 0;

/* ---------- installed app desktop ---------- */
#define MAX_APP_ENTRIES 32
#define APPS_PER_PAGE 8
#define APPS_FIXED 10
typedef struct {
    char id[64];
    char name[64];
} AppEntry;
static AppEntry app_list[MAX_APP_ENTRIES];
static int app_count = 0;
static char app_order[MAX_APP_ENTRIES][64];
static int app_order_count = 0;
static int app_page = 0;
static int apps_scroll = 0;
static void app_list_scan(void);
static int store_json_str(const char *obj, size_t len, const char *key,
                          char *out, size_t cap);

static void on_signal(int sig) { (void)sig; running = 0; }
static void input_grab(int on);
static void app_input_release(int release);
static long now_ms(void);
static void draw_store_page(void);
static void draw_pomodoro_page(void);
static void draw_ne_page(void);
static void store_page_open(void);
static void store_tap(int ex, int ey, int dx, int dy);
static void pomo_tap(int ex, int ey);
static void pomo_tick(void);
static void store_tick(void);
static void ne_page_open(void);
static void ne_tap(int ex, int ey, int dx, int dy);
static void ne_song_walk(const char *obj, size_t olen, long long *id,
                         char *name, size_t ncap, char *artist, size_t acap, int *fee);
static void draw_book_page(void);
static void draw_txt_page(void);
static void draw_sched_page(void);
static void book_page_open(void);
static void book_tap(int ex, int ey, int dx, int dy);
static void txt_tap(int ex, int ey, int dx, int dy);
static void sched_tap(int ex, int ey, int dx, int dy);
static void sched_tick(void);
static void sched_build_today(void);
static void load_schedule(void);
static void save_schedule(void);
static int sched_page_count(void);
static int start_playback(const char *path, const char *name, int client_fd);
static void stop_play(void);
static void set_white_leds(int on);
static void flash_toggle(void);
static int read_cpu_temp(void);
static void ftp_start(void);
static void ftp_stop(void);
static void stop_stock(void);
static int launch_app_id(const char *id, int client_fd);
static int rm_rf(const char *path);
static long long dir_size(const char *path);
static void font_reload_custom(void);
static void am_open_packages(void);
static void draw_mixed_clip(int x, int y, const char *s, int maxw, uint32_t color);
static void draw_launcher(void);
static int launch_dict(int client_fd);
static void music_reload(void);
static void file_page_open(void);
static void open_original(void);
static void draw_mixed_button(int x, int y, int w, int h, const char *label, uint32_t fill, uint32_t fg);
static void draw_ai_wrapped(int x, int y, const char *text, int maxw, int maxlines, uint32_t color);
static int am_page_count(void);
static void stop_active_app(void);
static void stop_dict(void);

static void logmsg(const char *fmt, ...) {
    FILE *f = fopen(LOG_FILE, "a");
    if (!f) return;
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    fprintf(f, "[%04d-%02d-%02d %02d:%02d:%02d] ",
            tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
            tm.tm_hour, tm.tm_min, tm.tm_sec);
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
}

typedef struct {
    char *p;
    size_t len;
    size_t cap;
} Str;

static void str_need(Str *s, size_t n) {
    if (s->len + n + 1 <= s->cap) return;
    size_t cap = s->cap ? s->cap : 512;
    while (cap < s->len + n + 1) cap *= 2;
    char *p = realloc(s->p, cap);
    if (!p) _exit(1);
    s->p = p;
    s->cap = cap;
}
static void str_addn(Str *s, const char *p, size_t n) {
    str_need(s, n);
    memcpy(s->p + s->len, p, n);
    s->len += n;
    s->p[s->len] = 0;
}
static void str_add(Str *s, const char *p) { str_addn(s, p, strlen(p)); }
static void str_printf(Str *s, const char *fmt, ...) {
    char t[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(t, sizeof t, fmt, ap);
    va_end(ap);
    if (n < 0) return;
    if (n >= (int)sizeof t) n = (int)sizeof t - 1;
    str_addn(s, t, (size_t)n);
}
static void str_json(Str *s, const char *v) {
    str_add(s, "\"");
    for (const unsigned char *p = (const unsigned char *)v; *p; p++) {
        if (*p == '"' || *p == '\\') {
            char e[2] = {'\\', (char)*p};
            str_addn(s, e, 2);
        } else if (*p == '\n') {
            str_add(s, "\\n");
        } else if (*p == '\r') {
            str_add(s, "\\r");
        } else if (*p == '\t') {
            str_add(s, "\\t");
        } else if (*p < 0x20) {
            char t[8];
            snprintf(t, sizeof t, "\\u%04x", *p);
            str_add(s, t);
        } else {
            str_addn(s, (const char *)p, 1);
        }
    }
    str_add(s, "\"");
}

static int hexval(int c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
static void url_decode(const char *src, char *dst, size_t n) {
    size_t o = 0;
    for (size_t i = 0; src[i] && o + 1 < n; i++) {
        if (src[i] == '%' && isxdigit((unsigned char)src[i + 1]) &&
            isxdigit((unsigned char)src[i + 2])) {
            int hi = hexval((unsigned char)src[i + 1]);
            int lo = hexval((unsigned char)src[i + 2]);
            dst[o++] = (char)((hi << 4) | lo);
            i += 2;
        } else if (src[i] == '+') {
            dst[o++] = ' ';
        } else {
            dst[o++] = src[i];
        }
    }
    dst[o] = 0;
}
static int kv_get(const char *q, const char *key, char *out, size_t n) {
    if (!q) return -1;
    size_t kl = strlen(key);
    const char *p = q;
    while (*p) {
        const char *amp = strchr(p, '&');
        size_t seglen = amp ? (size_t)(amp - p) : strlen(p);
        if (seglen >= kl && !strncmp(p, key, kl) &&
            (seglen == kl || p[kl] == '=')) {
            char tmp[2048];
            if (seglen > kl + 1) {
                size_t vlen = seglen - kl - 1;
                if (vlen >= sizeof tmp) vlen = sizeof tmp - 1;
                memcpy(tmp, p + kl + 1, vlen);
                tmp[vlen] = 0;
            } else {
                tmp[0] = 0;
            }
            url_decode(tmp, out, n);
            return 0;
        }
        if (!amp) break;
        p = amp + 1;
    }
    return -1;
}

static void pct_encode(const char *in, char *out, size_t n) {
    static const char *hex = "0123456789ABCDEF";
    size_t o = 0;
    for (const unsigned char *p = (const unsigned char *)in; *p; p++) {
        if ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') ||
            (*p >= '0' && *p <= '9') || *p == '-' || *p == '_' || *p == '.' || *p == '~') {
            if (o + 1 >= n) break;
            out[o++] = (char)*p;
        } else {
            if (o + 3 >= n) break;
            out[o++] = '%';
            out[o++] = hex[*p >> 4];
            out[o++] = hex[*p & 15];
        }
    }
    out[o] = 0;
}

static int safe_name(const char *name) {
    if (!name || !*name) return 0;
    size_t l = strlen(name);
    if (l > 200) return 0;
    if (name[0] == '.') return 0;
    if (strstr(name, "..")) return 0;
    for (const unsigned char *p = (const unsigned char *)name; *p; p++) {
        if (*p == '/' || *p == '\\' || *p < 0x20 || *p == 0x7f) return 0;
    }
    return 1;
}
static const char *dir_base(const char *dir) {
    if (!strcmp(dir, "music")) return MEDIA_MUSIC;
    if (!strcmp(dir, "images")) return MEDIA_IMAGES;
    if (!strcmp(dir, "books")) return DIR_BOOKS;
    if (!strcmp(dir, "packages")) return ROOT "/media/packages";
    return NULL;
}

/* ---------- settings / audio ---------- */
static void apply_brightness(int b) {
    FILE *f = fopen("/sys/class/backlight/pwm4_backlight/brightness", "w");
    if (f) {
        fprintf(f, "%d\n", b);
        fclose(f);
    }
}
static void screen_off_set(int on) {
    if (on == screen_off) return;
    screen_off = on;
    if (on) {
        screen_off_counting = 1;
        screen_off_ms = now_ms();
        off_tap_pending = 0;
        wake_ignore_touch = 0;
        if (standby) {
            if (ftp_on) ftp_stop();
            if (stock_pid > 0) {
                if (ui_view == 12) ui_view = 0;
                stop_stock();
            }
        }
    } else {
        screen_off_counting = 0;
        off_tap_pending = 0;
        wake_ignore_touch = 0;
    }
    apply_brightness(on ? 0 : brightness);
    dirty = 1;
    logmsg("screen %s", on ? "off" : "on");
}
static void apply_volume(int v) {
    char cmd[512];
    system("amixer -q -c 0 sset 'Playback Digital Mute' off >/dev/null 2>&1");
    system("amixer -q -c 0 sset 'Playback Analog Mute' off >/dev/null 2>&1");
    system("amixer -q -c 0 sset 'Speakers' on >/dev/null 2>&1");
    system("amixer -q -c 0 sset 'Left Output Mixer Left DAC OUT' on >/dev/null 2>&1");
    system("amixer -q -c 0 sset 'Right Output Mixer Right DAC OUT' on >/dev/null 2>&1");
    snprintf(cmd, sizeof cmd,
             "amixer -q -c 0 sset 'Playback Master' %d%% >/dev/null 2>&1", v);
    system(cmd);
}
static void load_settings(void) {
    FILE *f = fopen(CONFIG_FILE, "r");
    if (!f) return;
    char line[512];
    while (fgets(line, sizeof line, f)) {
        int v;
        if (sscanf(line, "brightness=%d", &v) == 1 && v >= 0 && v <= 10) brightness = v;
        else if (sscanf(line, "volume=%d", &v) == 1 && v >= 0 && v <= 100) volume = v;
        else if (sscanf(line, "ai_key=%255[^\n]", ai_key) == 1) { }
        else if (sscanf(line, "ai_model=%63[^\n]", ai_model) == 1) { }
        else if (sscanf(line, "standby=%d", &standby) == 1) { }
        else if (sscanf(line, "clock_flip=%d", &clock_flip) == 1) { }
        else if (sscanf(line, "home_custom=%159[^\n]", home_custom) == 1) { }
        else if (sscanf(line, "auto_off=%d", &auto_off_sec) == 1) { if (auto_off_sec < 0) auto_off_sec = 0; if (auto_off_sec > 600) auto_off_sec = 600; }
        else if (sscanf(line, "auto_lock=%d", &auto_lock) == 1) { auto_lock = auto_lock ? 1 : 0; }
        else if (sscanf(line, "clock_color=%x", (unsigned int *)&clock_color) == 1) { clock_color &= 0xFFFFFF; }
        else if (!strncmp(line, "pin=", 4)) {
            char *p = line + 4;
            char *e = p + strlen(p);
            while (e > p && (e[-1] == '\n' || e[-1] == '\r' || e[-1] == ' ')) *--e = 0;
            if (strlen(p) == 4 && strspn(p, "0123456789") == 4) snprintf(pin, sizeof pin, "%s", p);
        }
    }
    fclose(f);
}
static void save_settings(void) {
    FILE *f = fopen(CONFIG_FILE, "w");
    if (!f) return;
    fprintf(f, "brightness=%d\nvolume=%d\nai_key=%s\nai_model=%s\npin=%s\nstandby=%d\nclock_flip=%d\nhome_custom=%s\nauto_off=%d\nauto_lock=%d\nclock_color=%06X\n",
            brightness, volume, ai_key, ai_model, pin, standby, clock_flip, home_custom, auto_off_sec, auto_lock, (unsigned)clock_color);
    fclose(f);
}

/* ---------- watchdog ---------- */
static void wd_feed(void) {
    if (wd_fd >= 0) {
        char c = '1';
        ssize_t r = write(wd_fd, &c, 1);
        (void)r;
    }
}
static void wd_open(void) {
    if (getenv("PANEL_NOWATCHDOG")) {
        logmsg("watchdog disabled by env");
        return;
    }
    for (int i = 0; i < 20; i++) {
        wd_fd = open("/dev/watchdog", O_WRONLY | O_CLOEXEC);
        if (wd_fd >= 0) break;
        usleep(100000);
    }
    if (wd_fd < 0) {
        logmsg("watchdog open failed: %s", strerror(errno));
        return;
    }
    logmsg("watchdog opened");
    wd_feed();
}
static void wd_close(void) {
    if (wd_fd >= 0) {
        char v = 'V';
        ssize_t r = write(wd_fd, &v, 1);
        (void)r;
        close(wd_fd);
        wd_fd = -1;
    }
}

/* ---------- framebuffer + UI ---------- */
static uint16_t rgb565(uint32_t c) {
    uint32_t r = (c >> 16) & 0xff, g = (c >> 8) & 0xff, b = c & 0xff;
    return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}
static void fb_write_pixel(int x, int y, uint32_t color) {
    if (!fb_base || x < 0 || y < 0 || x >= fb_w || y >= fb_h) return;
    uint8_t *row = fb_base + (size_t)(y + fb_yoff) * (size_t)fb_stride;
    if (fb_bpp == 16) ((uint16_t *)row)[x] = rgb565(color);
    else if (fb_bpp == 32) ((uint32_t *)row)[x] = color;
}
static void fb_pixel(int x, int y, uint32_t color) {
    if (!fb_base || x < 0 || y < 0 || x >= ui_w || y >= ui_h) return;
    if (fb_rot) fb_write_pixel(y, fb_h - 1 - x, color);
    else fb_write_pixel(x, y, color);
}
static void fb_rect(int x, int y, int w, int h, uint32_t color) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) fb_pixel(x + i, y + j, color);
}
static void fb_clear(uint32_t color) {
    if (!fb_base) return;
    for (int y = 0; y < fb_h; y++) {
        uint8_t *row = fb_base + (size_t)(y + fb_yoff) * (size_t)fb_stride;
        if (fb_bpp == 16) {
            uint16_t c = rgb565(color);
            uint16_t *p = (uint16_t *)row;
            for (int x = 0; x < fb_w; x++) p[x] = c;
        } else if (fb_bpp == 32) {
            uint32_t *p = (uint32_t *)row;
            for (int x = 0; x < fb_w; x++) p[x] = color;
        }
    }
}
static void fb_blend_pixel(int x, int y, uint32_t color, uint8_t a);
static inline int alpha4_at(const uint8_t *row, int x);
static const BigGlyph *find_big(char c) {
    unsigned char u = (unsigned char)toupper((unsigned char)c);
    if (u < 0x20 || u > 0x7E) u = '?';
    return &BIG_FONT[u - 0x20];
}
static const Glyph5x7 *find_glyph(char c) {
    char u = (char)toupper((unsigned char)c);
    for (int i = 0; i < FONT5X7_COUNT; i++)
        if (FONT5X7[i].c == u) return &FONT5X7[i];
    for (int i = 0; i < FONT5X7_COUNT; i++)
        if (FONT5X7[i].c == '?') return &FONT5X7[i];
    return &FONT5X7[0];
}
static void fb_text(int x, int y, const char *text, int scale, uint32_t color) {
    if (!fb_base) return;
    if (scale < 1) scale = 1;
    int tw = 6 * scale, th = 7 * scale;
    for (; *text; text++) {
        const BigGlyph *g = find_big(*text);
        const uint8_t *px = (const uint8_t *)g->w;
        for (int ty = 0; ty < th; ty++) {
            int sy = ty * BIG_H / th;
            const uint8_t *row = px + sy * (BIG_W / 2);
            for (int tx = 0; tx < tw; tx++) {
                int sx = tx * BIG_W / tw;
                int a = alpha4_at(row, sx);
                if (a) fb_blend_pixel(x + tx, y + ty, color, (uint8_t)(a * 17));
            }
        }
        x += 6 * scale;
    }
}
static void fb_text_center(int y, const char *text, int scale, uint32_t color) {
    int w = (int)strlen(text) * 6 * scale;
    int x = (ui_w - w) / 2;
    if (x < 0) x = 0;
    fb_text(x, y, text, scale, color);
}
static int get_ip(char *out, size_t n) {
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s < 0) return -1;
    struct ifreq ifr;
    memset(&ifr, 0, sizeof ifr);
    strncpy(ifr.ifr_name, "wlan0", IFNAMSIZ - 1);
    if (ioctl(s, SIOCGIFADDR, &ifr) < 0) {
        close(s);
        return -1;
    }
    struct sockaddr_in *sin = (struct sockaddr_in *)&ifr.ifr_addr;
    if (!inet_ntop(AF_INET, &sin->sin_addr, out, (socklen_t)n)) {
        close(s);
        return -1;
    }
    close(s);
    return 0;
}
static int count_files(const char *dir) {
    DIR *d = opendir(dir);
    if (!d) return 0;
    int c = 0;
    struct dirent *de;
    while ((de = readdir(d))) {
        if (de->d_name[0] == '.') continue;
        char p[PATH_MAX];
        snprintf(p, sizeof p, "%s/%s", dir, de->d_name);
        struct stat st;
        if (stat(p, &st) == 0 && S_ISREG(st.st_mode)) c++;
    }
    closedir(d);
    return c;
}
static void refresh_counts(void) {
    music_count = count_files(MEDIA_MUSIC);
    images_count = count_files(MEDIA_IMAGES);
    last_count_time = time(NULL);
}
static int wpa_request(const char *cmd, char *reply, size_t rlen) {
    int fd = socket(AF_UNIX, SOCK_DGRAM, 0);
    if (fd < 0) return -1;
    struct sockaddr_un local, dest;
    memset(&local, 0, sizeof local);
    memset(&dest, 0, sizeof dest);
    local.sun_family = AF_UNIX;
    snprintf(local.sun_path, sizeof local.sun_path, "/tmp/panel_wpa_%d", (int)getpid());
    unlink(local.sun_path);
    if (bind(fd, (struct sockaddr *)&local, sizeof local) < 0) {
        close(fd);
        return -1;
    }
    struct timeval tv = {1, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    dest.sun_family = AF_UNIX;
    strncpy(dest.sun_path, "/var/run/wpa_supplicant/wlan0", sizeof dest.sun_path - 1);
    if (sendto(fd, cmd, strlen(cmd), 0, (struct sockaddr *)&dest, sizeof dest) < 0) {
        close(fd);
        unlink(local.sun_path);
        return -1;
    }
    ssize_t r = recv(fd, reply, rlen - 1, 0);
    close(fd);
    unlink(local.sun_path);
    if (r <= 0) return -1;
    reply[r] = 0;
    return 0;
}
static void wpa_status_ssid(char *out, size_t n) {
    out[0] = 0;
    char reply[2048];
    if (wpa_request("STATUS\n", reply, sizeof reply) != 0) return;
    char *p = strstr(reply, "ssid=");
    if (!p) return;
    p += 5;
    char *nl = strchr(p, '\n');
    size_t len = nl ? (size_t)(nl - p) : strlen(p);
    if (len >= n) len = n - 1;
    memcpy(out, p, len);
    out[len] = 0;
}
static int fb_raw_xy(int x, int y, int *fx, int *fy) {
    if (!fb_base || x < 0 || y < 0 || x >= ui_w || y >= ui_h) return -1;
    int rx, ry;
    if (fb_rot) {
        rx = y;
        ry = fb_h - 1 - x;
    } else {
        rx = x;
        ry = y;
    }
    if (rx < 0 || ry < 0 || rx >= fb_w || ry >= fb_h) return -1;
    *fx = rx;
    *fy = ry;
    return 0;
}
static void fb_pixel565(int x, int y, uint16_t c16) {
    int fx, fy;
    if (fb_raw_xy(x, y, &fx, &fy) != 0) return;
    uint8_t *row = fb_base + (size_t)(fy + fb_yoff) * (size_t)fb_stride;
    if (fb_bpp == 16) {
        ((uint16_t *)row)[fx] = c16;
    } else if (fb_bpp == 32) {
        uint32_t r = ((c16 >> 11) & 31) * 255 / 31;
        uint32_t g = ((c16 >> 5) & 63) * 255 / 63;
        uint32_t b = (c16 & 31) * 255 / 31;
        ((uint32_t *)row)[fx] = (r << 16) | (g << 8) | b;
    }
}
static int fb_read565(int x, int y, uint16_t *out) {
    int fx, fy;
    if (fb_raw_xy(x, y, &fx, &fy) != 0) return -1;
    uint8_t *row = fb_base + (size_t)(fy + fb_yoff) * (size_t)fb_stride;
    if (fb_bpp == 16) {
        *out = ((uint16_t *)row)[fx];
        return 0;
    }
    if (fb_bpp == 32) {
        uint32_t c = ((uint32_t *)row)[fx];
        uint32_t r = (((c >> 16) & 255) >> 3) << 11;
        uint32_t g = (((c >> 8) & 255) >> 2) << 5;
        uint32_t b = (c & 255) >> 3;
        *out = (uint16_t)(r | g | b);
        return 0;
    }
    return -1;
}
static uint16_t blend565(uint16_t dst, uint16_t src, int a) {
    if (a >= 255) return src;
    if (a <= 0) return dst;
    int dr = (dst >> 11) & 31, dg = (dst >> 5) & 63, db = dst & 31;
    int sr = (src >> 11) & 31, sg = (src >> 5) & 63, sb = src & 31;
    int r = (dr * (255 - a) + sr * a) / 255;
    int g = (dg * (255 - a) + sg * a) / 255;
    int b = (db * (255 - a) + sb * a) / 255;
    return (uint16_t)((r << 11) | (g << 5) | b);
}
static void fb_blend_rect(int x, int y, int w, int h, uint32_t color, uint8_t alpha) {
    uint16_t sc = rgb565(color);
    for (int j = 0; j < h; j++) {
        for (int i = 0; i < w; i++) {
            uint16_t d;
            if (fb_read565(x + i, y + j, &d) != 0) continue;
            fb_pixel565(x + i, y + j, blend565(d, sc, alpha));
        }
    }
}
static void fb_blend_pixel(int x, int y, uint32_t color, uint8_t a) {
    if (!fb_base || x < 0 || y < 0 || x >= ui_w || y >= ui_h) return;
    uint16_t d;
    if (fb_read565(x, y, &d) != 0) return;
    fb_pixel565(x, y, blend565(d, rgb565(color), a));
}
static inline int alpha4_at(const uint8_t *row, int x) {
    uint8_t b = row[x >> 1];
    return (x & 1) ? (b & 15) : (b >> 4);
}
static void fb_disc(int cx, int cy, int r, uint32_t color) {
    for (int dy = -r; dy <= r; dy++)
        for (int dx = -r; dx <= r; dx++)
            if (dx * dx + dy * dy <= r * r) fb_pixel(cx + dx, cy + dy, color);
}
static void fb_line(int x0, int y0, int x1, int y1, int thick, uint32_t color) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        fb_rect(x0 - thick / 2, y0 - thick / 2, thick, thick, color);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}
static uint32_t utf8_next(const char **ps) {
    const unsigned char *p = (const unsigned char *)*ps;
    if (!*p) return 0;
    if (*p < 0x80) { *ps += 1; return *p; }
    if ((*p & 0xE0) == 0xC0 && p[1]) {
        uint32_t cp = ((*p & 0x1F) << 6) | (p[1] & 0x3F);
        *ps += 2;
        return cp;
    }
    if ((*p & 0xF0) == 0xE0 && p[1] && p[2]) {
        uint32_t cp = ((*p & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
        *ps += 3;
        return cp;
    }
    if ((*p & 0xF8) == 0xF0 && p[1] && p[2] && p[3]) {
        uint32_t cp = ((*p & 0x07) << 18) | ((p[1] & 0x3F) << 12) |
                      ((p[2] & 0x3F) << 6) | (p[3] & 0x3F);
        *ps += 4;
        return cp;
    }
    *ps += 1;
    return 0;
}
static const CnGlyph *find_cn(uint32_t cp) {
    if (cust_cn) {
        for (int i = 0; i < cust_cn_count; i++)
            if (cust_cn[i].cp == cp) return &cust_cn[i];
        return NULL;
    }
    for (int i = 0; i < CN_FONT_COUNT; i++)
        if (CN_FONT[i].cp == cp) return &CN_FONT[i];
    return NULL;
}
static int cn_width(const char *s, int scale) {
    int n = 0;
    const char *p = s;
    uint32_t cp;
    while ((cp = utf8_next(&p)) != 0) {
        if (find_cn(cp)) n++;
    }
    return n > 0 ? n * (CN_FONT_W + 2) * scale - 2 * scale : 0;
}
static void fb_text_cn(int x, int y, const char *s, int scale, uint32_t color) {
    const char *p = s;
    uint32_t cp;
    while ((cp = utf8_next(&p)) != 0) {
        const CnGlyph *g = find_cn(cp);
        if (g) {
            const uint8_t *px = (const uint8_t *)g->w;
            for (int r = 0; r < CN_FONT_H; r++)
                for (int c = 0; c < CN_FONT_W; c++) {
                    uint8_t a = px[r * CN_FONT_W + c];
                    if (!a) continue;
                    if (scale == 1) fb_blend_pixel(x + c, y + r, color, a);
                    else fb_blend_rect(x + c * scale, y + r * scale, scale, scale, color, a);
                }
        }
        x += (CN_FONT_W + 2) * scale;
    }
}
static void fb_text_cn_center(int y, const char *s, int scale, uint32_t color) {
    int w = cn_width(s, scale);
    int x = (ui_w - w) / 2;
    if (x < 0) x = 0;
    fb_text_cn(x, y, s, scale, color);
}
static int load_font_table(const char *path, uint32_t kind, void **out, int *count) {
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    unsigned char hdr[12];
    if (fread(hdr, 1, 12, f) != 12 || memcmp(hdr, "PNF1", 4) != 0) {
        fclose(f);
        return -1;
    }
    uint32_t k = 0, cnt = 0;
    memcpy(&k, hdr + 4, 4);
    memcpy(&cnt, hdr + 8, 4);
    if (k != kind || cnt < 1 || cnt > 30000) {
        fclose(f);
        return -1;
    }
    if (kind == 1) {
        if (cnt > 2000) {
            fclose(f);
            return -1;
        }
        CnGlyph *g = malloc((size_t)cnt * sizeof(CnGlyph));
        if (!g) {
            fclose(f);
            return -1;
        }
        if (fread(g, sizeof(CnGlyph), cnt, f) != cnt) {
            free(g);
            fclose(f);
            return -1;
        }
        fclose(f);
        *out = g;
        *count = (int)cnt;
        return 0;
    }
    if (kind == 2) {
        CjkGlyph *g = malloc((size_t)cnt * sizeof(CjkGlyph));
        if (!g) {
            fclose(f);
            return -1;
        }
        if (fread(g, sizeof(CjkGlyph), cnt, f) != cnt) {
            free(g);
            fclose(f);
            return -1;
        }
        fclose(f);
        for (uint32_t i = 1; i < cnt; i++)
            if (g[i].cp <= g[i - 1].cp) {
                free(g);
                return -1;
            }
        *out = g;
        *count = (int)cnt;
        return 0;
    }
    fclose(f);
    return -1;
}
static void font_reload_custom(void) {
    if (cust_cn) {
        free(cust_cn);
        cust_cn = NULL;
    }
    cust_cn_count = 0;
    if (cust_cjk) {
        free(cust_cjk);
        cust_cjk = NULL;
    }
    cust_cjk_count = 0;
    if (load_font_table(ROOT "/fonts/cn24.pnf", 1, (void **)&cust_cn, &cust_cn_count) == 0)
        logmsg("custom cn24 font loaded %d", cust_cn_count);
    if (load_font_table(ROOT "/fonts/cjk16.pnf", 2, (void **)&cust_cjk, &cust_cjk_count) == 0)
        logmsg("custom cjk16 font loaded %d", cust_cjk_count);
    dirty = 1;
}
static const CjkGlyph *find_cjk(uint32_t cp) {
    if (cust_cjk) {
        int lo = 0, hi = cust_cjk_count - 1;
        while (lo <= hi) {
            int mid = (lo + hi) / 2;
            if (cust_cjk[mid].cp == cp) return &cust_cjk[mid];
            if (cust_cjk[mid].cp < cp) lo = mid + 1;
            else hi = mid - 1;
        }
        return NULL;
    }
    int lo = 0, hi = CJK_FONT_COUNT - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (CJK_FONT[mid].cp == cp) return &CJK_FONT[mid];
        if (CJK_FONT[mid].cp < cp) lo = mid + 1;
        else hi = mid - 1;
    }
    return NULL;
}
static const LatinGlyph *find_latin(uint32_t cp) {
    if (cp < 0x20 || cp > 0x7E) return NULL;
    return &LATIN_FONT[cp - 0x20];
}
static int fb_text_mixed_width(const char *s) {
    const char *p = s;
    uint32_t cp;
    int w = 0;
    while ((cp = utf8_next(&p)) != 0)
        w += (cp < 0x80) ? LATIN_FONT_W : 17;
    return w;
}
static void fb_text_mixed(int x, int y, const char *s, uint32_t color) {
    const char *p = s;
    uint32_t cp;
    while ((cp = utf8_next(&p)) != 0) {
        if (cp < 0x80) {
            const LatinGlyph *g = find_latin(cp);
            if (g) {
                const uint8_t *px = (const uint8_t *)g->w;
                for (int r = 0; r < LATIN_FONT_H; r++) {
                    const uint8_t *row = px + r * 5;
                    for (int c = 0; c < LATIN_FONT_W; c++) {
                        int a = alpha4_at(row, c);
                        if (a) fb_blend_pixel(x + c, y + r, color, (uint8_t)(a * 17));
                    }
                }
            }
            x += LATIN_FONT_W;
        } else {
            const CjkGlyph *g = find_cjk(cp);
            if (g) {
                const uint8_t *px = (const uint8_t *)g->w;
                for (int r = 0; r < CJK_FONT_H; r++) {
                    const uint8_t *row = px + r * 8;
                    for (int c = 0; c < CJK_FONT_W; c++) {
                        int a = alpha4_at(row, c);
                        if (a) fb_blend_pixel(x + c, y + r, color, (uint8_t)(a * 17));
                    }
                }
            } else {
                fb_blend_rect(x + 2, y + 2, 12, 12, color, 180);
            }
            x += CJK_FONT_W + 1;
        }
    }
}
static const DigGlyph *find_dig(char c) {
    for (int i = 0; i < DIG_FONT_COUNT; i++)
        if (DIG_FONT[i].ch == (uint8_t)c) return &DIG_FONT[i];
    return NULL;
}
static int draw_digits_str(int x, int y, const char *s, int cell_h, uint32_t color) {
    int cell_w = DIG_W * cell_h / DIG_H;
    if (cell_w < 1) cell_w = 1;
    int start = x;
    for (; *s; s++) {
        if (*s == ':') {
            int cx = x + cell_w / 2;
            int r = cell_h / 16;
            if (r < 2) r = 2;
            fb_disc(cx, y + cell_h * 36 / 100, r, color);
            fb_disc(cx, y + cell_h * 64 / 100, r, color);
            x += cell_w;
            continue;
        }
        const DigGlyph *g = find_dig(*s);
        if (!g) {
            x += cell_w;
            continue;
        }
        const uint8_t *px = (const uint8_t *)g->w;
        for (int ry = 0; ry < cell_h; ry++) {
            int sy = ry * DIG_H / cell_h;
            const uint8_t *row = px + sy * (DIG_W / 2);
            for (int rx = 0; rx < cell_w; rx++) {
                int sx = rx * DIG_W / cell_w;
                int a = alpha4_at(row, sx);
                if (a) fb_blend_pixel(x + rx, y + ry, color, (uint8_t)(a * 17));
            }
        }
        x += cell_w;
    }
    return x - start;
}
static void show_msg(const char *msg, int sec) {
    strncpy(ui_msg, msg, sizeof(ui_msg) - 1);
    ui_msg[sizeof(ui_msg) - 1] = 0;
    ui_msg_until = time(NULL) + sec;
    dirty = 1;
}
static void blur_wallpaper_from(const uint16_t *src, uint16_t *dst, int w, int h) {
    int bw = (w + 15) / 16, bh = (h + 15) / 16;
    if (bw < 1) bw = 1;
    if (bh < 1) bh = 1;
    long *sr = calloc((size_t)bw * bh, sizeof(long));
    long *sg = calloc((size_t)bw * bh, sizeof(long));
    long *sb = calloc((size_t)bw * bh, sizeof(long));
    int *cn = calloc((size_t)bw * bh, sizeof(int));
    if (!sr || !sg || !sb || !cn) {
        free(sr);
        free(sg);
        free(sb);
        free(cn);
        memcpy(dst, src, (size_t)w * h * 2);
        return;
    }
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint16_t v = src[y * w + x];
            int r = ((v >> 11) & 31) * 255 / 31;
            int g = ((v >> 5) & 63) * 255 / 63;
            int b = (v & 31) * 255 / 31;
            int bi = (y / 16) * bw + (x / 16);
            sr[bi] += r;
            sg[bi] += g;
            sb[bi] += b;
            cn[bi]++;
        }
    for (int i = 0; i < bw * bh; i++) {
        if (cn[i] > 0) {
            sr[i] /= cn[i];
            sg[i] /= cn[i];
            sb[i] /= cn[i];
        }
    }
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            /* bilinear sample of block averages (block centers at 8+16*i) */
            double fx = ((double)x - 8.0) / 16.0;
            double fy = ((double)y - 8.0) / 16.0;
            int x0 = (int)fx, y0 = (int)fy;
            if (fx < 0) { x0 = 0; fx = 0; }
            if (fy < 0) { y0 = 0; fy = 0; }
            if (x0 > bw - 2) x0 = bw - 2;
            if (y0 > bh - 2) y0 = bh - 2;
            if (x0 < 0) x0 = 0;
            if (y0 < 0) y0 = 0;
            int x1 = x0 + 1 < bw ? x0 + 1 : x0;
            int y1 = y0 + 1 < bh ? y0 + 1 : y0;
            double tx = fx - x0, ty = fy - y0;
            if (tx < 0) tx = 0;
            if (tx > 1) tx = 1;
            if (ty < 0) ty = 0;
            if (ty > 1) ty = 1;
            int i00 = y0 * bw + x0, i10 = y0 * bw + x1;
            int i01 = y1 * bw + x0, i11 = y1 * bw + x1;
            double r = (sr[i00] * (1 - tx) + sr[i10] * tx) * (1 - ty) +
                       (sr[i01] * (1 - tx) + sr[i11] * tx) * ty;
            double g = (sg[i00] * (1 - tx) + sg[i10] * tx) * (1 - ty) +
                       (sg[i01] * (1 - tx) + sg[i11] * tx) * ty;
            double b = (sb[i00] * (1 - tx) + sb[i10] * tx) * (1 - ty) +
                       (sb[i01] * (1 - tx) + sb[i11] * tx) * ty;
            /* frosted glass: soften + slight lift */
            r = r * 0.82 + 46;
            g = g * 0.82 + 46;
            b = b * 0.82 + 50;
            int ri = r > 255 ? 255 : (int)r;
            int gi = g > 255 ? 255 : (int)g;
            int bi2 = b > 255 ? 255 : (int)b;
            dst[y * w + x] = (uint16_t)(((ri & 0xF8) << 8) | ((gi & 0xFC) << 3) | (bi2 >> 3));
        }
    free(sr);
    free(sg);
    free(sb);
    free(cn);
}
static void make_wallpaper_blur(void) {
    if (!wallpaper || ui_w <= 0 || ui_h <= 0) return;
    size_t bytes = (size_t)ui_w * (size_t)ui_h * 2u;
    uint16_t *b = malloc(bytes);
    if (!b) return;
    blur_wallpaper_from(wallpaper, b, ui_w, ui_h);
    FILE *f = fopen(WALLPAPER_BLUR_FILE, "wb");
    if (f) {
        fwrite(b, 1, bytes, f);
        fclose(f);
    }
    if (wallpaper_blur) free(wallpaper_blur);
    wallpaper_blur = b;
}
static void load_wallpaper(void) {
    if (wallpaper) {
        free(wallpaper);
        wallpaper = NULL;
    }
    if (wallpaper_blur) {
        free(wallpaper_blur);
        wallpaper_blur = NULL;
    }
    if (!fb_base || ui_w <= 0 || ui_h <= 0) return;
    size_t want = (size_t)ui_w * (size_t)ui_h * 2u;
    FILE *f = fopen(WALLPAPER_FILE, "rb");
    if (!f) return;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz != (long)want) {
        fclose(f);
        return;
    }
    uint16_t *buf = malloc(want);
    if (!buf) {
        fclose(f);
        return;
    }
    if (fread(buf, 1, want, f) != want) {
        free(buf);
        fclose(f);
        return;
    }
    fclose(f);
    wallpaper = buf;
    f = fopen(WALLPAPER_BLUR_FILE, "rb");
    if (f) {
        fseek(f, 0, SEEK_END);
        long bsz = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (bsz == (long)want) {
            uint16_t *bb = malloc(want);
            if (bb && fread(bb, 1, want, f) == want) wallpaper_blur = bb;
            else if (bb) free(bb);
        }
        fclose(f);
    }
    if (!wallpaper_blur) make_wallpaper_blur();
    logmsg("wallpaper loaded %dx%d", ui_w, ui_h);
}
static void draw_wallpaper(void) {
    if (!wallpaper) return;
    for (int y = 0; y < ui_h; y++)
        for (int x = 0; x < ui_w; x++)
            fb_pixel565(x, y, wallpaper[y * ui_w + x]);
}
static void draw_wallpaper_blur(void) {
    if (!wallpaper_blur) return;
    for (int y = 0; y < ui_h; y++)
        for (int x = 0; x < ui_w; x++)
            fb_pixel565(x, y, wallpaper_blur[y * ui_w + x]);
}
static void draw_gradient_bg(void) {
    for (int y = 0; y < ui_h; y++) {
        int t = y;
        int h = ui_h > 1 ? ui_h - 1 : 1;
        int r = (int)(((C_BG_TOP >> 16) & 255) * (h - t) / h + ((C_BG_BOTTOM >> 16) & 255) * t / h);
        int g = (int)(((C_BG_TOP >> 8) & 255) * (h - t) / h + ((C_BG_BOTTOM >> 8) & 255) * t / h);
        int b = (int)((C_BG_TOP & 255) * (h - t) / h + (C_BG_BOTTOM & 255) * t / h);
        fb_rect(0, y, ui_w, 1, (uint32_t)((r << 16) | (g << 8) | b));
    }
}
static void ocl_read_active(const char *target, char *out, size_t capn) {
    out[0] = 0;
    char p[PATH_MAX];
    snprintf(p, sizeof p, ROOT "/ocl/active_%s", target);
    FILE *f = fopen(p, "r");
    if (!f) return;
    if (fgets(out, (int)capn, f)) out[strcspn(out, "\r\n")] = 0;
    fclose(f);
}
static int ocl_overlay_flag(const char *target, int def) {
    char rel[160];
    ocl_read_active(target, rel, sizeof rel);
    if (!rel[0]) return def;
    char mp[PATH_MAX];
    snprintf(mp, sizeof mp, ROOT "/ocl/%s/manifest.json", rel);
    FILE *f = fopen(mp, "rb");
    if (!f) return def;
    char buf[4096];
    size_t n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = 0;
    const char *o = strstr(buf, "\"overlay\"");
    if (!o) return def;
    return strstr(o, "true") != NULL ? 1 : 0;
}
static uint16_t *ocl_load_img(const char *target) {
    char rel[160];
    ocl_read_active(target, rel, sizeof rel);
    if (!rel[0]) return NULL;
    char path[PATH_MAX];
    snprintf(path, sizeof path, ROOT "/ocl/%s/face.rgb565", rel);
    size_t want = (size_t)ui_w * (size_t)ui_h * 2u;
    if (ui_w <= 0 || ui_h <= 0) return NULL;
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    uint16_t *buf = malloc(want);
    if (!buf) {
        fclose(f);
        return NULL;
    }
    if (fread(buf, 1, want, f) != want) {
        free(buf);
        fclose(f);
        return NULL;
    }
    fclose(f);
    return buf;
}
static int ocl_entry_ok(const char *e) {
    if (!e || !e[0]) return 0;
    for (const char *p = e; *p; p++)
        if (!isalnum((unsigned char)*p) && *p != '.' && *p != '_' && *p != '-' && *p != '/')
            return 0;
    if (strstr(e, "..")) return 0;
    return 1;
}
static int ocl_render_html(int target) {
    const char *rel = target ? ocl_lock_rel : ocl_clock_rel;
    const char *entry = target ? ocl_lock_entry : ocl_clock_entry;
    if (!rel[0]) return 0;
    char b[32];
    if (battery_pct < 0) snprintf(b, sizeof b, "--");
    else snprintf(b, sizeof b, "%d%%", battery_pct);
    setenv("PENOS_BATTERY", b, 1);
    setenv("PENOS_CHARGING", charging ? "充电" : "", 1);
    snprintf(b, sizeof b, "%dC", cpu_temp_c);
    setenv("PENOS_TEMP", b, 1);
    setenv("PENOS_WEATHER", weather_cn[0] ? weather_cn : "--", 1);
    setenv("PENOS_CUSTOM", home_custom, 1);
    snprintf(b, sizeof b, "#%06X", (unsigned)clock_color);
    setenv("PENOS_CLOCK_COLOR", b, 1);
    char cmd[PATH_MAX * 2];
    snprintf(cmd, sizeof cmd,
             "timeout 1 " ROOT "/oclrender '" ROOT "/ocl/%s' '%s' /tmp/pen_ocl_frame.rgb565 >/dev/null 2>&1",
             rel, entry);
    int rc = system(cmd);
    if (rc != 0) return 0;
    size_t want = (size_t)ui_w * (size_t)ui_h * 2u;
    if (ui_w <= 0 || ui_h <= 0) return 0;
    FILE *f = fopen("/tmp/pen_ocl_frame.rgb565", "rb");
    if (!f) return 0;
    uint16_t *buf = malloc(want);
    if (!buf) {
        fclose(f);
        return 0;
    }
    if (fread(buf, 1, want, f) != want) {
        free(buf);
        fclose(f);
        return 0;
    }
    fclose(f);
    if (target) {
        if (ocl_lock_img) free(ocl_lock_img);
        ocl_lock_img = buf;
    } else {
        if (ocl_clock_img) free(ocl_clock_img);
        ocl_clock_img = buf;
    }
    return 1;
}
static void ocl_tick(void) {
    static long last = 0;
    long t = now_ms();
    if (last != 0 && t - last < 900 && t >= last) return;
    last = t;
    int changed = 0;
    if (!screen_off && ui_view == 0 && ocl_clock_html && ocl_clock_live)
        changed |= ocl_render_html(0);
    if (!screen_off && locked && ocl_lock_html)
        changed |= ocl_render_html(1);
    if (changed) dirty = 1;
}
static void ocl_load_active(void) {
    if (ocl_clock_img) {
        free(ocl_clock_img);
        ocl_clock_img = NULL;
    }
    if (ocl_lock_img) {
        free(ocl_lock_img);
        ocl_lock_img = NULL;
    }
    ocl_read_active("clock", ocl_clock_rel, sizeof ocl_clock_rel);
    ocl_read_active("lock", ocl_lock_rel, sizeof ocl_lock_rel);
    ocl_clock_html = 0;
    ocl_lock_html = 0;
    ocl_clock_live = 1;
    ocl_clock_overlay = 1;
    snprintf(ocl_clock_entry, sizeof ocl_clock_entry, "index.html");
    snprintf(ocl_lock_entry, sizeof ocl_lock_entry, "index.html");
    for (int t = 0; t < 2; t++) {
        char *rel = t ? ocl_lock_rel : ocl_clock_rel;
        if (!rel[0]) continue;
        char mp[PATH_MAX];
        snprintf(mp, sizeof mp, ROOT "/ocl/%s/manifest.json", rel);
        FILE *f = fopen(mp, "rb");
        if (!f) continue;
        char mb[4096];
        size_t mn = fread(mb, 1, sizeof mb - 1, f);
        fclose(f);
        mb[mn] = 0;
        char eng[16] = "", ent[128] = "";
        store_json_str(mb, mn, "engine", eng, sizeof eng);
        store_json_str(mb, mn, "entry", ent, sizeof ent);
        if (!ocl_entry_ok(ent)) snprintf(ent, sizeof ent, "index.html");
        int live = 1;
        const char *lv = strstr(mb, "\"live\"");
        if (lv && strstr(lv, "false")) live = 0;
        const char *ov = strstr(mb, "\"overlay\"");
        int overlay = 1;
        if (ov && strstr(ov, "false")) overlay = 0;
        if (!strcmp(eng, "html")) {
            if (t == 0) {
                ocl_clock_html = 1;
                ocl_clock_live = live;
                ocl_clock_overlay = overlay;
                snprintf(ocl_clock_entry, sizeof ocl_clock_entry, "%s", ent);
            } else {
                ocl_lock_html = 1;
                snprintf(ocl_lock_entry, sizeof ocl_lock_entry, "%s", ent);
            }
        }
    }
    ocl_clock_img = ocl_load_img("clock");
    ocl_lock_img = ocl_load_img("lock");
    if (ocl_clock_html) ocl_render_html(0);
    if (ocl_lock_html) ocl_render_html(1);
    dirty = 1;
}
static void draw_ocl_image(const uint16_t *img) {
    if (!img) return;
    for (int y = 0; y < ui_h; y++)
        for (int x = 0; x < ui_w; x++)
            fb_pixel565(x, y, img[y * ui_w + x]);
}
static void draw_background(void) {
    if (wallpaper_blur) {
        draw_wallpaper_blur();
        fb_blend_rect(0, 0, ui_w, ui_h, 0xFFFFFF, 22);
    } else if (wallpaper) {
        draw_wallpaper();
        fb_blend_rect(0, 0, ui_w, ui_h, 0x9CCFF0, 32);
    } else {
        draw_gradient_bg();
    }
}
static void draw_page_dots(int y, int active) {
    int x0 = ui_w - 36;
    int x1 = ui_w - 20;
    fb_disc(x0, y, 4, active == 0 ? C_TEXT : 0x9CC0DB);
    fb_disc(x1, y, 4, active == 1 ? C_TEXT : 0x9CC0DB);
}
static void draw_page_dots_n(int y, int count, int active) {
    if (count < 2) return;
    int maxd = 8;
    if (count > maxd) count = maxd;
    int spacing = 14;
    int x0 = (ui_w - (count - 1) * spacing) / 2;
    for (int i = 0; i < count; i++) {
        int x = x0 + i * spacing;
        fb_disc(x, y, i == active ? 4 : 3, i == active ? C_TEXT : 0x9CC0DB);
    }
}
static void draw_shadow_rect(int x, int y, int w, int h) {
    fb_blend_rect(x + 3, y + 3, w, h, 0x0A2A40, 45);
}
static int isqrt_i(int v) {
    int x = 0;
    while ((x + 1) * (x + 1) <= v) x++;
    return x;
}
static int round_inset(int r, int i, int h) {
    if (i < 0) return 0;
    if (i < r) {
        int d = r - i;
        int rem = r * r - d * d;
        if (rem < 0) rem = 0;
        return r - isqrt_i(rem);
    }
    if (i >= h - r) {
        int d = i - (h - r) + 1;
        int rem = r * r - d * d;
        if (rem < 0) rem = 0;
        return r - isqrt_i(rem);
    }
    return 0;
}
static void fb_round_rect(int x, int y, int w, int h, int r, uint32_t color) {
    if (w <= 0 || h <= 0) return;
    if (r > h / 2) r = h / 2;
    if (r > w / 2) r = w / 2;
    if (r <= 0) {
        fb_rect(x, y, w, h, color);
        return;
    }
    for (int i = 0; i < h; i++) {
        int ins = round_inset(r, i, h);
        fb_rect(x + ins, y + i, w - 2 * ins, 1, color);
    }
}
static void fb_blend_round_rect(int x, int y, int w, int h, int r, uint32_t color,
                                uint8_t alpha) {
    if (w <= 0 || h <= 0) return;
    if (r > h / 2) r = h / 2;
    if (r > w / 2) r = w / 2;
    if (r <= 0) {
        fb_blend_rect(x, y, w, h, color, alpha);
        return;
    }
    for (int i = 0; i < h; i++) {
        int ins = round_inset(r, i, h);
        fb_blend_rect(x + ins, y + i, w - 2 * ins, 1, color, alpha);
    }
}
static void draw_card(int x, int y, int w, int h, uint32_t fill, uint8_t alpha) {
    int r = 16;
    if (r > h / 2) r = h / 2;
    if (r > w / 2) r = w / 2;
    fb_blend_round_rect(x, y, w, h, r < 0 ? 0 : r, fill, alpha);
}
static void icon_dict(int x, int y, uint32_t c, uint32_t bg) {
    fb_disc(x + 10, y + 10, 8, c);
    fb_disc(x + 10, y + 10, 5, bg);
    fb_line(x + 15, y + 15, x + 22, y + 22, 3, c);
}
static void icon_music(int x, int y, uint32_t c) {
    fb_disc(x + 7, y + 18, 4, c);
    fb_disc(x + 18, y + 16, 4, c);
    fb_rect(x + 9, y + 6, 2, 12, c);
    fb_rect(x + 20, y + 4, 2, 12, c);
    fb_rect(x + 9, y + 4, 13, 3, c);
}
static void icon_folder(int x, int y, uint32_t c, uint32_t bg) {
    fb_rect(x + 3, y + 5, 8, 4, c);
    fb_rect(x + 3, y + 8, 18, 12, c);
    fb_rect(x + 5, y + 10, 14, 2, bg);
    fb_rect(x + 5, y + 14, 10, 2, bg);
}
static void icon_gear(int x, int y, uint32_t c, uint32_t bg) {
    fb_disc(x + 12, y + 12, 10, c);
    fb_rect(x + 10, y, 4, 24, c);
    fb_rect(x, y + 10, 24, 4, c);
    fb_disc(x + 12, y + 12, 4, bg);
}
static void icon_factory(int x, int y, uint32_t c) {
    fb_rect(x + 2, y + 16, 20, 6, c);
    fb_rect(x + 3, y + 10, 18, 6, c);
    fb_rect(x + 5, y + 4, 3, 8, c);
    fb_rect(x + 15, y + 2, 3, 10, c);
}
static void icon_power(int x, int y, uint32_t c, uint32_t bg) {
    fb_disc(x + 12, y + 13, 9, c);
    fb_disc(x + 12, y + 13, 6, bg);
    fb_rect(x + 9, y + 2, 6, 8, bg);
    fb_rect(x + 11, y + 3, 2, 10, c);
}
static void icon_camera(int x, int y, uint32_t c, uint32_t bg) {
    fb_rect(x + 2, y + 7, 20, 14, c);
    fb_rect(x + 7, y + 4, 8, 4, c);
    fb_disc(x + 12, y + 14, 5, bg);
    fb_disc(x + 12, y + 14, 3, c);
    fb_rect(x + 18, y + 9, 2, 2, bg);
}
static void icon_wifi(int x, int y, uint32_t c) {
    fb_line(x + 4, y + 10, x + 12, y + 4, 2, c);
    fb_line(x + 12, y + 4, x + 20, y + 10, 2, c);
    fb_line(x + 7, y + 15, x + 12, y + 11, 2, c);
    fb_line(x + 12, y + 11, x + 17, y + 15, 2, c);
    fb_disc(x + 12, y + 19, 2, c);
}
static void icon_more(int x, int y, uint32_t c) {
    fb_disc(x + 5, y + 12, 2, c);
    fb_disc(x + 12, y + 12, 2, c);
    fb_disc(x + 19, y + 12, 2, c);
}
static void icon_store(int x, int y, uint32_t c, uint32_t bg) {
    fb_rect(x + 4, y + 9, 16, 13, c);
    fb_rect(x + 6, y + 11, 12, 2, bg);
    fb_rect(x + 7, y + 3, 2, 7, c);
    fb_rect(x + 15, y + 3, 2, 7, c);
    fb_rect(x + 9, y + 2, 6, 2, c);
    fb_disc(x + 8, y + 15, 1, bg);
    fb_disc(x + 16, y + 15, 1, bg);
}
static void icon_timer(int x, int y, uint32_t c, uint32_t bg) {
    fb_disc(x + 12, y + 13, 10, c);
    fb_disc(x + 12, y + 13, 7, bg);
    fb_rect(x + 10, y + 0, 4, 3, c);
    fb_rect(x + 7, y + 3, 10, 2, c);
    fb_rect(x + 11, y + 7, 2, 7, c);
    fb_rect(x + 12, y + 12, 5, 2, c);
}
static void icon_cloud(int x, int y, uint32_t c, uint32_t bg) {
    fb_disc(x + 8, y + 12, 6, c);
    fb_disc(x + 15, y + 10, 7, c);
    fb_disc(x + 20, y + 14, 5, c);
    fb_rect(x + 4, y + 14, 20, 7, c);
    fb_rect(x + 8, y + 16, 11, 2, bg);
}
static void icon_book(int x, int y, uint32_t c, uint32_t bg) {
    fb_rect(x + 4, y + 3, 16, 19, c);
    fb_rect(x + 6, y + 5, 12, 15, bg);
    fb_rect(x + 8, y + 7, 8, 2, c);
    fb_rect(x + 8, y + 11, 8, 2, c);
    fb_rect(x + 8, y + 15, 6, 2, c);
}
static void icon_calendar(int x, int y, uint32_t c, uint32_t bg) {
    fb_rect(x + 3, y + 5, 18, 16, c);
    fb_rect(x + 5, y + 7, 14, 12, bg);
    fb_rect(x + 5, y + 7, 14, 3, c);
    fb_rect(x + 7, y + 2, 3, 4, c);
    fb_rect(x + 14, y + 2, 3, 4, c);
    fb_rect(x + 8, y + 12, 2, 2, c);
    fb_rect(x + 13, y + 12, 2, 2, c);
}
static void icon_flashlight(int x, int y, uint32_t c, uint32_t bg) {
    fb_rect(x + 8, y + 8, 8, 14, c);
    fb_rect(x + 10, y + 4, 4, 5, c);
    fb_rect(x + 6, y + 8, 12, 3, c);
    fb_rect(x + 2, y + 3, 3, 2, c);
    fb_rect(x + 19, y + 3, 3, 2, c);
    fb_rect(x + 20, y + 9, 3, 2, c);
    fb_rect(x + 10, y + 20, 4, 2, bg);
}
static void icon_game(int x, int y, uint32_t c, uint32_t bg) {
    fb_rect(x + 3, y + 8, 18, 10, c);
    fb_disc(x + 7, y + 7, 4, c);
    fb_disc(x + 17, y + 7, 4, c);
    fb_rect(x + 6, y + 12, 2, 2, bg);
    fb_rect(x + 16, y + 12, 2, 2, bg);
}
static void draw_tile_icon(int ix, int iy, int icon, uint32_t c, uint32_t bg) {
    switch (icon) {
    case 0: icon_dict(ix, iy, c, bg); break;
    case 1: icon_music(ix, iy, c); break;
    case 2: icon_folder(ix, iy, c, bg); break;
    case 3: icon_gear(ix, iy, c, bg); break;
    case 4: icon_factory(ix, iy, c); break;
    case 5: icon_power(ix, iy, c, bg); break;
    case 6: icon_camera(ix, iy, c, bg); break;
    case 7: icon_wifi(ix, iy, c); break;
    case 8: icon_game(ix, iy, c, bg); break;
    case 9: icon_more(ix, iy, c); break;
    case 13:
        fb_rect(ix + 10, iy + 2, 4, 20, c);
        fb_rect(ix + 2, iy + 10, 20, 4, c);
        fb_disc(ix + 12, iy + 12, 3, bg);
        break;
    case 14: icon_store(ix, iy, c, bg); break;
    case 15: icon_timer(ix, iy, c, bg); break;
    case 16: icon_cloud(ix, iy, c, bg); break;
    case 17: icon_book(ix, iy, c, bg); break;
    case 18: icon_calendar(ix, iy, c, bg); break;
    case 19: icon_flashlight(ix, iy, c, bg); break;
    case 20:
        fb_rect(ix + 2, iy + 4, 20, 16, c);
        fb_rect(ix + 4, iy + 6, 16, 12, bg);
        fb_text(ix + 6, iy + 8, ">", 1, c);
        fb_rect(ix + 11, iy + 14, 6, 2, c);
        break;
    case 21:
        fb_rect(ix + 4, iy + 5, 3, 3, c);
        fb_rect(ix + 9, iy + 6, 11, 2, c);
        fb_rect(ix + 4, iy + 11, 3, 3, c);
        fb_rect(ix + 9, iy + 12, 11, 2, c);
        fb_rect(ix + 4, iy + 17, 3, 3, c);
        fb_rect(ix + 9, iy + 18, 11, 2, c);
        break;
    case 22:
        fb_rect(ix + 3, iy + 8, 18, 2, c);
        fb_rect(ix + 6, iy + 12, 12, 2, c);
        fb_rect(ix + 9, iy + 16, 6, 2, c);
        fb_disc(ix + 12, iy + 20, 2, c);
        break;
    case 23:
        fb_rect(ix + 5, iy + 11, 14, 10, c);
        fb_rect(ix + 8, iy + 5, 2, 7, c);
        fb_rect(ix + 14, iy + 5, 2, 7, c);
        fb_rect(ix + 8, iy + 4, 8, 2, c);
        fb_rect(ix + 11, iy + 14, 2, 4, bg);
        break;
    case 24:
        fb_disc(ix + 12, iy + 12, 8, c);
        fb_disc(ix + 16, iy + 9, 7, bg);
        break;
    case 25:
        fb_rect(ix + 3, iy + 5, 18, 14, c);
        fb_rect(ix + 5, iy + 7, 14, 10, bg);
        fb_rect(ix + 7, iy + 13, 6, 3, c);
        fb_disc(ix + 16, iy + 10, 2, c);
        fb_rect(ix + 9, iy + 3, 6, 2, c);
        break;
    }
}
static void draw_tile(int x, int y, int w, int h, int icon, const char *label) {
    draw_shadow_rect(x, y, w, h);
    fb_blend_rect(x, y, w, h, C_CARD, 255);
    fb_blend_rect(x, y, w, 1, C_CARD_BORDER, 255);
    fb_blend_rect(x, y + h - 1, w, 1, C_CARD_BORDER, 255);
    fb_blend_rect(x, y, 1, h, C_CARD_BORDER, 255);
    fb_blend_rect(x + w - 1, y, 1, h, C_CARD_BORDER, 255);
    int ix = x + (w - 24) / 2;
    int iy = y + 5;
    draw_tile_icon(ix, iy, icon, C_TEXT, C_CARD);
    int lw = cn_width(label, 1);
    fb_text_cn(x + (w - lw) / 2, y + 31, label, 1, C_TEXT);
}
static void app_icon_path(const char *id, char *out, size_t n) {
    char ver[64] = "";
    char cp[PATH_MAX];
    snprintf(cp, sizeof cp, ROOT "/apps/%s/current", id);
    FILE *f = fopen(cp, "r");
    if (f) {
        if (fgets(ver, sizeof ver, f)) {
            char *p = ver;
            while (*p == '\n' || *p == '\r' || *p == ' ' || *p == '\t') p++;
            char *e = p + strlen(p);
            while (e > p && (e[-1] == '\n' || e[-1] == '\r' || e[-1] == ' ' || e[-1] == '\t'))
                *--e = 0;
            memmove(ver, p, strlen(p) + 1);
        }
        fclose(f);
    }
    if (!ver[0]) strncpy(ver, "1.0.2", sizeof ver - 1);
    snprintf(out, n, ROOT "/apps/%s/%s/icon.rgb", id, ver);
}
static void draw_app_tile(int x, int y, int w, int h, const char *id,
                          int fallback_icon, const char *label) {
    draw_tile(x, y, w, h, fallback_icon, label);
    char p[PATH_MAX];
    app_icon_path(id, p, sizeof p);
    int fd = open(p, O_RDONLY);
    if (fd < 0) return;
    uint16_t icon[96 * 96];
    ssize_t n = read(fd, icon, sizeof icon);
    close(fd);
    if (n < (ssize_t)sizeof icon) return;
    int ix = x + (w - 24) / 2, iy = y + 5;
    for (int yy = 0; yy < 24; yy++) {
        for (int xx = 0; xx < 24; xx++) {
            uint16_t v = icon[(yy * 4) * 96 + (xx * 4)];
            uint32_t rgb = ((uint32_t)((v >> 11) & 0x1F) << 19) |
                           ((uint32_t)((v >> 5) & 0x3F) << 10) |
                           ((uint32_t)(v & 0x1F) << 3);
            fb_rect(ix + xx, iy + yy, 1, 1, rgb);
        }
    }
}
static void draw_bolt(int x, int y, uint32_t color) {
    fb_line(x + 10, y + 1, x + 4, y + 8, 2, color);
    fb_line(x + 4, y + 8, x + 11, y + 8, 2, color);
    fb_line(x + 11, y + 8, x + 5, y + 16, 2, color);
}
static void draw_clock_page(void) {
    char tb[16], db[64];
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    snprintf(tb, sizeof tb, "%02d%02d", tm.tm_hour, tm.tm_min);
    static const char *wd[7] = {"周日", "周一", "周二", "周三", "周四", "周五", "周六"};
    snprintf(db, sizeof db, "%04d-%02d-%02d %s", tm.tm_year + 1900, tm.tm_mon + 1,
             tm.tm_mday, wd[tm.tm_wday]);
    if (ocl_clock_img) {
        draw_ocl_image(ocl_clock_img);
        if (!ocl_clock_overlay) return;
    } else {
        draw_background();
    }
    {
        int dw = (int)strlen(tb) * (DIG_W * 92 / DIG_H);
        draw_digits_str(204 - dw / 2, 16, tb, 92, clock_color);
    }
    {
        int dw = fb_text_mixed_width(db);
        fb_text_mixed(204 - dw / 2, 124, db, C_TEXT);
    }
    char bstr[16];
    if (battery_pct < 0) snprintf(bstr, sizeof bstr, "--");
    else snprintf(bstr, sizeof bstr, "%d%%", battery_pct);
    char l1[64];
    snprintf(l1, sizeof l1, "电量 %s%s", bstr, charging ? " 充电" : "");
    if (charging) {
        draw_bolt(412, 17, (time(NULL) & 1) ? 0xF2B33D : 0xFFD54F);
        draw_mixed_clip(430, 16, l1, 122, C_TEXT);
    } else {
        draw_mixed_clip(412, 16, l1, 140, C_TEXT);
    }
    char l2[32];
    snprintf(l2, sizeof l2, "温度 %dC", cpu_temp_c);
    fb_text_mixed(412, 42, l2, C_TEXT);
    char l3[80];
    snprintf(l3, sizeof l3, "天气 %s", weather_cn[0] ? weather_cn : "--");
    draw_mixed_clip(412, 68, l3, 140, C_TEXT);
    {
        char ipbuf[64];
        if (get_ip(ipbuf, sizeof ipbuf) != 0)
            fb_text_mixed(412, 86, "WiFi 未连接", 0xB3261E);
    }
    fb_text_mixed(412, 104, "自定义", C_MUTED);
    draw_ai_wrapped(412, 122, home_custom[0] ? home_custom : "在网页设置", 140, 2, C_TEXT);
}
static void draw_apps_page(void) {
    draw_background();
    draw_launcher();
}
static int apps_total(void) { return app_count + APPS_FIXED; }
static int apps_page_count(void) {
    int n = (apps_total() + APPS_PER_PAGE - 1) / APPS_PER_PAGE;
    return n < 1 ? 1 : n;
}
static uint32_t apps2_tint(int slot) {
    static const uint32_t tints[6] = {0xEADDFF, 0xD7E2FF, 0xFFD8E2,
                                      0xFFE1C8, 0xD7E8C7, 0xC9E7E4};
    return tints[slot % 6];
}
typedef struct { uint8_t icon; const char *label; int action; } LinkItem;
static const LinkItem LINKS[] = {
    {0, "查词", 0}, {1, "音乐", 1}, {6, "原厂", 4}, {2, "文件", 2},
    {3, "设置", 3}, {14, "商店", 9}, {8, "游戏", 7}, {5, "重启", 5},
    {13, "AI", 13}, {15, "番茄钟", 15}, {16, "网易云", 16}, {17, "阅读", 17},
    {18, "课程表", 18}, {19, "手电筒", 19}, {20, "终端", 26}, {21, "管理", 27},
};
#define LINKS_COUNT ((int)(sizeof(LINKS) / sizeof(LINKS[0])))
static int launcher_app_index(int k) {
    int c = 0;
    for (int i = 0; i < app_count; i++) {
        if (!strcmp(app_list[i].id, "dict")) continue;
        if (c == k) return i;
        c++;
    }
    return -1;
}
static int launcher_app_count(void) {
    int c = 0;
    for (int i = 0; i < app_count; i++)
        if (strcmp(app_list[i].id, "dict")) c++;
    return c;
}
static int launcher_total(void) { return LINKS_COUNT + launcher_app_count(); }
static void launcher_do_action(int action) {
    switch (action) {
    case 0: launch_dict(-1); break;
    case 1: music_reload(); ui_view = 4; dirty = 1; break;
    case 2: file_page_open(); break;
    case 3: ui_view = 2; dirty = 1; break;
    case 4: open_original(); break;
    case 5: confirm_action = 2; dirty = 1; break;
    case 7: ui_view = 7; dirty = 1; break;
    case 9: store_page_open(); break;
    case 13: ui_view = 13; dirty = 1; break;
    case 15: ui_view = 15; dirty = 1; break;
    case 16: ne_page_open(); break;
    case 17: book_page_open(); break;
    case 18: sched_build_today(); ui_view = 19; dirty = 1; break;
    case 19: flash_toggle(); break;
    case 26: ui_view = 26; dirty = 1; break;
    case 27:
        am_tab = 0;
        am_page = 0;
        app_list_scan();
        am_open_packages();
        ui_view = 27;
        dirty = 1;
        break;
    }
}
static void draw_launcher(void) {
    int total = launcher_total();
    int pages = (total + 7) / 8;
    if (pages < 1) pages = 1;
    if (apps_scroll >= pages) apps_scroll = pages - 1;
    if (apps_scroll < 0) apps_scroll = 0;
    draw_background();
    fb_blend_rect(0, 0, ui_w, 28, 0xFFFFFF, 170);
    fb_text_cn(12, 2, "应用", 1, C_TEXT);
    char pg[24];
    snprintf(pg, sizeof pg, "%d/%d", apps_scroll + 1, pages);
    fb_blend_rect(336, 4, 64, 20, C_MD3_SURFACE_LOW, 225);
    fb_text(348, 8, pg, 2, C_TEXT);
    for (int k = 0; k < 8; k++) {
        int idx = apps_scroll * 8 + k;
        if (idx >= total) break;
        int col = k % 4, row = k / 4;
        int x = 8 + col * 138, y = 34 + row * 64;
        draw_card(x, y, 130, 58, C_WHITE, 235);
        int icon = 2;
        const char *label = "";
        const char *appid = NULL;
        if (idx < LINKS_COUNT) {
            icon = LINKS[idx].icon;
            label = LINKS[idx].label;
        } else {
            int ai = launcher_app_index(idx - LINKS_COUNT);
            if (ai < 0) continue;
            label = app_list[ai].name;
            appid = app_list[ai].id;
        }
        int ix = x + (130 - 24) / 2, iy = y + 5;
        int drew = 0;
        if (appid) {
            char p[PATH_MAX];
            app_icon_path(appid, p, sizeof p);
            int fd = open(p, O_RDONLY);
            if (fd >= 0) {
                uint16_t iconbuf[96 * 96];
                ssize_t n = read(fd, iconbuf, sizeof iconbuf);
                close(fd);
                if (n == (ssize_t)sizeof iconbuf) {
                    for (int yy = 0; yy < 24; yy++)
                        for (int xx = 0; xx < 24; xx++) {
                            uint16_t v = iconbuf[(yy * 4) * 96 + (xx * 4)];
                            uint32_t rgb = ((uint32_t)((v >> 11) & 0x1F) << 19) |
                                           ((uint32_t)((v >> 5) & 0x3F) << 10) |
                                           ((uint32_t)(v & 0x1F) << 3);
                            fb_rect(ix + xx, iy + yy, 1, 1, rgb);
                        }
                    drew = 1;
                }
            }
        }
        if (!drew) draw_tile_icon(ix, iy, icon, C_TEXT, C_WHITE);
        char buf[128];
        int bl = 0, tw = 0;
        const char *sp = label;
        while (*sp) {
            const char *st = sp;
            uint32_t cp = utf8_next(&sp);
            int nb = (int)(sp - st);
            int cw = (cp < 0x80) ? LATIN_FONT_W : 17;
            if (tw + cw > 118) break;
            if (bl + nb >= (int)sizeof buf - 1) break;
            memcpy(buf + bl, st, (size_t)nb);
            bl += nb;
            tw += cw;
        }
        buf[bl] = 0;
        fb_text_mixed(x + (130 - tw) / 2, y + 33, buf, C_TEXT);
    }
}
static void apps2_dynamic_tile(int x, int y, int slot, const char *id, const char *label) {
    (void)slot;
    int cx = x + 50;
    fb_blend_round_rect(x + 22, y, 56, 56, 18, 0xF5F5F5, 228);
    char p[PATH_MAX];
    app_icon_path(id, p, sizeof p);
    int fd = open(p, O_RDONLY);
    int drew = 0;
    if (fd >= 0) {
        uint16_t icon[96 * 96];
        ssize_t n = read(fd, icon, sizeof icon);
        close(fd);
        if (n == (ssize_t)sizeof icon) {
            for (int yy = 0; yy < 40; yy++)
                for (int xx = 0; xx < 40; xx++) {
                    int sx = xx * 96 / 40, sy = yy * 96 / 40;
                    uint16_t v = icon[sy * 96 + sx];
                    uint32_t rgb = ((uint32_t)((v >> 11) & 0x1F) << 19) |
                                   ((uint32_t)((v >> 5) & 0x3F) << 10) |
                                   ((uint32_t)(v & 0x1F) << 3);
                    fb_rect(x + 30 + xx, y + 8 + yy, 1, 1, rgb);
                }
            drew = 1;
        }
    }
    if (!drew) draw_tile_icon(cx - 12, y + 16, 2, 0x1D1B20, 0xF5F5F5);
    char buf[128];
    int bl = 0, tw = 0;
    const char *sp = label;
    while (*sp) {
        const char *st = sp;
        uint32_t cp = utf8_next(&sp);
        int nb = (int)(sp - st);
        int cw = (cp < 0x80) ? LATIN_FONT_W : 17;
        if (tw + cw > 92) break;
        if (bl + nb >= (int)sizeof buf - 1) break;
        memcpy(buf + bl, st, (size_t)nb);
        bl += nb;
        tw += cw;
    }
    buf[bl] = 0;
    fb_text_mixed(cx - tw / 2, y + 62, buf, 0x2C2C2C);
}
static void apps2_fixed_tile(int x, int y, int fi, int slot) {
    static const int icons[10] = {8, 5, 13, 15, 16, 17, 18, 19, 20, 21};
    static const char *labels[10] = {"游戏", "重启", "AI", "番茄钟", "网易云", "阅读", "课程表", "手电筒", "终端", "管理"};
    if (fi < 0 || fi >= 10) return;
    (void)slot;
    int cx = x + 50;
    fb_blend_round_rect(x + 22, y, 56, 56, 18, 0xF5F5F5, 228);
    draw_tile_icon(cx - 12, y + 16, icons[fi], 0x1D1B20, 0xF5F5F5);
    int lw = fb_text_mixed_width(labels[fi]);
    fb_text_mixed(cx - lw / 2, y + 62, labels[fi], 0x2C2C2C);
}
static void draw_apps2_page(void) {
    draw_background();
    draw_launcher();
}
static void draw_button_cn(int x, int y, int w, int h, const char *label, uint32_t fill);
static void draw_ai_wrapped(int x, int y, const char *text, int maxw,
                            int maxlines, uint32_t color) {
    if (!text || !*text) return;
    char line[600];
    int blen = 0, lw = 0, lines = 0;
    const char *p = text;
    while (*p && lines < maxlines) {
        const char *st = p;
        uint32_t cp = utf8_next(&p);
        int nb = (int)(p - st);
        if (cp == '\n') {
            line[blen] = 0;
            if (blen > 0) {
                fb_text_mixed(x, y + lines * 18, line, color);
                lines++;
            }
            blen = 0;
            lw = 0;
            continue;
        }
        int cw = (cp < 0x80) ? 12 : 17;
        if (blen > 0 && lw + cw > maxw) {
            line[blen] = 0;
            fb_text_mixed(x, y + lines * 18, line, color);
            lines++;
            blen = 0;
            lw = 0;
            if (lines >= maxlines) break;
        }
        if (blen + nb < (int)sizeof line - 1) {
            memcpy(line + blen, st, (size_t)nb);
            blen += nb;
            lw += cw;
        }
    }
    if (blen > 0 && lines < maxlines) {
        line[blen] = 0;
        fb_text_mixed(x, y + lines * 18, line, color);
    }
}
static void draw_ai_page(void) {
    draw_background();
    fb_blend_rect(0, 0, ui_w, 28, C_WHITE, 220);
    fb_rect(0, 27, ui_w, 1, C_CARD_BORDER);
    fb_blend_rect(6, 2, 64, 24, C_ACCENT2, 255);
    fb_text_cn(12, 2, "返回", 1, C_TEXT);
    fb_text(84, 8, "DeepSeek", 2, C_TEXT);
    draw_card(10, 30, 540, 32, C_WHITE, 210);
    fb_text_cn(16, 34, "问题", 1, C_TEXT);
    draw_ai_wrapped(80, 38, ai_prompt[0] ? ai_prompt : "点此输入问题",
                    455, 1, ai_prompt[0] ? C_TEXT : C_MUTED);
    const char *ans = ai_loading ? "正在思考..."
                      : ai_answer[0] ? ai_answer
                      : (ai_status[0] ? ai_status : "在网页设置中填写 API Key，然后点输入提问");
    draw_ai_wrapped(14, 66, ans, 530, 3, ai_loading ? C_MUTED : C_TEXT);
    draw_button_cn(10, 132, 120, 28, "输入", C_ACCENT2);
    draw_button_cn(140, 132, 120, 28, "发送", C_ACCENT);
    draw_button_cn(270, 132, 120, 28, "清空", C_ACCENT2);
}
/* ---------- store / pomodoro UI ---------- */
static int store_installed_ver(const char *id, char *out, size_t n) {
    char cp[PATH_MAX];
    snprintf(cp, sizeof cp, ROOT "/apps/%s/current", id);
    out[0] = 0;
    FILE *f = fopen(cp, "r");
    if (!f) return -1;
    if (!fgets(out, (int)n, f)) out[0] = 0;
    fclose(f);
    char *p = out;
    while (*p == '\n' || *p == '\r' || *p == ' ' || *p == '\t') p++;
    char *e = p + strlen(p);
    while (e > p && (e[-1] == '\n' || e[-1] == '\r' || e[-1] == ' ' || e[-1] == '\t')) *--e = 0;
    memmove(out, p, strlen(p) + 1);
    return out[0] ? 0 : -1;
}
static void draw_mixed_clip(int x, int y, const char *s, int maxw, uint32_t color) {
    char buf[600];
    int bl = 0, w = 0;
    const char *p = s;
    while (*p) {
        const char *st = p;
        uint32_t cp = utf8_next(&p);
        int nb = (int)(p - st);
        int cw = (cp < 0x80) ? 12 : 17;
        if (w + cw > maxw) break;
        if (bl + nb >= (int)sizeof buf - 1) break;
        memcpy(buf + bl, st, (size_t)nb);
        bl += nb;
        w += cw;
    }
    buf[bl] = 0;
    fb_text_mixed(x, y, buf, color);
}
static void draw_mixed_button(int x, int y, int w, int h, const char *label,
                              uint32_t fill, uint32_t fg) {
    fb_round_rect(x, y, w, h, h / 2, fill);
    int tw = fb_text_mixed_width(label);
    fb_text_mixed(x + (w - tw) / 2, y + (h - CJK_FONT_H) / 2, label, fg);
}
static int store_page_count(void) {
    int n = (store_count + STORE_ROWS - 1) / STORE_ROWS;
    if (n < 1) n = 1;
    return n;
}
static void store_draw_src_badge(int x, int y, int w, int h, int src) {
    uint32_t fill = src == STORE_SRC_GH ? 0xD7E3FF : 0xE8DEF8;
    uint32_t fg = src == STORE_SRC_GH ? 0x174EA6 : 0x1D1B20;
    fb_round_rect(x, y, w, h, h / 2, fill);
    const char *lbl = src == STORE_SRC_GH ? "GitHub" : "xs源";
    int tw = fb_text_mixed_width(lbl);
    fb_text_mixed(x + (w - tw) / 2, y + 1, lbl, fg);
}
static void draw_store_page(void) {
    draw_background();
    fb_blend_rect(0, 0, ui_w, 28, C_WHITE, 220);
    fb_rect(0, 27, ui_w, 1, C_CARD_BORDER);
    fb_blend_rect(6, 2, 64, 24, C_ACCENT2, 255);
    fb_text_cn(12, 2, "返回", 1, C_TEXT);
    fb_text_cn(84, 2, "应用商店", 1, C_TEXT);
    char pg[24];
    snprintf(pg, sizeof pg, "%d/%d", store_page + 1, store_page_count());
    fb_blend_rect(336, 4, 64, 20, C_WHITE, 230);
    fb_text(348, 8, pg, 2, C_TEXT);
    fb_blend_rect(436, 2, 76, 24, C_ACCENT, 255);
    fb_text_cn(452, 2, "刷新", 1, C_WHITE);

    char st[128];
    if (store_loading) snprintf(st, sizeof st, "正在获取应用列表...");
    else if (store_install_pid > 0 && store_installing[0])
        snprintf(st, sizeof st, "%s %s", store_status[0] ? store_status : "下载中",
                 store_installing);
    else if (store_status[0]) snprintf(st, sizeof st, "%s", store_status);
    else if (store_count > 0)
        snprintf(st, sizeof st, "共 %d 个 xs源%d GitHub%d", store_count,
                 store_xs_count, store_gh_count);
    else snprintf(st, sizeof st, "暂无应用，点刷新重试");
    draw_mixed_clip(10, 31, st, ui_w - 20, store_loading ? C_MUTED : C_TEXT);

    int row0 = store_page * STORE_ROWS;
    for (int k = 0; k < STORE_ROWS; k++) {
        int idx = row0 + k;
        if (idx >= store_count) break;
        StoreApp *a = &store_apps[idx];
        int y = 49 + k * 39;
        draw_card(8, y, 544, 36, C_WHITE, 225);
        draw_mixed_clip(16, y + 2, a->name, 224, C_TEXT);
        store_draw_src_badge(250, y + 2, 66, 18, a->source);
        char meta[64];
        if (a->size > 0)
            snprintf(meta, sizeof meta, "v%s  %.1fMB", a->version,
                     (double)a->size / 1048576.0);
        else
            snprintf(meta, sizeof meta, "v%s", a->version);
        fb_text(322, y + 6, meta, 1, C_MUTED);
        draw_mixed_clip(16, y + 19, a->summary, 396, C_MUTED);

        char inst[64] = "";
        int has = store_installed_ver(a->id, inst, sizeof inst) == 0;
        int uptodate = has && !strcmp(inst, a->version);
        int busy = store_install_pid > 0 && !strcmp(store_installing, a->id);
        const char *lbl;
        uint32_t fill, fg;
        if (busy) {
            lbl = store_status[0] ? store_status : "下载中";
            fill = C_ACCENT2;
            fg = C_TEXT;
        } else if (uptodate) {
            lbl = "已安装";
            fill = 0xDDEEFA;
            fg = C_MUTED;
        } else if (has) {
            lbl = "更新";
            fill = C_ACCENT;
            fg = C_WHITE;
        } else {
            lbl = "安装";
            fill = C_ACCENT;
            fg = C_WHITE;
        }
        draw_mixed_button(420, y + 4, 120, 28, lbl, fill, fg);
    }
    if (store_count == 0 && !store_loading) {
        int tw = fb_text_mixed_width("暂无应用");
        fb_text_mixed((ui_w - tw) / 2, 78, "暂无应用", C_MUTED);
        fb_text_mixed(190, 112, "点右上角刷新重新获取", C_MUTED);
    }
}
static int ne_page_count(void) {
    int n = (ne_count + NE_ROWS - 1) / NE_ROWS;
    return n < 1 ? 1 : n;
}
static void draw_ne_page(void) {
    draw_background();
    fb_blend_rect(0, 0, ui_w, 28, C_WHITE, 220);
    fb_rect(0, 27, ui_w, 1, C_CARD_BORDER);
    fb_blend_rect(6, 2, 64, 24, C_ACCENT2, 255);
    fb_text_cn(12, 2, "返回", 1, C_TEXT);
    fb_text_cn(84, 2, "网易云", 1, C_TEXT);
    draw_mixed_button(200, 2, 124, 24, NE_CHART_NAMES[ne_chart], C_WHITE, C_TEXT);
    char pg[24];
    snprintf(pg, sizeof pg, "%d/%d", ne_page + 1, ne_page_count());
    fb_blend_rect(336, 4, 64, 20, C_WHITE, 230);
    fb_text(348, 8, pg, 2, C_TEXT);
    fb_blend_rect(436, 2, 76, 24, C_ACCENT, 255);
    fb_text_cn(452, 2, "刷新", 1, C_WHITE);
    const char *st = ne_loading ? "正在获取榜单..."
                      : ne_dl_pid > 0 ? "下载中..."
                      : (ne_status[0] ? ne_status : NE_CHART_NAMES[ne_chart]);
    draw_mixed_clip(10, 31, st, ui_w - 20, ne_loading ? C_MUTED : C_TEXT);
    int row0 = ne_page * NE_ROWS;
    for (int k = 0; k < NE_ROWS; k++) {
        int idx = row0 + k;
        if (idx >= ne_count) break;
        NeSong *s = &ne_songs[idx];
        int y = 49 + k * 39;
        draw_card(8, y, 544, 36, C_WHITE, 225);
        draw_mixed_clip(16, y + 2, s->name[0] ? s->name : "?", 330, C_TEXT);
        draw_mixed_clip(16, y + 19, s->artist, 330, C_MUTED);
        int busy = ne_dl_pid > 0 && ne_dl_index == idx;
        draw_mixed_button(420, y + 4, 120, 28, busy ? "下载中" : "播放",
                          busy ? C_ACCENT2 : C_ACCENT, busy ? C_TEXT : C_WHITE);
    }
    if (ne_count == 0 && !ne_loading) {
        int tw = fb_text_mixed_width("暂无歌曲 点刷新重试");
        fb_text_mixed((ui_w - tw) / 2, 80, "暂无歌曲 点刷新重试", C_MUTED);
    }
}
/* ---------- TXT reader + schedule pages ---------- */
static size_t txt_next_line(size_t i, char *out, size_t cap) {
    int bl = 0, w = 0;
    if (out && cap) out[0] = 0;
    while (i < txt_len) {
        unsigned char c = (unsigned char)txt_data[i];
        if (c == '\n') {
            i++;
            break;
        }
        if (c == '\r') {
            i++;
            continue;
        }
        const char *st = txt_data + i;
        const char *pp = st;
        uint32_t cp = utf8_next(&pp);
        int nb = (int)(pp - st);
        if (nb <= 0) {
            i++;
            continue;
        }
        int cw = (cp < 0x80) ? 12 : 17;
        if (w + cw > 540 && w > 0) break;
        if (out && bl + nb < (int)cap - 1) {
            memcpy(out + bl, st, (size_t)nb);
            bl += nb;
        }
        w += cw;
        i = (size_t)(pp - txt_data);
    }
    if (out) out[bl] = 0;
    return i;
}
static void txt_layout(void) {
    free(txt_offsets);
    txt_offsets = NULL;
    txt_pages = 1;
    txt_page = 0;
    if (!txt_data || !txt_len) return;
    int cap = (int)(txt_len / 60) + 8;
    if (cap < 8) cap = 8;
    if (cap > 20000) cap = 20000;
    txt_offsets = malloc(sizeof(int) * (size_t)cap);
    if (!txt_offsets) return;
    size_t i = 0;
    int np = 0;
    while (i < txt_len && np < cap) {
        txt_offsets[np++] = (int)i;
        for (int l = 0; l < TXT_LINES && i < txt_len; l++) i = txt_next_line(i, NULL, 0);
    }
    txt_pages = np > 0 ? np : 1;
}
static int reading_restore_page(const char *path) {
    FILE *f = fopen(ROOT "/config/reading", "r");
    if (!f) return 0;
    char line[PATH_MAX] = "";
    int pg = 0;
    if (fgets(line, sizeof line, f)) {
        char *e = line + strlen(line);
        while (e > line && (e[-1] == '\n' || e[-1] == '\r')) *--e = 0;
        if (!strcmp(line, path) && fgets(line, sizeof line, f)) pg = atoi(line);
    }
    fclose(f);
    return pg;
}
static void txt_progress_save(void) {
    if (!txt_path[0]) return;
    FILE *f = fopen(ROOT "/config/reading", "w");
    if (!f) return;
    fprintf(f, "%s\n%d\n", txt_path, txt_page);
    fclose(f);
}
static void txt_goto(int pg) {
    if (pg < 0) pg = 0;
    if (pg >= txt_pages) pg = txt_pages - 1;
    if (pg == txt_page) return;
    txt_page = pg;
    txt_progress_save();
    dirty = 1;
}
static void txt_open(const char *name) {
    if (!safe_name(name)) return;
    int from_view = ui_view;
    char path[PATH_MAX];
    snprintf(path, sizeof path, DIR_BOOKS "/%s", name);
    FILE *f = fopen(path, "rb");
    if (!f) {
        show_msg("打开失败", 2);
        return;
    }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > TXT_MAX_BYTES) {
        fclose(f);
        show_msg("文件太大或为空", 2);
        return;
    }
    char *buf = malloc((size_t)sz + 1);
    if (!buf) {
        fclose(f);
        show_msg("内存不足", 2);
        return;
    }
    size_t got = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[got] = 0;
    if (got >= 3 && (unsigned char)buf[0] == 0xEF && (unsigned char)buf[1] == 0xBB &&
        (unsigned char)buf[2] == 0xBF) {
        memmove(buf, buf + 3, got - 2);
        got -= 3;
    }
    free(txt_data);
    txt_data = buf;
    txt_len = got;
    snprintf(txt_name, sizeof txt_name, "%s", name);
    snprintf(txt_path, sizeof txt_path, "%s", path);
    txt_layout();
    txt_page = reading_restore_page(path);
    if (txt_page < 0 || txt_page >= txt_pages) txt_page = 0;
    txt_back_view = (from_view == 3) ? 3 : 17;
    ui_view = 18;
    dirty = 1;
    logmsg("txt open %s bytes=%zu pages=%d", name, txt_len, txt_pages);
}
/* ---------- on-pen file manager ---------- */
static int fm_page_count(void) {
    int n = (fm_count + 2) / 3;
    return n < 1 ? 1 : n;
}
static const char *fm_dir_path(void) {
    if (fm_dir == 0) return MEDIA_MUSIC;
    if (fm_dir == 1) return MEDIA_IMAGES;
    if (fm_dir == 3) return ROOT "/media/packages";
    return DIR_BOOKS;
}
static int fm_ext_ok(const char *name) {
    const char *dot = strrchr(name, '.');
    if (!dot) return 0;
    if (fm_dir == 0) return !strcasecmp(dot, ".mp3") || !strcasecmp(dot, ".wav");
    if (fm_dir == 1)
        return !strcasecmp(dot, ".jpg") || !strcasecmp(dot, ".jpeg") ||
               !strcasecmp(dot, ".png") || !strcasecmp(dot, ".gif") ||
               !strcasecmp(dot, ".webp") || !strcasecmp(dot, ".bmp");
    if (fm_dir == 3) return !strcasecmp(dot, ".ppk") || !strcasecmp(dot, ".papp");
    return !strcasecmp(dot, ".txt");
}
static void fm_reload(void) {
    fm_count = 0;
    const char *base = fm_dir_path();
    DIR *d = opendir(base);
    if (d) {
        struct dirent *de;
        while ((de = readdir(d)) && fm_count < MAX_FM_FILES) {
            if (de->d_name[0] == '.' || !fm_ext_ok(de->d_name)) continue;
            char p[PATH_MAX];
            snprintf(p, sizeof p, "%s/%s", base, de->d_name);
            struct stat st;
            if (stat(p, &st) != 0 || !S_ISREG(st.st_mode)) continue;
            snprintf(fm_names[fm_count], 128, "%s", de->d_name);
            fm_sizes[fm_count] = (long long)st.st_size;
            fm_count++;
        }
        closedir(d);
    }
    for (int i = 0; i < fm_count; i++)
        for (int j = i + 1; j < fm_count; j++)
            if (strcmp(fm_names[j], fm_names[i]) < 0) {
                char tn[128];
                long long ts;
                snprintf(tn, sizeof tn, "%s", fm_names[i]);
                ts = fm_sizes[i];
                snprintf(fm_names[i], 128, "%s", fm_names[j]);
                fm_sizes[i] = fm_sizes[j];
                snprintf(fm_names[j], 128, "%s", tn);
                fm_sizes[j] = ts;
            }
    if (fm_page >= fm_page_count()) fm_page = 0;
}
static void file_page_open(void) {
    fm_reload();
    fm_page = 0;
    ui_view = 3;
    dirty = 1;
}
static void draw_file_page(void) {
    draw_background();
    fb_blend_rect(0, 0, ui_w, 28, C_WHITE, 220);
    fb_rect(0, 27, ui_w, 1, C_CARD_BORDER);
    fb_blend_rect(6, 2, 64, 24, C_ACCENT2, 255);
    fb_text_cn(12, 2, "返回", 1, C_TEXT);
    fb_text_cn(84, 2, "文件", 1, C_TEXT);
    char pg[24];
    snprintf(pg, sizeof pg, "%d/%d", fm_page + 1, fm_page_count());
    fb_blend_rect(336, 4, 64, 20, C_WHITE, 230);
    fb_text(348, 8, pg, 2, C_TEXT);
    static const char *tabs[4] = {"音乐", "图片", "书籍", "安装包"};
    for (int i = 0; i < 4; i++) {
        int x = 8 + i * 132;
        draw_mixed_button(x, 30, 124, 22, tabs[i],
                          fm_dir == i ? C_ACCENT : C_WHITE,
                          fm_dir == i ? C_WHITE : C_TEXT);
    }
    char st[64];
    snprintf(st, sizeof st, "共%d个", fm_count);
    fb_text_mixed(410, 8, st, C_MUTED);
    int start = fm_page * 3;
    for (int k = 0; k < 3; k++) {
        int idx = start + k;
        if (idx >= fm_count) break;
        int y = 58 + k * 36;
        draw_card(8, y, 544, 32, C_WHITE, 225);
        draw_mixed_clip(14, y + 8, fm_names[idx], 320, C_TEXT);
        char sz[32];
        if (fm_sizes[idx] >= 1048576)
            snprintf(sz, sizeof sz, "%.1fMB", (double)fm_sizes[idx] / 1048576.0);
        else
            snprintf(sz, sizeof sz, "%lldKB", (fm_sizes[idx] + 1023) / 1024);
        fb_text(346, y + 11, sz, 1, C_MUTED);
        draw_mixed_button(462, y + 4, 78, 24, "删除", 0xFFE7E7, C_DANGER);
    }
    if (fm_count == 0) {
        int tw = fb_text_mixed_width("还没有文件");
        fb_text_mixed((ui_w - tw) / 2, 96, "还没有文件", C_MUTED);
    }
}
static void img_free_pixels(void) {
    if (img_pixels) {
        free(img_pixels);
        img_pixels = NULL;
    }
    img_w = img_h = 0;
}
static void img_request(int idx) {
    if (fm_count <= 0) return;
    if (idx < 0) idx = fm_count - 1;
    if (idx >= fm_count) idx = 0;
    if (img_pid > 0) {
        pid_t p = img_pid;
        kill(-p, SIGKILL);
        kill(p, SIGKILL);
        waitpid(p, NULL, WNOHANG);
        img_pid = -1;
    }
    img_index = idx;
    img_loading = 1;
    img_error = 0;
    img_free_pixels();
    unlink("/tmp/pen_img.raw");
    char path[PATH_MAX];
    snprintf(path, sizeof path, "%s/%s", MEDIA_IMAGES, fm_names[img_index]);
    pid_t p = fork();
    if (p < 0) {
        img_loading = 0;
        img_error = 1;
        return;
    }
    if (p == 0) {
        setpgid(0, 0);
        signal(SIGTERM, SIG_DFL);
        signal(SIGINT, SIG_DFL);
        signal(SIGPIPE, SIG_DFL);
        if (listen_fd >= 0) close(listen_fd);
        if (touch_fd >= 0) close(touch_fd);
        if (key_fd0 >= 0) close(key_fd0);
        if (key_fd3 >= 0) close(key_fd3);
        if (fb_fd >= 0) close(fb_fd);
        if (wd_fd >= 0) close(wd_fd);
        int lf = open(ROOT "/logs/imgdec.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (lf >= 0) {
            dup2(lf, 1);
            dup2(lf, 2);
            if (lf > 2) close(lf);
        }
        int dn = open("/dev/null", O_RDONLY);
        if (dn >= 0) {
            dup2(dn, 0);
            if (dn > 0) close(dn);
        }
        execl(ROOT "/imgdec", "imgdec", path, "/tmp/pen_img.raw", "560", "170",
              (char *)NULL);
        _exit(127);
    }
    setpgid(p, p);
    img_pid = p;
    ui_view = 25;
    dirty = 1;
    logmsg("image open %s", fm_names[img_index]);
}
static void img_load_result(void) {
    img_loading = 0;
    FILE *f = fopen("/tmp/pen_img.raw", "rb");
    if (!f) {
        img_error = 1;
        return;
    }
    unsigned int hdr[2];
    if (fread(hdr, 4, 2, f) != 2) {
        fclose(f);
        img_error = 1;
        return;
    }
    unsigned int w = hdr[0], h = hdr[1];
    if (w == 0 || h == 0 || w > (unsigned int)ui_w || h > (unsigned int)ui_h) {
        fclose(f);
        img_error = 1;
        return;
    }
    size_t n = (size_t)w * (size_t)h;
    uint16_t *px = malloc(n * 2);
    if (!px || fread(px, 2, n, f) != n) {
        if (px) free(px);
        fclose(f);
        img_error = 1;
        return;
    }
    fclose(f);
    img_free_pixels();
    img_pixels = px;
    img_w = (int)w;
    img_h = (int)h;
    logmsg("image loaded %ux%u", w, h);
}
static void img_stop(void) {
    if (img_pid > 0) {
        pid_t p = img_pid;
        kill(-p, SIGKILL);
        kill(p, SIGKILL);
        waitpid(p, NULL, WNOHANG);
        img_pid = -1;
    }
    img_loading = 0;
}
static void draw_img_page(void) {
    fb_blend_rect(0, 0, ui_w, ui_h, 0x000000, 255);
    if (img_pixels && img_w > 0 && img_h > 0) {
        int ox = (ui_w - img_w) / 2;
        int oy = (ui_h - img_h) / 2;
        for (int y = 0; y < img_h; y++) {
            const uint16_t *row = img_pixels + (size_t)y * img_w;
            for (int x = 0; x < img_w; x++) fb_pixel565(ox + x, oy + y, row[x]);
        }
    } else {
        const char *msg = img_loading ? "正在打开图片..." : "无法显示这张图片";
        int w = fb_text_mixed_width(msg);
        fb_text_mixed((ui_w - w) / 2, 74, msg, C_WHITE);
    }
    fb_blend_rect(6, 4, 76, 22, 0x000000, 150);
    int bw = fb_text_mixed_width("返回");
    fb_text_mixed(6 + (76 - bw) / 2, 7, "返回", C_WHITE);
    char s[40];
    snprintf(s, sizeof s, "%d/%d", img_index + 1, fm_count);
    int sw = fb_text_mixed_width(s);
    fb_blend_rect(ui_w - sw - 16, ui_h - 22, sw + 12, 20, 0x000000, 150);
    fb_text_mixed(ui_w - sw - 10, ui_h - 19, s, C_WHITE);
}
static void img_tap(int ex, int ey, int dx, int dy) {
    if (ex >= 4 && ex < 88 && ey >= 2 && ey < 28) {
        img_stop();
        fm_dir = 1;
        fm_reload();
        ui_view = 3;
        dirty = 1;
        return;
    }
    if (abs(dx) > 40 && abs(dx) > abs(dy)) {
        img_request(img_index + (dx < 0 ? 1 : -1));
        return;
    }
    if (ex < ui_w / 3) img_request(img_index - 1);
    else if (ex > ui_w * 2 / 3) img_request(img_index + 1);
}
static void pack_install_name(const char *name) {
    if (!safe_name(name)) {
        show_msg("文件名无效", 2);
        return;
    }
    if (pack_pid > 0) {
        show_msg("正在安装", 1);
        return;
    }
    char path[PATH_MAX];
    snprintf(path, sizeof path, "%s/media/packages/%s", ROOT, name);
    struct stat st;
    if (stat(path, &st) != 0 || !S_ISREG(st.st_mode)) {
        show_msg("安装包不存在", 2);
        return;
    }
    unlink("/tmp/pen_pack_status");
    pack_status[0] = 0;
    pid_t p = fork();
    if (p < 0) {
        show_msg("安装失败", 2);
        return;
    }
    if (p == 0) {
        setpgid(0, 0);
        signal(SIGTERM, SIG_DFL);
        signal(SIGINT, SIG_DFL);
        signal(SIGPIPE, SIG_DFL);
        if (listen_fd >= 0) close(listen_fd);
        if (touch_fd >= 0) close(touch_fd);
        if (key_fd0 >= 0) close(key_fd0);
        if (key_fd3 >= 0) close(key_fd3);
        if (fb_fd >= 0) close(fb_fd);
        if (wd_fd >= 0) close(wd_fd);
        int lf = open(ROOT "/logs/pack-install.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (lf >= 0) {
            dup2(lf, 1);
            dup2(lf, 2);
            if (lf > 2) close(lf);
        }
        int dn = open("/dev/null", O_RDONLY);
        if (dn >= 0) {
            dup2(dn, 0);
            if (dn > 0) close(dn);
        }
        execl(ROOT "/ppk_install.sh", "ppk_install.sh", path, (char *)NULL);
        _exit(127);
    }
    setpgid(p, p);
    pack_pid = p;
    logmsg("pack install %s", name);
    show_msg("开始安装", 1);
    dirty = 1;
}
static void file_tap(int ex, int ey, int dx, int dy) {
    if (ex < 80 && ey < 32) {
        ui_view = 1;
        dirty = 1;
        return;
    }
    if (ex >= 330 && ex < 410 && ey < 28) {
        fm_page = (fm_page + 1) % fm_page_count();
        dirty = 1;
        return;
    }
    if (abs(dy) > 40) {
        fm_page = (fm_page + 1) % fm_page_count();
        dirty = 1;
        return;
    }
    if (ey >= 30 && ey < 54) {
        for (int i = 0; i < 4; i++) {
            int x = 8 + i * 132;
            if (ex >= x && ex < x + 124) {
                if (fm_dir != i) {
                    fm_dir = i;
                    fm_page = 0;
                    fm_reload();
                }
                dirty = 1;
                return;
            }
        }
    }
    for (int k = 0; k < 3; k++) {
        int idx = fm_page * 3 + k;
        if (idx >= fm_count) break;
        int y = 58 + k * 36;
        if (ey >= y && ey < y + 32) {
            if (ex >= 460) {
                char p[PATH_MAX];
                snprintf(p, sizeof p, "%s/%s", fm_dir_path(), fm_names[idx]);
                if (play_pid > 0 && !strcmp(play_name, fm_names[idx])) stop_play();
                if (unlink(p) == 0) {
                    show_msg("已删除", 1);
                    fm_reload();
                    dirty = 1;
                } else {
                    show_msg("删除失败", 2);
                }
                return;
            }
            if (fm_dir == 0) {
                char p[PATH_MAX];
                snprintf(p, sizeof p, "%s/%s", MEDIA_MUSIC, fm_names[idx]);
                if (start_playback(p, fm_names[idx], -1) == 0) show_msg("正在播放", 1);
                else show_msg("播放失败", 2);
            } else if (fm_dir == 2) {
                txt_open(fm_names[idx]);
            } else if (fm_dir == 3) {
                pack_install_name(fm_names[idx]);
            } else {
                img_request(idx);
            }
            return;
        }
    }
}
static int screenshot_save(char *out, size_t outn) {
    if (!fb_base || fb_bpp != 16 || fb_stride <= 0 || fb_h <= 0 || ui_w <= 0 || ui_h <= 0)
        return -1;
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    char name[64];
    snprintf(name, sizeof name, "shot_%04d%02d%02d_%02d%02d%02d.bmp",
             tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min,
             tm.tm_sec);
    char path[PATH_MAX];
    snprintf(path, sizeof path, MEDIA_IMAGES "/%s", name);
    int w = ui_w, h = ui_h;
    int rowbytes = (w * 3 + 3) & ~3;
    unsigned int imgsize = (unsigned int)(rowbytes * h);
    unsigned char hdr[54];
    memset(hdr, 0, sizeof hdr);
    hdr[0] = 'B';
    hdr[1] = 'M';
    unsigned int fsz = 54 + imgsize;
    hdr[2] = (unsigned char)(fsz & 0xFF);
    hdr[3] = (unsigned char)((fsz >> 8) & 0xFF);
    hdr[4] = (unsigned char)((fsz >> 16) & 0xFF);
    hdr[5] = (unsigned char)((fsz >> 24) & 0xFF);
    hdr[10] = 54;
    hdr[14] = 40;
    hdr[18] = (unsigned char)(w & 0xFF);
    hdr[19] = (unsigned char)((w >> 8) & 0xFF);
    hdr[20] = (unsigned char)((w >> 16) & 0xFF);
    hdr[21] = (unsigned char)((w >> 24) & 0xFF);
    hdr[22] = (unsigned char)(h & 0xFF);
    hdr[23] = (unsigned char)((h >> 8) & 0xFF);
    hdr[24] = (unsigned char)((h >> 16) & 0xFF);
    hdr[25] = (unsigned char)((h >> 24) & 0xFF);
    hdr[26] = 1;
    hdr[28] = 24;
    hdr[34] = (unsigned char)(imgsize & 0xFF);
    hdr[35] = (unsigned char)((imgsize >> 8) & 0xFF);
    hdr[36] = (unsigned char)((imgsize >> 16) & 0xFF);
    hdr[37] = (unsigned char)((imgsize >> 24) & 0xFF);
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    fwrite(hdr, 1, sizeof hdr, f);
    unsigned char *row = malloc((size_t)rowbytes);
    if (!row) {
        fclose(f);
        return -1;
    }
    for (int y = h - 1; y >= 0; y--) {
        memset(row, 0, (size_t)rowbytes);
        for (int x = 0; x < w; x++) {
            int px, py;
            if (fb_rot) {
                px = y;
                py = fb_h - 1 - x;
            } else {
                px = x;
                py = y;
            }
            const unsigned char *p =
                fb_base + (size_t)(py + fb_yoff) * (size_t)fb_stride + (size_t)px * 2;
            uint16_t v = (uint16_t)(p[0] | (p[1] << 8));
            row[x * 3 + 0] = (unsigned char)((v & 0x1F) * 255 / 31);
            row[x * 3 + 1] = (unsigned char)(((v >> 5) & 0x3F) * 255 / 63);
            row[x * 3 + 2] = (unsigned char)(((v >> 11) & 0x1F) * 255 / 31);
        }
        fwrite(row, 1, (size_t)rowbytes, f);
    }
    free(row);
    fclose(f);
    if (out) snprintf(out, outn, "%s", name);
    logmsg("screenshot %s", name);
    return 0;
}
static void read_battery(void) {
    int adc = -1;
    FILE *f = fopen("/sys/class/gpadc/gpadc_channels0/adc_channel_0", "r");
    if (f) {
        if (fscanf(f, "%d", &adc) != 1) adc = -1;
        fclose(f);
    }
    if (adc >= 0) {
        int pct = (adc - 2275) * 100 / (3185 - 2275);
        if (pct < 0) pct = 0;
        if (pct > 100) pct = 100;
        battery_pct = pct;
    }
    int ch = 0;
    f = fopen("/sys/devices/platform/charge_detect/charge", "r");
    if (f) {
        if (fscanf(f, "%d", &ch) != 1) ch = 0;
        fclose(f);
    }
    charging = ch ? 1 : 0;
}
static int read_cpu_temp(void) {
    int maxm = 0;
    for (int i = 0; i < 3; i++) {
        char p[96];
        snprintf(p, sizeof p, "/sys/class/thermal/thermal_zone%d/temp", i);
        FILE *f = fopen(p, "r");
        if (!f) continue;
        int v = 0;
        if (fscanf(f, "%d", &v) == 1 && v > maxm) maxm = v;
        fclose(f);
    }
    return maxm / 1000;
}
static void flash_toggle(void) {
    flash_on = !flash_on;
    set_white_leds(flash_on ? 1 : 0);
    show_msg(flash_on ? "手电筒 开" : "手电筒 关", 1);
    dirty = 1;
    logmsg("flashlight %d", flash_on);
}
static void ftp_start(void) {
    if (ftp_pid > 0) return;
    pid_t p = fork();
    if (p < 0) return;
    if (p == 0) {
        setpgid(0, 0);
        signal(SIGTERM, SIG_DFL);
        signal(SIGINT, SIG_DFL);
        signal(SIGPIPE, SIG_DFL);
        if (listen_fd >= 0) close(listen_fd);
        if (touch_fd >= 0) close(touch_fd);
        if (key_fd0 >= 0) close(key_fd0);
        if (key_fd3 >= 0) close(key_fd3);
        if (fb_fd >= 0) close(fb_fd);
        if (wd_fd >= 0) close(wd_fd);
        int lf = open(ROOT "/logs/ftp.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (lf >= 0) {
            dup2(lf, 1);
            dup2(lf, 2);
            if (lf > 2) close(lf);
        }
        int dn = open("/dev/null", O_RDONLY);
        if (dn >= 0) {
            dup2(dn, 0);
            if (dn > 0) close(dn);
        }
        execl("/usr/bin/tcpsvd", "tcpsvd", "-vE", "0.0.0.0", "2121", "/usr/sbin/ftpd",
              "-wA", ROOT "/media", (char *)NULL);
        _exit(127);
    }
    setpgid(p, p);
    ftp_pid = p;
    ftp_on = 1;
    logmsg("ftp start pid=%d", (int)p);
    dirty = 1;
}
static void ftp_stop(void) {
    if (ftp_pid > 0) {
        pid_t p = ftp_pid;
        kill(-p, SIGTERM);
        kill(p, SIGTERM);
        usleep(100000);
        kill(-p, SIGKILL);
        kill(p, SIGKILL);
        waitpid(p, NULL, WNOHANG);
    }
    ftp_pid = -1;
    ftp_on = 0;
    logmsg("ftp stop");
    dirty = 1;
}
static int book_page_count(void) {
    int n = (book_count + 2) / 3;
    return n < 1 ? 1 : n;
}
static void books_reload(void) {
    book_count = 0;
    DIR *d = opendir(DIR_BOOKS);
    if (!d) return;
    struct dirent *de;
    while ((de = readdir(d)) && book_count < MAX_BOOKS) {
        size_t l = strlen(de->d_name);
        if (de->d_name[0] == '.' || l < 4) continue;
        if (strcasecmp(de->d_name + l - 4, ".txt") != 0) continue;
        snprintf(book_names[book_count++], 128, "%s", de->d_name);
    }
    closedir(d);
    for (int i = 0; i < book_count; i++)
        for (int j = i + 1; j < book_count; j++)
            if (strcmp(book_names[j], book_names[i]) < 0) {
                char t[128];
                memcpy(t, book_names[i], sizeof t);
                memcpy(book_names[i], book_names[j], sizeof t);
                memcpy(book_names[j], t, sizeof t);
            }
    if (book_page >= book_page_count()) book_page = 0;
}
static void book_page_open(void) {
    books_reload();
    book_page = 0;
    ui_view = 17;
    dirty = 1;
}
static void draw_book_page(void) {
    draw_background();
    fb_blend_rect(0, 0, ui_w, 28, C_WHITE, 220);
    fb_rect(0, 27, ui_w, 1, C_CARD_BORDER);
    fb_blend_rect(6, 2, 64, 24, C_ACCENT2, 255);
    fb_text_cn(12, 2, "返回", 1, C_TEXT);
    fb_text_cn(84, 2, "阅读", 1, C_TEXT);
    char pg[24];
    snprintf(pg, sizeof pg, "%d/%d", book_page + 1, book_page_count());
    fb_blend_rect(336, 4, 64, 20, C_WHITE, 230);
    fb_text(348, 8, pg, 2, C_TEXT);
    char st[64];
    snprintf(st, sizeof st, "共 %d 本书", book_count);
    fb_text_mixed(10, 31, st, C_MUTED);
    int start = book_page * 3;
    for (int k = 0; k < 3; k++) {
        int idx = start + k;
        if (idx >= book_count) break;
        int y = 49 + k * 39;
        draw_card(8, y, 544, 36, C_WHITE, 225);
        draw_mixed_clip(16, y + 9, book_names[idx], 500, C_TEXT);
    }
    if (book_count == 0) {
        int tw = fb_text_mixed_width("暂无书籍 请在网页上传TXT");
        fb_text_mixed((ui_w - tw) / 2, 80, "暂无书籍 请在网页上传TXT", C_MUTED);
    }
}
static void draw_txt_page(void) {
    draw_background();
    fb_blend_rect(0, 0, ui_w, 28, C_WHITE, 220);
    fb_rect(0, 27, ui_w, 1, C_CARD_BORDER);
    fb_blend_rect(6, 2, 64, 24, C_ACCENT2, 255);
    fb_text_cn(12, 2, "返回", 1, C_TEXT);
    draw_mixed_clip(84, 2, txt_name, 330, C_TEXT);
    fb_blend_rect(0, 28, ui_w, ui_h - 28, 0xFBF7EC, 232);
    fb_rect(0, 28, ui_w, 1, C_CARD_BORDER);
    size_t i = (txt_offsets && txt_page < txt_pages) ? (size_t)txt_offsets[txt_page] : 0;
    char line[600];
    for (int l = 0; l < TXT_LINES && i < txt_len; l++) {
        i = txt_next_line(i, line, sizeof line);
        fb_text_mixed(10, 31 + l * 18, line, C_TEXT);
    }
    draw_mixed_button(8, 142, 110, 24, "上一页", C_ACCENT2, C_TEXT);
    draw_mixed_button(442, 142, 110, 24, "下一页", C_ACCENT2, C_TEXT);
    char pg[32];
    snprintf(pg, sizeof pg, "%d/%d", txt_page + 1, txt_pages);
    int w = (int)strlen(pg) * 6 * 2;
    fb_text((ui_w - w) / 2, 146, pg, 2, C_MUTED);
}
static void book_tap(int ex, int ey, int dx, int dy) {
    if (ex < 80 && ey < 32) {
        app_list_scan();
        ui_view = 11;
        dirty = 1;
        return;
    }
    if (ex >= 330 && ex < 410 && ey < 28) {
        book_page = (book_page + 1) % book_page_count();
        dirty = 1;
        return;
    }
    if (abs(dy) > 40) {
        book_page = (book_page + 1) % book_page_count();
        dirty = 1;
        return;
    }
    for (int k = 0; k < 3; k++) {
        int idx = book_page * 3 + k;
        if (idx >= book_count) break;
        int y = 49 + k * 39;
        if (ey >= y && ey < y + 36) {
            txt_open(book_names[idx]);
            return;
        }
    }
}
static void txt_tap(int ex, int ey, int dx, int dy) {
    if (ex < 80 && ey < 32) {
        txt_progress_save();
        ui_view = txt_back_view;
        if (txt_back_view == 3) fm_reload();
        dirty = 1;
        return;
    }
    if (abs(dx) > 40 && abs(dx) > abs(dy)) {
        txt_goto(txt_page + (dx < 0 ? 1 : -1));
        return;
    }
    if (ey >= 142 && ey < 168) {
        if (ex < 130) {
            txt_goto(txt_page - 1);
            return;
        }
        if (ex > ui_w - 130) {
            txt_goto(txt_page + 1);
            return;
        }
    }
    if (ey >= 30 && ey < 142) txt_goto(txt_page + (ex > ui_w / 2 ? 1 : -1));
}
static int valid_hhmm(const char *t) {
    if (!t || strlen(t) != 5 || t[2] != ':') return 0;
    if (!isdigit((unsigned char)t[0]) || !isdigit((unsigned char)t[1]) ||
        !isdigit((unsigned char)t[3]) || !isdigit((unsigned char)t[4]))
        return 0;
    int hh = (t[0] - '0') * 10 + (t[1] - '0');
    int mm = (t[3] - '0') * 10 + (t[4] - '0');
    return hh >= 0 && hh <= 23 && mm >= 0 && mm <= 59;
}
static void load_schedule(void) {
    course_count = 0;
    alarm_count = 0;
    FILE *f = fopen(SCHED_FILE, "r");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        char *e = line + strlen(line);
        while (e > line && (e[-1] == '\n' || e[-1] == '\r')) *--e = 0;
        if (line[0] == 'c' && line[1] == '\t') {
            char *p1 = strchr(line + 2, '\t');
            if (!p1) continue;
            *p1 = 0;
            char *p2 = strchr(p1 + 1, '\t');
            if (!p2) continue;
            *p2 = 0;
            int wd = atoi(line + 2);
            const char *tm = p1 + 1;
            if (wd < 1 || wd > 7 || !valid_hhmm(tm) || course_count >= MAX_COURSES) continue;
            Course *c = &courses[course_count++];
            c->weekday = wd;
            snprintf(c->time, sizeof c->time, "%s", tm);
            snprintf(c->title, sizeof c->title, "%s", p2 + 1);
        } else if (line[0] == 'a' && line[1] == '\t') {
            char *p1 = strchr(line + 2, '\t');
            if (!p1) continue;
            *p1 = 0;
            char *p2 = strchr(p1 + 1, '\t');
            if (!p2) continue;
            *p2 = 0;
            const char *tm = line + 2;
            if (!valid_hhmm(tm) || alarm_count >= MAX_ALARMS) continue;
            Alarm *a = &alarms[alarm_count++];
            snprintf(a->time, sizeof a->time, "%s", tm);
            a->enabled = atoi(p1 + 1) ? 1 : 0;
            snprintf(a->title, sizeof a->title, "%s", p2 + 1);
        }
    }
    fclose(f);
}
static void save_schedule(void) {
    FILE *f = fopen(SCHED_FILE, "w");
    if (!f) return;
    for (int i = 0; i < course_count; i++)
        fprintf(f, "c\t%d\t%s\t%s\n", courses[i].weekday, courses[i].time, courses[i].title);
    for (int i = 0; i < alarm_count; i++)
        fprintf(f, "a\t%s\t%d\t%s\n", alarms[i].time, alarms[i].enabled, alarms[i].title);
    fclose(f);
}
static void sched_build_today(void) {
    sched_item_count = 0;
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    int wd = tm.tm_wday == 0 ? 7 : tm.tm_wday;
    for (int i = 0; i < course_count; i++) {
        if (courses[i].weekday != wd) continue;
        SchedItem *it = &sched_items[sched_item_count++];
        snprintf(it->time, sizeof it->time, "%s", courses[i].time);
        snprintf(it->title, sizeof it->title, "%s", courses[i].title);
        it->kind = 0;
    }
    for (int i = 0; i < alarm_count; i++) {
        if (!alarms[i].enabled) continue;
        SchedItem *it = &sched_items[sched_item_count++];
        snprintf(it->time, sizeof it->time, "%s", alarms[i].time);
        snprintf(it->title, sizeof it->title, "%s", alarms[i].title);
        it->kind = 1;
    }
    for (int i = 0; i < sched_item_count; i++)
        for (int j = i + 1; j < sched_item_count; j++)
            if (strcmp(sched_items[j].time, sched_items[i].time) < 0 ||
                (!strcmp(sched_items[j].time, sched_items[i].time) &&
                 sched_items[j].kind < sched_items[i].kind)) {
                SchedItem tmp = sched_items[i];
                sched_items[i] = sched_items[j];
                sched_items[j] = tmp;
            }
    if (sched_page >= sched_page_count()) sched_page = 0;
}
static int sched_page_count(void) {
    int n = (sched_item_count + 2) / 3;
    return n < 1 ? 1 : n;
}
static int cal_days_in_month(int y, int m) {
    static const int days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (m == 2) return ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0) ? 29 : 28;
    return days[m - 1];
}
static int cal_first_weekday(int y, int m) {
    struct tm tm;
    memset(&tm, 0, sizeof tm);
    tm.tm_year = y - 1900;
    tm.tm_mon = m - 1;
    tm.tm_mday = 1;
    tm.tm_hour = 12;
    mktime(&tm);
    return tm.tm_wday == 0 ? 7 : tm.tm_wday;
}
static void cal_ensure(void) {
    if (cal_year >= 1970 && cal_month >= 1 && cal_month <= 12) return;
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    cal_year = tm.tm_year + 1900;
    cal_month = tm.tm_mon + 1;
}
static void draw_calendar(void) {
    cal_ensure();
    draw_mixed_button(16, 32, 44, 22, "<", C_WHITE, C_TEXT);
    draw_mixed_button(ui_w - 60, 32, 44, 22, ">", C_WHITE, C_TEXT);
    char title[32];
    snprintf(title, sizeof title, "%04d-%02d", cal_year, cal_month);
    int tw = (int)strlen(title) * 6 * 2;
    fb_text((ui_w - tw) / 2, 36, title, 2, C_TEXT);
    static const char *wd[7] = {"一", "二", "三", "四", "五", "六", "日"};
    int x0 = 10, cw = 77;
    for (int i = 0; i < 7; i++)
        fb_text_mixed(x0 + i * cw + (cw - 17) / 2, 57, wd[i], C_MUTED);
    int first = cal_first_weekday(cal_year, cal_month);
    int dim = cal_days_in_month(cal_year, cal_month);
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    int today = (tm.tm_year + 1900 == cal_year && tm.tm_mon + 1 == cal_month) ? tm.tm_mday : 0;
    int y0 = 73, rh = 16;
    for (int d = 1; d <= dim; d++) {
        int idx = first - 1 + (d - 1);
        int row = idx / 7, col = idx % 7;
        int x = x0 + col * cw, y = y0 + row * rh;
        int dow = col + 1;
        int has = 0;
        for (int i = 0; i < course_count; i++)
            if (courses[i].weekday == dow) {
                has = 1;
                break;
            }
        char num[8];
        snprintf(num, sizeof num, "%d", d);
        int nw = (int)strlen(num) * 6 * 2;
        if (d == today) {
            fb_blend_rect(x + (cw - nw) / 2 - 4, y, nw + 8, rh - 1, C_ACCENT, 255);
            fb_text(x + (cw - nw) / 2, y + 1, num, 2, C_WHITE);
        } else {
            fb_text(x + (cw - nw) / 2, y + 1, num, 2, has ? C_TEXT : C_MUTED);
        }
        if (has) fb_disc(x + cw - 12, y + rh / 2, 2, d == today ? C_WHITE : C_ACCENT2);
    }
}
static void draw_sched_page(void) {
    draw_background();
    fb_blend_rect(0, 0, ui_w, 28, C_WHITE, 220);
    fb_rect(0, 27, ui_w, 1, C_CARD_BORDER);
    fb_blend_rect(6, 2, 64, 24, C_ACCENT2, 255);
    fb_text_cn(12, 2, "返回", 1, C_TEXT);
    fb_text_cn(84, 2, "课程表", 1, C_TEXT);
    char pg[24];
    snprintf(pg, sizeof pg, "%d/%d", sched_page + 1, sched_page_count());
    if (!sched_calendar) {
        fb_blend_rect(336, 4, 64, 20, C_WHITE, 230);
        fb_text(348, 8, pg, 2, C_TEXT);
    }
    draw_mixed_button(436, 2, 76, 24, sched_calendar ? "列表" : "月历", C_ACCENT, C_WHITE);
    if (sched_calendar) {
        draw_calendar();
        return;
    }
    fb_text_mixed(10, 31, sched_item_count ? "今天" : "今天没有课程或闹钟", C_MUTED);
    int start = sched_page * 3;
    for (int k = 0; k < 3; k++) {
        int idx = start + k;
        if (idx >= sched_item_count) break;
        int y = 49 + k * 39;
        draw_card(8, y, 544, 36, C_WHITE, 225);
        fb_text(16, y + 9, sched_items[idx].time, 2,
                sched_items[idx].kind ? C_DANGER : C_ACCENT);
        draw_mixed_clip(96, y + 9, sched_items[idx].title, 430, C_TEXT);
    }
    if (sched_item_count == 0) {
        int tw = fb_text_mixed_width("在网页日程里添加课程或闹钟");
        fb_text_mixed((ui_w - tw) / 2, 84, "在网页日程里添加课程或闹钟", C_MUTED);
    }
}
static void sched_tap(int ex, int ey, int dx, int dy) {
    if (ex < 80 && ey < 32) {
        app_list_scan();
        ui_view = 11;
        dirty = 1;
        return;
    }
    if (ex >= 436 && ex < 520 && ey < 28) {
        sched_calendar = !sched_calendar;
        if (sched_calendar) cal_ensure();
        else sched_build_today();
        dirty = 1;
        return;
    }
    if (sched_calendar) {
        int month_delta = 0;
        if (ey >= 32 && ey < 56) {
            if (ex >= 16 && ex < 60) month_delta = -1;
            else if (ex >= ui_w - 60 && ex < ui_w - 16) month_delta = 1;
        }
        if (abs(dy) > 40) month_delta = dy > 0 ? -1 : 1;
        if (month_delta != 0) {
            cal_ensure();
            cal_month += month_delta;
            if (cal_month < 1) {
                cal_month = 12;
                cal_year--;
            } else if (cal_month > 12) {
                cal_month = 1;
                cal_year++;
            }
            dirty = 1;
        }
        return;
    }
    if (ex >= 330 && ex < 410 && ey < 28) {
        sched_page = (sched_page + 1) % sched_page_count();
        dirty = 1;
        return;
    }
    if (abs(dy) > 40) {
        sched_page = (sched_page + 1) % sched_page_count();
        dirty = 1;
    }
}
static void alarm_beep(void) {
    const char *path = "/tmp/pen_alarm.wav";
    FILE *f = fopen(path, "wb");
    if (!f) return;
    const int sr = 16000;
    const int n = sr * 2;
    unsigned int data_bytes = (unsigned int)(n * 2);
    unsigned char hdr[44] = {
        'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ',
        16, 0, 0, 0, 1, 0, 1, 0, 0x80, 0x3E, 0, 0, 0, 0x7D, 0, 0, 2, 0, 16, 0,
        'd', 'a', 't', 'a', 0, 0, 0, 0
    };
    unsigned int chunk = 36 + data_bytes;
    hdr[4] = (unsigned char)(chunk & 0xFF);
    hdr[5] = (unsigned char)((chunk >> 8) & 0xFF);
    hdr[6] = (unsigned char)((chunk >> 16) & 0xFF);
    hdr[7] = (unsigned char)((chunk >> 24) & 0xFF);
    hdr[40] = (unsigned char)(data_bytes & 0xFF);
    hdr[41] = (unsigned char)((data_bytes >> 8) & 0xFF);
    hdr[42] = (unsigned char)((data_bytes >> 16) & 0xFF);
    hdr[43] = (unsigned char)((data_bytes >> 24) & 0xFF);
    fwrite(hdr, 1, sizeof hdr, f);
    int period = sr / 880;
    for (int i = 0; i < n; i++) {
        int ph = i % (sr / 2);
        short v = 0;
        if (ph < sr * 30 / 100) v = ((i % period) < period / 2) ? 12000 : -12000;
        fwrite(&v, 2, 1, f);
    }
    fclose(f);
    start_playback(path, "闹钟", -1);
}
static void sched_tick(void) {
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    int min = tm.tm_hour * 60 + tm.tm_min;
    if (min == sched_last_min && tm.tm_yday == sched_last_yday) return;
    sched_last_min = min;
    sched_last_yday = tm.tm_yday;
    char nowh[8];
    snprintf(nowh, sizeof nowh, "%02d:%02d", tm.tm_hour, tm.tm_min);
    int wd = tm.tm_wday == 0 ? 7 : tm.tm_wday;
    char msg[128] = "";
    int hit = 0;
    for (int i = 0; i < course_count; i++)
        if (courses[i].weekday == wd && !strcmp(courses[i].time, nowh)) {
            snprintf(msg, sizeof msg, "%s %s", nowh, courses[i].title);
            hit = 1;
        }
    for (int i = 0; i < alarm_count; i++)
        if (alarms[i].enabled && !strcmp(alarms[i].time, nowh)) {
            snprintf(msg, sizeof msg, "闹钟 %s %s", nowh, alarms[i].title);
            hit = 1;
        }
    if (hit) {
        if (screen_off) screen_off_set(0);
        show_msg(msg, 20);
        alarm_beep();
        logmsg("schedule fire: %s", msg);
    }
}
static int pomo_total_sec(void) { return pomo_mode ? 5 * 60 : 25 * 60; }
static void draw_pomodoro_page(void) {
    draw_background();
    fb_blend_rect(0, 0, ui_w, 28, C_WHITE, 220);
    fb_rect(0, 27, ui_w, 1, C_CARD_BORDER);
    fb_blend_rect(6, 2, 64, 24, C_ACCENT2, 255);
    fb_text_cn(12, 2, "返回", 1, C_TEXT);
    fb_text_cn(84, 2, "番茄钟", 1, C_TEXT);

    fb_blend_rect(16, 34, 96, 28, pomo_mode ? 0xDCF5E4 : 0xFDECD8, 255);
    fb_text_mixed(34, 40, pomo_mode ? "休息" : "专注", pomo_mode ? C_GREEN : C_DANGER);
    fb_text(124, 42, pomo_mode ? "5 MIN" : "25 MIN", 2, C_MUTED);

    int sec = pomo_remaining;
    if (sec < 0) sec = 0;
    char tb[16];
    snprintf(tb, sizeof tb, "%02d%02d", sec / 60, sec % 60);
    int w = (int)strlen(tb) * 6 * 7;
    fb_text((ui_w - w) / 2, 66, tb, 7, C_TEXT);

    int total = pomo_total_sec();
    int done = total - sec;
    if (done < 0) done = 0;
    if (done > total) done = total;
    fb_blend_rect(60, 116, 440, 8, C_WHITE, 200);
    int fw = (int)(440LL * done / (total > 0 ? total : 1));
    if (fw > 0) fb_rect(60, 116, fw, 8, pomo_mode ? C_GREEN : C_ACCENT);

    draw_mixed_button(30, 130, 150, 30, pomo_running ? "暂停" : "开始", C_ACCENT, C_WHITE);
    draw_mixed_button(200, 130, 120, 30, "重置", C_ACCENT2, C_TEXT);
    draw_mixed_button(340, 130, 150, 30, pomo_mode ? "专注" : "休息", C_ACCENT2, C_TEXT);
}
static void lock_engage(void) {
    if (!pin[0]) {
        show_msg("请先设置PIN", 2);
        return;
    }
    if (locked) return;
    locked = 1;
    pin_entry[0] = 0;
    lock_entry_visible = 0;
    lock_prev_view = ui_view;
    ui_view = 20;
    confirm_action = 0;
    dirty = 1;
    logmsg("screen locked");
}
static void lock_release(void) {
    locked = 0;
    pin_entry[0] = 0;
    lock_entry_visible = 0;
    ui_view = lock_prev_view;
    dirty = 1;
    logmsg("screen unlocked");
}
static void lock_append_digit(char d) {
    size_t l = strlen(pin_entry);
    if (l >= 4) return;
    pin_entry[l] = d;
    pin_entry[l + 1] = 0;
    if (l + 1 == 4) {
        if (!strcmp(pin_entry, pin)) {
            lock_release();
        } else {
            pin_entry[0] = 0;
            show_msg("PIN错误", 2);
            dirty = 1;
        }
    } else {
        dirty = 1;
    }
}
static void draw_lock_page(void) {
    if (ocl_lock_img) draw_ocl_image(ocl_lock_img);
    else draw_background();
    if (!lock_entry_visible) {
        time_t t = time(NULL);
        struct tm tm;
        localtime_r(&t, &tm);
        char tb[16];
        snprintf(tb, sizeof tb, "%02d%02d", tm.tm_hour, tm.tm_min);
        int cell_h = 100;
        int w = (int)strlen(tb) * (DIG_W * cell_h / DIG_H);
        int x = (ui_w - w) / 2;
        int y = (ui_h - cell_h) / 2;
        draw_digits_str(x + 3, y + 3, tb, cell_h, 0x0A2A40);
        draw_digits_str(x, y, tb, cell_h, C_WHITE);
        return;
    }
    fb_blend_rect(0, 0, ui_w, ui_h, 0x0A2A40, 120);
    int tw = fb_text_mixed_width("输入4位PIN");
    fb_text_mixed((ui_w - tw) / 2, 12, "输入4位PIN", C_WHITE);
    char dots[8];
    for (int i = 0; i < 4; i++) dots[i] = (i < (int)strlen(pin_entry)) ? '*' : '_';
    dots[4] = 0;
    fb_text_center(32, dots, 4, C_ACCENT2);
    static const char *labels[12] = {"1", "2", "3", "4", "5", "6",
                                     "7", "8", "9", "删", "0", "清"};
    int bw = 96, bh = 22, gap = 8;
    int x0 = (ui_w - (3 * bw + 2 * gap)) / 2;
    int y0 = 64;
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 3; c++) {
            int k = r * 3 + c;
            int special = (k == 9 || k == 11);
            draw_mixed_button(x0 + c * (bw + gap), y0 + r * (bh + 4), bw, bh,
                              labels[k], special ? C_ACCENT2 : C_WHITE, C_TEXT);
        }
}
static void lock_tap(int ex, int ey) {
    int bw = 96, bh = 22, gap = 8;
    int x0 = (ui_w - (3 * bw + 2 * gap)) / 2;
    int y0 = 64;
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 3; c++) {
            int x = x0 + c * (bw + gap);
            int y = y0 + r * (bh + 4);
            if (ex >= x && ex < x + bw && ey >= y && ey < y + bh) {
                int k = r * 3 + c;
                if (k < 9) {
                    lock_append_digit((char)('1' + k));
                } else if (k == 9) {
                    size_t l = strlen(pin_entry);
                    if (l > 0) pin_entry[--l] = 0;
                    dirty = 1;
                } else if (k == 10) {
                    lock_append_digit('0');
                } else {
                    pin_entry[0] = 0;
                    dirty = 1;
                }
                return;
            }
        }
}
static void standby_toggle(void) {
    standby = !standby;
    save_settings();
    if (standby) {
        if (screen_off && ftp_on) ftp_stop();
        if (stock_pid > 0) {
            if (ui_view == 12) ui_view = 0;
            stop_stock();
        }
    }
    show_msg(standby ? "待机模式 开" : "待机模式 关", 1);
    dirty = 1;
}
static void control_center_open(void) {
    cc_prev_view = ui_view;
    anim_mode = 1;
    ui_view = 21;
    dirty = 1;
    logmsg("control center open");
}
static void term_read_out(void) {
    FILE *f = fopen("/tmp/pen_term.out", "r");
    term_out[0] = 0;
    if (!f) return;
    char buf[2048];
    size_t n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = 0;
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r' ||
                     buf[n - 1] == ' ' || buf[n - 1] == '\t'))
        buf[--n] = 0;
    const char *src = buf;
    if (n > 1900) src = buf + n - 1900;
    snprintf(term_out, sizeof term_out, "%s", src);
}
static void term_run(void) {
    if (!term_cmd[0]) {
        show_msg("请输入命令", 1);
        return;
    }
    if (term_pid > 0) {
        show_msg("命令运行中", 1);
        return;
    }
    unlink("/tmp/pen_term.out");
    term_out[0] = 0;
    logmsg("term: %s", term_cmd);
    pid_t p = fork();
    if (p < 0) return;
    if (p == 0) {
        setpgid(0, 0);
        signal(SIGTERM, SIG_DFL);
        signal(SIGINT, SIG_DFL);
        signal(SIGPIPE, SIG_DFL);
        if (listen_fd >= 0) close(listen_fd);
        if (touch_fd >= 0) close(touch_fd);
        if (key_fd0 >= 0) close(key_fd0);
        if (key_fd3 >= 0) close(key_fd3);
        if (fb_fd >= 0) close(fb_fd);
        if (wd_fd >= 0) close(wd_fd);
        int out = open("/tmp/pen_term.out", O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (out >= 0) {
            dup2(out, 1);
            dup2(out, 2);
            if (out > 2) close(out);
        }
        int dn = open("/dev/null", O_RDONLY);
        if (dn >= 0) {
            dup2(dn, 0);
            if (dn > 0) close(dn);
        }
        execl("/bin/sh", "sh", "-c", term_cmd, (char *)NULL);
        _exit(127);
    }
    setpgid(p, p);
    term_pid = p;
    term_start_ms = now_ms();
    dirty = 1;
}
static void draw_term_page(void) {
    draw_background();
    fb_blend_rect(0, 0, ui_w, 28, C_WHITE, 220);
    fb_rect(0, 27, ui_w, 1, C_CARD_BORDER);
    fb_blend_rect(6, 2, 64, 24, C_ACCENT2, 255);
    fb_text_cn(12, 2, "返回", 1, C_TEXT);
    fb_text_cn(84, 2, "终端", 1, C_TEXT);
    if (term_pid > 0) {
        int w = fb_text_mixed_width("运行中...");
        fb_text_mixed(ui_w - w - 14, 8, "运行中...", C_MUTED);
    }
    draw_card(8, 32, 544, 102, 0x101418, 235);
    if (term_out[0]) {
        const char *lines[80];
        int nl = 0;
        const char *p = term_out;
        while (*p && nl < 80) {
            lines[nl++] = p;
            const char *e = strchr(p, '\n');
            if (!e) break;
            p = e + 1;
        }
        int s0 = nl > 5 ? nl - 5 : 0;
        for (int i = s0; i < nl; i++) {
            char lb[160];
            size_t ll = strcspn(lines[i], "\n");
            if (ll > 150) ll = 150;
            memcpy(lb, lines[i], ll);
            lb[ll] = 0;
            draw_mixed_clip(14, 38 + (i - s0) * 19, lb, 530, 0xE8F1F8);
        }
    } else {
        fb_text_mixed(14, 40, term_pid > 0 ? "运行中..." : "输入命令后点运行",
                      0x9FB6C6);
    }
    draw_card(8, 138, 366, 28, C_WHITE, 235);
    if (term_cmd[0]) draw_mixed_clip(14, 144, term_cmd, 352, C_TEXT);
    else fb_text_mixed(14, 144, "点此输入命令", C_MUTED);
    draw_mixed_button(380, 138, 52, 28, "输入", C_ACCENT2, C_TEXT);
    draw_mixed_button(440, 138, 52, 28, "运行", C_ACCENT, C_WHITE);
    draw_mixed_button(496, 138, 56, 28, "清空", C_WHITE, C_TEXT);
}
static void term_tap(int ex, int ey, int dx, int dy) {
    (void)dx;
    (void)dy;
    if (ex < 80 && ey < 32) {
        app_list_scan();
        ui_view = 11;
        dirty = 1;
        return;
    }
    if (ey >= 132 && ey < 168) {
        if (ex >= 8 && ex < 432) {
            kb_mode = 2;
            ui_view = 6;
            kb_shift = 0;
            kb_symbols = 0;
            dirty = 1;
            return;
        }
        if (ex >= 440 && ex < 492) {
            term_run();
            return;
        }
        if (ex >= 496 && ex < 556) {
            term_cmd[0] = 0;
            term_out[0] = 0;
            dirty = 1;
            return;
        }
    }
}
/* ---------- Xiangsu PenOS widgets (PAPP_WIDGET_OUT JSON protocol) ---------- */
#define MAX_WIDGETS 8
typedef struct {
    char app_id[64];
    char wid[64];
    char wname[64];
    char exe[PATH_MAX];
    char out[64];
} WidgetDef;
static WidgetDef w_defs[MAX_WIDGETS];
static int w_count = 0;
static pid_t w_pid[MAX_WIDGETS] = {-1, -1, -1, -1, -1, -1, -1, -1};
static int w_state[MAX_WIDGETS];
static long w_start[MAX_WIDGETS];
static char w_json[MAX_WIDGETS][1024];
static int w_page = 0;

static uint32_t accent_color(const char *name) {
    if (!name) return C_ACCENT;
    if (!strcmp(name, "orange")) return 0xFF8A3D;
    if (!strcmp(name, "blue")) return 0x4A9DFF;
    if (!strcmp(name, "green")) return 0x2EB872;
    if (!strcmp(name, "purple")) return 0x9B7BFF;
    if (!strcmp(name, "red")) return 0xE05656;
    if (!strcmp(name, "teal")) return 0x2BB7B0;
    if (!strcmp(name, "pink")) return 0xEF7DA8;
    if (!strcmp(name, "yellow")) return 0xF2B33D;
    if (!strcmp(name, "indigo")) return 0x5C6BC0;
    return C_ACCENT;
}
static int json_int_field(const char *j, const char *key, int def) {
    char pat[48];
    snprintf(pat, sizeof pat, "\"%s\"", key);
    const char *p = strstr(j, pat);
    if (!p) return def;
    p = strchr(p + strlen(pat), ':');
    if (!p) return def;
    p++;
    while (*p == ' ' || *p == '\t') p++;
    return atoi(p);
}
static void widgets_scan(void) {
    w_count = 0;
    DIR *d = opendir(ROOT "/apps");
    if (!d) return;
    struct dirent *de;
    while ((de = readdir(d)) && w_count < MAX_WIDGETS) {
        if (de->d_name[0] == '.') continue;
        char id[64];
        snprintf(id, sizeof id, "%s", de->d_name);
        char ver[64] = "";
        char cp[PATH_MAX];
        snprintf(cp, sizeof cp, ROOT "/apps/%s/current", id);
        FILE *vf = fopen(cp, "r");
        if (!vf) continue;
        if (fgets(ver, sizeof ver, vf)) ver[strcspn(ver, "\r\n")] = 0;
        fclose(vf);
        if (!ver[0]) continue;
        char mp[PATH_MAX];
        snprintf(mp, sizeof mp, ROOT "/apps/%s/manifest.json", id);
        FILE *f = fopen(mp, "rb");
        if (!f) continue;
        fseek(f, 0, SEEK_END);
        long sz = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (sz <= 0 || sz > 256 * 1024) {
            fclose(f);
            continue;
        }
        char *buf = malloc((size_t)sz + 1);
        if (!buf) {
            fclose(f);
            continue;
        }
        size_t got = fread(buf, 1, (size_t)sz, f);
        buf[got] = 0;
        fclose(f);
        if (strstr(buf, "\"native\"")) {
            free(buf);
            continue;
        }
        const char *w = NULL;
        {
            const char *scan = buf;
            while ((scan = strstr(scan, "\"widgets\"")) != NULL) {
                const char *c = scan + 9;
                while (*c && isspace((unsigned char)*c)) c++;
                if (*c != ':') {
                    scan += 9;
                    continue;
                }
                c++;
                while (*c && isspace((unsigned char)*c)) c++;
                if (*c != '[') {
                    scan += 9;
                    continue;
                }
                w = scan;
                break;
            }
        }
        if (w) {
            const char *pp = NULL;
            {
                const char *c = w + 9;
                while (*c && isspace((unsigned char)*c)) c++;
                c++;
                while (*c && isspace((unsigned char)*c)) c++;
                pp = c;
            }
            while (pp && w_count < MAX_WIDGETS) {
                pp = strchr(pp, '{');
                if (!pp) break;
                int depth = 0;
                const char *q = pp;
                while (*q) {
                    if (*q == '"') {
                        q++;
                        while (*q && *q != '"') {
                            if (*q == '\\' && q[1]) q++;
                            q++;
                        }
                        if (*q) q++;
                        continue;
                    }
                    if (*q == '{') depth++;
                    else if (*q == '}') {
                        depth--;
                        if (depth == 0) break;
                    }
                    q++;
                }
                if (*q != '}' || q - pp > 2000) break;
                size_t olen = (size_t)(q - pp + 1);
                char *obj = malloc(olen + 1);
                if (obj) {
                    memcpy(obj, pp, olen);
                    obj[olen] = 0;
                    char wn[64] = "", entry[128] = "", wid[64] = "", render[24] = "";
                    store_json_str(obj, olen, "name", wn, sizeof wn);
                    store_json_str(obj, olen, "entry", entry, sizeof entry);
                    store_json_str(obj, olen, "id", wid, sizeof wid);
                    store_json_str(obj, olen, "render", render, sizeof render);
                    int is_native = (render[0] && !strcmp(render, "native")) ||
                                    (render[0] == 0 && strstr(obj, "\"native\"") != NULL);
                    free(obj);
                    if (entry[0] && !is_native) {
                        char exe[PATH_MAX];
                        snprintf(exe, sizeof exe, ROOT "/apps/%s/%s/%s", id, ver, entry);
                        if (access(exe, X_OK) == 0) {
                            WidgetDef *wd = &w_defs[w_count];
                            snprintf(wd->app_id, sizeof wd->app_id, "%s", id);
                            snprintf(wd->wid, sizeof wd->wid, "%s", wid[0] ? wid : wn);
                            snprintf(wd->wname, sizeof wd->wname, "%s", wn[0] ? wn : id);
                            snprintf(wd->exe, sizeof wd->exe, "%s", exe);
                            snprintf(wd->out, sizeof wd->out, "/tmp/pen_w%d.json", w_count);
                            w_count++;
                        }
                    }
                }
                pp = q + 1;
            }
        }
        free(buf);
    }
    closedir(d);
    int pages = (w_count + 3) / 4;
    if (pages < 1) pages = 1;
    if (w_page >= pages) w_page = 0;
}
static void widgets_refresh(void) {
    widgets_scan();
    for (int i = 0; i < MAX_WIDGETS; i++) {
        if (w_pid[i] > 0) {
            pid_t wp = w_pid[i];
            kill(-wp, SIGKILL);
            kill(wp, SIGKILL);
            waitpid(wp, NULL, WNOHANG);
            w_pid[i] = -1;
        }
    }
    for (int i = 0; i < MAX_WIDGETS; i++) {
        w_state[i] = 0;
        w_json[i][0] = 0;
    }
    int w_start_idx = w_page * 4;
    int w_end_idx = w_start_idx + 4;
    if (w_end_idx > w_count) w_end_idx = w_count;
    for (int i = w_start_idx; i < w_end_idx; i++) {
        unlink(w_defs[i].out);
        w_state[i] = 1;
        w_json[i][0] = 0;
        pid_t p = fork();
        if (p < 0) {
            w_state[i] = 3;
            continue;
        }
        if (p == 0) {
            setpgid(0, 0);
            signal(SIGTERM, SIG_DFL);
            signal(SIGINT, SIG_DFL);
            signal(SIGPIPE, SIG_DFL);
            if (listen_fd >= 0) close(listen_fd);
            if (touch_fd >= 0) close(touch_fd);
            if (key_fd0 >= 0) close(key_fd0);
            if (key_fd3 >= 0) close(key_fd3);
            if (fb_fd >= 0) close(fb_fd);
            if (wd_fd >= 0) close(wd_fd);
            int dn = open("/dev/null", O_RDONLY);
            if (dn >= 0) {
                dup2(dn, 0);
                if (dn > 0) close(dn);
            }
            int lf = open("/dev/null", O_WRONLY);
            if (lf >= 0) {
                dup2(lf, 1);
                dup2(lf, 2);
                if (lf > 2) close(lf);
            }
            setenv("PAPP_WIDGET_OUT", w_defs[i].out, 1);
            setenv("PAPP_WIDGET_ID", w_defs[i].wid, 1);
            execl(w_defs[i].exe, w_defs[i].exe, (char *)NULL);
            _exit(127);
        }
        setpgid(p, p);
        w_pid[i] = p;
        w_start[i] = now_ms();
    }
    logmsg("widgets refresh count=%d", w_count);
    dirty = 1;
}
static void widgets_page_open(void) {
    w_page = 0;
    widgets_refresh();
    ui_view = 29;
    dirty = 1;
}
static void widgets_read(int i) {
    w_state[i] = 3;
    w_json[i][0] = 0;
    FILE *f = fopen(w_defs[i].out, "rb");
    if (!f) return;
    size_t n = fread(w_json[i], 1, sizeof w_json[i] - 1, f);
    fclose(f);
    w_json[i][n] = 0;
    if (n > 2 && w_json[i][0] == '{') w_state[i] = 2;
    else w_json[i][0] = 0;
}
static void draw_widget_card(int x, int y, int w, int h, int i) {
    draw_card(x, y, w, h, C_WHITE, 190);
    if (w_state[i] == 1) {
        fb_text_mixed(x + 14, y + 8, w_defs[i].wname, C_TEXT);
        fb_text_mixed(x + 14, y + 30, "加载中...", C_MUTED);
        return;
    }
    if (w_state[i] != 2 || !w_json[i][0]) {
        fb_text_mixed(x + 14, y + 4, w_defs[i].wname, C_TEXT);
        fb_text_mixed(x + 14, y + 26, "暂不可用", C_MUTED);
        return;
    }
    const char *j = w_json[i];
    size_t jl = strlen(j);
    char layout[16] = "", title[64] = "", body[96] = "", subtitle[96] = "";
    char value[32] = "", unit[24] = "", accent[24] = "", footer[96] = "";
    store_json_str(j, jl, "layout", layout, sizeof layout);
    store_json_str(j, jl, "type", layout, sizeof layout);
    store_json_str(j, jl, "title", title, sizeof title);
    store_json_str(j, jl, "body", body, sizeof body);
    store_json_str(j, jl, "text", body, sizeof body);
    store_json_str(j, jl, "subtitle", subtitle, sizeof subtitle);
    store_json_str(j, jl, "footer", footer, sizeof footer);
    store_json_str(j, jl, "value", value, sizeof value);
    store_json_str(j, jl, "unit", unit, sizeof unit);
    store_json_str(j, jl, "accent", accent, sizeof accent);
    uint32_t acc = accent_color(accent);
    fb_blend_round_rect(x + 6, y + 8, 4, h - 16, 2, acc, 235);
    if (!title[0]) snprintf(title, sizeof title, "%s", w_defs[i].wname);
    draw_mixed_clip(x + 16, y + 4, title, w - 24, C_MUTED);
    if (!strcmp(layout, "metric")) {
        int vw = (int)strlen(value) * 6 * 3;
        fb_text(x + 16, y + 20, value, 3, C_TEXT);
        fb_text_mixed(x + 16 + vw + 6, y + 28, unit, C_TEXT);
        if (subtitle[0]) draw_mixed_clip(x + 16, y + 42, subtitle, w - 24, C_MUTED);
        int cur = json_int_field(j, "current", -1);
        int tot = json_int_field(j, "total", -1);
        if (cur >= 0 && tot > 0) {
            int bw = w - 32;
            fb_round_rect(x + 16, y + h - 9, bw, 3, 1, 0xE6DFEA);
            int fw = bw * cur / tot;
            if (fw > bw) fw = bw;
            if (fw < 2) fw = 2;
            fb_round_rect(x + 16, y + h - 9, fw, 3, 1, acc);
        }
    } else {
        if (body[0]) draw_mixed_clip(x + 16, y + 22, body, w - 24, C_TEXT);
        if (subtitle[0]) draw_mixed_clip(x + 16, y + 42, subtitle, w - 24, C_MUTED);
    }
}
static void draw_widgets_page(void) {
    draw_background();
    fb_blend_rect(0, 0, ui_w, 28, 0xFFFFFF, 200);
    fb_rect(0, 27, ui_w, 1, C_CARD_BORDER);
    draw_mixed_button(6, 2, 64, 24, "返回", C_ACCENT2, C_TEXT);
    fb_text_mixed(84, 6, "小组件", C_TEXT);
    if (w_count > 4) {
        char pg[24];
        snprintf(pg, sizeof pg, "%d/%d", w_page + 1, (w_count + 3) / 4);
        fb_blend_rect(336, 4, 64, 20, C_MD3_SURFACE_LOW, 225);
        fb_text(348, 8, pg, 2, C_TEXT);
    }
    if (w_count == 0) {
        const char *e = "没有可用小组件";
        int w = fb_text_mixed_width(e);
        fb_text_mixed((ui_w - w) / 2, 90, e, C_MUTED);
        return;
    }
    int start = w_page * 4;
    for (int k = 0; k < 4; k++) {
        int idx = start + k;
        if (idx >= w_count) break;
        int col = k % 2, row = k / 2;
        int x = 8 + col * 276, y = 30 + row * 68;
        draw_widget_card(x, y, 268, 64, idx);
    }
}
static void widgets_tap(int ex, int ey, int dx, int dy) {
    static int last_idx = -1;
    static long last_ms = 0;
    if (abs(dy) > 40 && abs(dy) > abs(dx)) {
        if (dy > 0) {
            ui_view = 0;
            dirty = 1;
        } else if (abs(dx) > 40) {
            int pages = (w_count + 3) / 4;
            if (pages < 1) pages = 1;
            if (pages > 1) {
                w_page = (w_page + 1) % pages;
                widgets_refresh();
                dirty = 1;
            }
        }
        return;
    }
    if (ex < 80 && ey < 32) {
        ui_view = 0;
        dirty = 1;
        return;
    }
    if (abs(dx) > 40) {
        int pages = (w_count + 3) / 4;
        if (pages < 1) pages = 1;
        if (pages > 1) {
            w_page = (w_page + 1) % pages;
            widgets_refresh();
            dirty = 1;
        }
        return;
    }
    if (abs(dx) > 12 || abs(dy) > 12) return;
    if (ey < 28 || ey >= 166) return;
    int start = w_page * 4;
    for (int k = 0; k < 4; k++) {
        int idx = start + k;
        if (idx >= w_count) break;
        int col = k % 2, row = k / 2;
        int x = 8 + col * 276, y = 30 + row * 68;
        if (ex >= x && ex < x + 268 && ey >= y && ey < y + 64) {
            long now = now_ms();
            if (last_idx == idx && now - last_ms <= 700) {
                last_idx = -1;
                if (launch_app_id(w_defs[idx].app_id, -1) != 0) show_msg("打开失败", 2);
            } else {
                last_idx = idx;
                last_ms = now;
                show_msg("再点一次打开", 1);
            }
            dirty = 1;
            return;
        }
    }
    last_idx = -1;
}
static void draw_control_center(void) {
    draw_background();
    fb_blend_rect(0, 0, ui_w, ui_h, 0x141218, 175);
    char ip[64] = "";
    int wifi_ok = (get_ip(ip, sizeof ip) == 0);
    static const char *clabel[6] = {"WiFi", "电筒", "截图", "锁定", "待机", "设置"};
    static const int cicon[6] = {22, 19, 25, 23, 24, 3};
    for (int i = 0; i < 6; i++) {
        int x = 12 + i * 90, y = 8;
        int active = (i == 0 && wifi_ok) || (i == 1 && flash_on) || (i == 4 && standby);
        uint32_t bg = active ? 0xD0BCFF : 0x36343B;
        uint32_t fg = active ? 0x381E72 : 0xE6E0E9;
        fb_round_rect(x, y, 82, 54, 22, bg);
        draw_tile_icon(x + 29, y + 5, cicon[i], fg, bg);
        int w = fb_text_mixed_width(clabel[i]);
        fb_text_mixed(x + (82 - w) / 2, y + 31, clabel[i], fg);
    }
    fb_round_rect(24, 78, 248, 30, 15, 0x36343B);
    int bw = 248 * brightness / 10;
    if (bw < 30) bw = 30;
    if (bw > 248) bw = 248;
    fb_round_rect(24, 78, bw, 30, 15, 0x6750A4);
    char btxt[32];
    snprintf(btxt, sizeof btxt, "亮度 %d", brightness);
    fb_text_mixed(38, 85, btxt, 0xFFFFFF);
    fb_round_rect(288, 78, 248, 30, 15, 0x36343B);
    int vw = 248 * volume / 100;
    if (vw < 30) vw = 30;
    if (vw > 248) vw = 248;
    fb_round_rect(288, 78, vw, 30, 15, 0x6750A4);
    char vtxt[32];
    snprintf(vtxt, sizeof vtxt, "音量 %d", volume);
    fb_text_mixed(302, 85, vtxt, 0xFFFFFF);
    char bstr[16];
    if (battery_pct < 0) snprintf(bstr, sizeof bstr, "--");
    else snprintf(bstr, sizeof bstr, "%d%%", battery_pct);
    char wf[48];
    if (wifi_ok) snprintf(wf, sizeof wf, "%s", ip);
    else snprintf(wf, sizeof wf, "未连接");
    char st[128];
    snprintf(st, sizeof st, "电量 %s%s  %dC  WiFi %s", bstr,
             charging ? "充电" : "", cpu_temp_c, wf);
    fb_text_mixed(12, 134, st, 0xE6E0E9);
    draw_mixed_button(462, 130, 88, 28, "收起", 0xD0BCFF, 0x381E72);
}
static void control_center_tap(int ex, int ey) {
    if (ex >= 456 && ex < 556 && ey >= 126 && ey < 166) {
        anim_mode = 2;
        ui_view = cc_prev_view;
        dirty = 1;
        return;
    }
    if (ey >= 10 && ey < 64) {
        for (int i = 0; i < 6; i++) {
            int tx = 12 + i * 90;
            if (ex >= tx && ex < tx + 82) {
                if (i == 0) {
                    ui_view = 5;
                    dirty = 1;
                } else if (i == 1) {
                    flash_toggle();
                } else if (i == 2) {
                    char fn[64];
                    if (screenshot_save(fn, sizeof fn) == 0) show_msg("已截图", 1);
                    else show_msg("截图失败", 2);
                } else if (i == 3) {
                    lock_engage();
                } else if (i == 4) {
                    standby_toggle();
                } else {
                    ui_view = 2;
                    dirty = 1;
                }
                return;
            }
        }
    }
    if (ey >= 74 && ey < 114) {
        if (ex >= 24 && ex < 272) {
            int b = 1 + (ex - 24) * 9 / 248;
            if (b < 1) b = 1;
            if (b > 10) b = 10;
            brightness = b;
            apply_brightness(brightness);
            save_settings();
            dirty = 1;
            return;
        }
        if (ex >= 288 && ex < 536) {
            int v = (ex - 288) * 100 / 248;
            if (v < 0) v = 0;
            if (v > 100) v = 100;
            volume = v;
            apply_volume(volume);
            save_settings();
            dirty = 1;
            return;
        }
    }
}
static void am_open_packages(void) {
    am_pkg_count = 0;
    DIR *d = opendir(ROOT "/media/packages");
    if (d) {
        struct dirent *de;
        while ((de = readdir(d)) && am_pkg_count < 32) {
            const char *dot = strrchr(de->d_name, '.');
            if (!dot) continue;
            if (strcasecmp(dot, ".ppk") && strcasecmp(dot, ".papp")) continue;
            char p[PATH_MAX];
            snprintf(p, sizeof p, "%s/media/packages/%s", ROOT, de->d_name);
            struct stat st;
            if (stat(p, &st) != 0 || !S_ISREG(st.st_mode)) continue;
            snprintf(am_pkg_names[am_pkg_count], 128, "%s", de->d_name);
            am_pkg_sizes[am_pkg_count] = (long long)st.st_size;
            am_pkg_count++;
        }
        closedir(d);
    }
    for (int i = 0; i < am_pkg_count; i++)
        for (int j = i + 1; j < am_pkg_count; j++)
            if (strcmp(am_pkg_names[j], am_pkg_names[i]) < 0) {
                char tn[128];
                long long ts;
                snprintf(tn, sizeof tn, "%s", am_pkg_names[i]);
                ts = am_pkg_sizes[i];
                snprintf(am_pkg_names[i], 128, "%s", am_pkg_names[j]);
                am_pkg_sizes[i] = am_pkg_sizes[j];
                snprintf(am_pkg_names[j], 128, "%s", tn);
                am_pkg_sizes[j] = ts;
            }
    if (am_page >= am_page_count()) am_page = 0;
}
static int am_page_count(void) {
    int n = (am_tab == 0) ? app_count : am_pkg_count;
    int p = (n + 2) / 3;
    return p < 1 ? 1 : p;
}
static void am_do_uninstall(const char *id) {
    char dp[PATH_MAX];
    snprintf(dp, sizeof dp, "%s/apps/%s", ROOT, id);
    if (ui_suspended && !strcmp(fg_app_id, id)) stop_active_app();
    if (!strcmp(id, "dict") && dict_pid > 0) stop_dict();
    if (rm_rf(dp) == 0) {
        app_list_scan();
        app_page = 0;
        if (am_page >= am_page_count()) am_page = 0;
        show_msg("已卸载", 1);
    } else {
        show_msg("卸载失败", 2);
    }
    dirty = 1;
}
static void draw_am_page(void) {
    draw_background();
    fb_blend_rect(0, 0, ui_w, 28, 0xFFFFFF, 235);
    fb_rect(0, 27, ui_w, 1, C_CARD_BORDER);
    draw_mixed_button(6, 2, 64, 24, "返回", C_ACCENT2, C_TEXT);
    fb_text_mixed(84, 6, "应用管理", C_TEXT);
    char pg[24];
    snprintf(pg, sizeof pg, "%d/%d", am_page + 1, am_page_count());
    fb_blend_rect(336, 4, 64, 20, C_MD3_SURFACE_LOW, 235);
    fb_text(348, 8, pg, 2, C_TEXT);
    draw_mixed_button(8, 30, 264, 24, "已安装应用",
                      am_tab == 0 ? C_ACCENT : C_ACCENT2,
                      am_tab == 0 ? C_WHITE : C_TEXT);
    draw_mixed_button(288, 30, 264, 24, "安装包",
                      am_tab == 1 ? C_ACCENT : C_ACCENT2,
                      am_tab == 1 ? C_WHITE : C_TEXT);
    int n = (am_tab == 0) ? app_count : am_pkg_count;
    if (n == 0) {
        const char *empty = (am_tab == 0) ? "没有已安装应用" : "没有安装包";
        int w = fb_text_mixed_width(empty);
        fb_text_mixed((ui_w - w) / 2, 96, empty, C_MUTED);
    }
    for (int k = 0; k < 3; k++) {
        int idx = am_page * 3 + k;
        if (idx >= n) break;
        int y = 60 + k * 36;
        draw_card(8, y, 544, 32, C_WHITE, 235);
        if (am_tab == 0) {
            draw_mixed_clip(14, y + 8, app_list[idx].name, 228, C_TEXT);
            fb_text(250, y + 11, app_list[idx].id, 1, C_MUTED);
            draw_mixed_button(400, y + 4, 62, 24, "打开", C_ACCENT2, C_TEXT);
            int confirm = (!strcmp(am_del_id, app_list[idx].id) &&
                           now_ms() - am_del_ms < 3000);
            draw_mixed_button(468, y + 4, 74, 24, confirm ? "确认卸载" : "卸载",
                              confirm ? C_DANGER : 0xF2DAD7,
                              confirm ? C_WHITE : C_DANGER);
        } else {
            draw_mixed_clip(14, y + 8, am_pkg_names[idx], 320, C_TEXT);
            char sz[32];
            if (am_pkg_sizes[idx] >= 1048576)
                snprintf(sz, sizeof sz, "%.1fMB", (double)am_pkg_sizes[idx] / 1048576.0);
            else
                snprintf(sz, sizeof sz, "%lldKB", (am_pkg_sizes[idx] + 1023) / 1024);
            fb_text(348, y + 11, sz, 1, C_MUTED);
            draw_mixed_button(468, y + 4, 74, 24, "安装", C_ACCENT, C_WHITE);
        }
    }
    if (pack_pid > 0) {
        int w = fb_text_mixed_width("安装中...");
        fb_text_mixed(430 - w, 36, "安装中...", C_MUTED);
    }
}
static void am_tap(int ex, int ey, int dx, int dy) {
    if (ex < 80 && ey < 32) {
        app_list_scan();
        ui_view = 11;
        dirty = 1;
        return;
    }
    if (ex >= 330 && ex < 410 && ey < 28) {
        am_page = (am_page + 1) % am_page_count();
        dirty = 1;
        return;
    }
    if (ey >= 30 && ey < 58) {
        if (ex >= 8 && ex < 272) {
            if (am_tab != 0) {
                am_tab = 0;
                am_page = 0;
                app_list_scan();
            }
            dirty = 1;
            return;
        }
        if (ex >= 288 && ex < 552) {
            if (am_tab != 1) {
                am_tab = 1;
                am_page = 0;
                am_open_packages();
            }
            dirty = 1;
            return;
        }
    }
    if (abs(dy) > 40 && abs(dy) > abs(dx)) {
        am_page = (am_page + 1) % am_page_count();
        dirty = 1;
        return;
    }
    int n = (am_tab == 0) ? app_count : am_pkg_count;
    for (int k = 0; k < 3; k++) {
        int idx = am_page * 3 + k;
        if (idx >= n) break;
        int y = 60 + k * 36;
        if (ey < y || ey >= y + 32) continue;
        if (am_tab == 0) {
            if (ex >= 396 && ex < 464) {
                if (!strcmp(am_del_id, app_list[idx].id)) am_del_id[0] = 0;
                if (launch_app_id(app_list[idx].id, -1) != 0) show_msg("打开失败", 2);
                dirty = 1;
                return;
            }
            if (ex >= 464 && ex < 548) {
                const char *id = app_list[idx].id;
                if (!strcmp(am_del_id, id) && now_ms() - am_del_ms < 3000) {
                    am_del_id[0] = 0;
                    am_do_uninstall(id);
                } else {
                    snprintf(am_del_id, sizeof am_del_id, "%s", id);
                    am_del_ms = now_ms();
                    show_msg("再点一次确认卸载", 1);
                    dirty = 1;
                }
                return;
            }
        } else {
            if (ex >= 464 && ex < 548) {
                pack_install_name(am_pkg_names[idx]);
                return;
            }
        }
    }
}
static void settings_slider(int x, int y, int w, int value, int maxv, uint32_t fill, uint32_t track) {
    fb_round_rect(x, y, w, 12, 6, track);
    int denom = maxv > 0 ? maxv : 1;
    int fw = w * value / denom;
    if (fw < 12) fw = 12;
    if (fw > w) fw = w;
    fb_round_rect(x, y, fw, 12, 6, fill);
    int cx = x + w * value / denom;
    if (cx < x + 7) cx = x + 7;
    if (cx > x + w - 7) cx = x + w - 7;
    fb_disc(cx, y + 6, 8, fill);
    fb_disc(cx, y + 6, 3, 0xFFFFFF);
}
static void settings_chip(int x, int y, int w, const char *label, int on) {
    fb_round_rect(x, y, w, 28, 14, on ? 0x6750A4 : 0xE7E0EC);
    int tw = fb_text_mixed_width(label);
    fb_text_mixed(x + (w - tw) / 2, y + 6, label, on ? 0xFFFFFF : 0x49454F);
}
static void draw_settings_page(void) {
    draw_background();
    fb_blend_rect(0, 0, ui_w, 30, 0xFFFFFF, 150);
    fb_blend_rect(6, 3, 64, 24, 0xE8DEF8, 255);
    fb_text_cn(12, 3, "返回", 1, C_TEXT);
    fb_text_cn(84, 3, "设置", 1, C_TEXT);
    fb_text_mixed(176, 6, PANEL_MODEL, C_MUTED);
    char tbuf[16];
    snprintf(tbuf, sizeof tbuf, "%dC", cpu_temp_c);
    fb_text(ui_w - 52, 6, tbuf, 2, C_MUTED);
    /* MD3 filter chips */
    settings_chip(12, 34, 124, auto_off_sec > 0 ? "自动息屏 10s" : "自动息屏 关", auto_off_sec > 0);
    settings_chip(144, 34, 124, standby ? "待机 开" : "待机 关", standby ? 1 : 0);
    settings_chip(276, 34, 124, auto_lock ? "锁屏 开" : "锁屏 关", auto_lock ? 1 : 0);
    settings_chip(408, 34, 124, pin[0] ? "PIN 开" : "PIN 关", pin[0] ? 1 : 0);
    /* left card: sliders */
    int cy = 70;
    draw_card(12, cy, 320, 92, C_WHITE, 215);
    char v[32];
    fb_text_mixed(24, cy + 8, "亮度", C_TEXT);
    snprintf(v, sizeof v, "%d / 10", brightness);
    int tw = fb_text_mixed_width(v);
    fb_text_mixed(12 + 320 - 12 - tw, cy + 8, v, 0x49454F);
    settings_slider(24, cy + 34, 296, brightness - 1, 9, 0x6750A4, 0xE7E0EC);
    fb_text_mixed(24, cy + 52, "音量", C_TEXT);
    snprintf(v, sizeof v, "%d%%", volume);
    tw = fb_text_mixed_width(v);
    fb_text_mixed(12 + 320 - 12 - tw, cy + 52, v, 0x49454F);
    settings_slider(24, cy + 74, 296, volume, 100, 0x6750A4, 0xE7E0EC);
    /* right card: quick actions */
    draw_card(344, cy, 204, 92, C_WHITE, 215);
    draw_mixed_button(356, 76, 180, 24, "截图", 0xE8DEF8, C_TEXT);
    draw_mixed_button(356, 104, 180, 24, "WiFi", 0xE8DEF8, C_TEXT);
    draw_mixed_button(356, 132, 180, 24, "锁定", 0xE8DEF8, C_TEXT);
}
static void draw_web_page(void) {
    draw_background();
    fb_blend_rect(0, 0, ui_w, 28, C_WHITE, 220);
    fb_rect(0, 27, ui_w, 1, C_CARD_BORDER);
    fb_blend_rect(6, 2, 64, 24, C_ACCENT2, 255);
    fb_text_cn(12, 2, "返回", 1, C_TEXT);
    fb_text_cn(84, 2, "文件", 1, C_TEXT);
    draw_card(20, 32, 520, 132, C_WHITE, 210);
    fb_text_cn_center(40, "手机网页", 1, C_TEXT);
    char ip[64] = "";
    if (get_ip(ip, sizeof ip) == 0) {
        char url[96];
        snprintf(url, sizeof url, "%s:%d", ip, port_num);
        int w = (int)strlen(url) * 6 * 3;
        int x = (ui_w - w) / 2;
        if (x < 0) x = 0;
        fb_text(x, 72, url, 3, C_ACCENT);
    } else {
        fb_text_center(72, "NO WIFI", 3, C_DANGER);
    }
    fb_text_center(102, "OPEN IN PHONE BROWSER", 1, C_MUTED);
    char l[96];
    snprintf(l, sizeof l, "MUSIC %d  IMAGES %d", music_count, images_count);
    fb_text_center(118, l, 1, C_MUTED);
    fb_text_center(140, "TAP TO RETURN", 1, C_MUTED);
}
static int music_window_start(void) {
    if (music_tracks_count <= 3) return 0;
    int s = music_sel - 1;
    if (s < 0) s = 0;
    if (s > music_tracks_count - 3) s = music_tracks_count - 3;
    return s;
}
static int music_ascii_ok(const char *s) {
    for (const unsigned char *p = (const unsigned char *)s; *p; p++)
        if (*p < 32 || *p >= 127) return 0;
    return 1;
}
static void kb_rows(const char **r0, const char **r1, const char **r2) {
    if (kb_symbols) {
        *r0 = "1234567890";
        *r1 = "-_.@#$%&*+";
        *r2 = "!?:;=,/()\"";
    } else {
        *r0 = "qwertyuiop";
        *r1 = "asdfghjkl_";
        *r2 = "zxcvbnm.@";
    }
}
static void kb_append(int ch) {
    char *buf;
    size_t max;
    if (kb_mode == 1) {
        buf = ai_prompt;
        max = sizeof ai_prompt - 1;
    } else if (kb_mode == 2) {
        buf = term_cmd;
        max = sizeof term_cmd - 1;
    } else {
        buf = (wifi_field == 0) ? wifi_ssid : wifi_pass;
        max = (wifi_field == 0) ? 32 : 63;
    }
    size_t len = strlen(buf);
    if (len < max) {
        buf[len] = (char)ch;
        buf[len + 1] = 0;
    }
}
static void draw_button_en(int x, int y, int w, int h, const char *label, uint32_t fill) {
    fb_round_rect(x, y, w, h, h / 2, fill);
    int tw = (int)strlen(label) * 12;
    int tx = x + (w - tw) / 2;
    if (tx < x + 2) tx = x + 2;
    fb_text(tx, y + (h - 14) / 2, label, 2, C_TEXT);
}
static void draw_button_cn(int x, int y, int w, int h, const char *label, uint32_t fill) {
    fb_round_rect(x, y, w, h, h / 2, fill);
    int tw = cn_width(label, 1);
    int tx = x + (w - tw) / 2;
    if (tx < x + 2) tx = x + 2;
    fb_text_cn(tx, y + (h - 24) / 2, label, 1, C_TEXT);
}
static void kb_draw_key(int x, int y, int w, int h, const char *label, int scale, uint32_t fill) {
    fb_rect(x, y, w, h, fill);
    int tw = (int)strlen(label) * 6 * scale;
    int tx = x + (w - tw) / 2;
    if (tx < x + 1) tx = x + 1;
    int ty = y + (h - 7 * scale) / 2;
    fb_text(tx, ty, label, scale, C_TEXT);
}
static void draw_music_page(void) {
    draw_background();
    fb_blend_rect(0, 0, ui_w, 28, C_WHITE, 220);
    fb_rect(0, 27, ui_w, 1, C_CARD_BORDER);
    fb_blend_rect(6, 2, 64, 24, C_ACCENT2, 255);
    fb_text_cn(12, 2, "返回", 1, C_TEXT);
    fb_text_cn(84, 2, "音乐", 1, C_TEXT);
    draw_card(20, 32, 520, 132, C_WHITE, 210);
    fb_text_mixed(30, 36, play_pid > 0 ? "播放中" : "已停止",
                 play_pid > 0 ? C_GREEN : C_MUTED);
    if (music_tracks_count == 0) {
        fb_text_cn_center(78, "没有音乐", 1, C_MUTED);
    } else {
        int start = music_window_start();
        for (int r = 0; r < 3; r++) {
            int idx = start + r;
            if (idx >= music_tracks_count) break;
            int y = 54 + r * 24;
            if (idx == music_sel) fb_rect(28, y, 504, 22, 0xE3F2FD);
            fb_text_mixed(34, y + 3, music_tracks[idx],
                          idx == music_sel ? C_TEXT : C_MUTED);
        }
    }
    draw_button_cn(20, 134, 120, 26, "上一首", C_ACCENT2);
    draw_button_cn(150, 134, 120, 26, play_pid > 0 ? "停止" : "播放", C_ACCENT);
    draw_button_cn(280, 134, 120, 26, "下一首", C_ACCENT2);
    draw_button_cn(410, 134, 120, 26, "关闭", C_ACCENT2);
}
static void draw_wifi_page(void) {
    draw_background();
    fb_blend_rect(0, 0, ui_w, 28, C_WHITE, 220);
    fb_rect(0, 27, ui_w, 1, C_CARD_BORDER);
    fb_blend_rect(6, 2, 64, 24, C_ACCENT2, 255);
    fb_text_cn(12, 2, "返回", 1, C_TEXT);
    fb_text_cn(84, 2, "WiFi", 1, C_TEXT);
    draw_card(20, 32, 520, 132, C_WHITE, 210);
    char cur[64] = "";
    wpa_status_ssid(cur, sizeof cur);
    char ip[64] = "";
    int has_ip = (get_ip(ip, sizeof ip) == 0);
    char line[192];
    snprintf(line, sizeof line, "CUR %s", cur[0] ? cur : "-");
    fb_text(30, 38, line, 1, C_MUTED);
    snprintf(line, sizeof line, "IP %s", has_ip ? ip : "-");
    fb_text(30, 48, line, 1, C_MUTED);

    fb_text(30, 64, "SSID", 2, C_TEXT);
    fb_rect(90, 58, 430, 26, C_WHITE);
    fb_rect(90, 58, 430, 1, C_CARD_BORDER);
    fb_rect(90, 83, 430, 1, C_CARD_BORDER);
    fb_rect(90, 58, 1, 26, C_CARD_BORDER);
    fb_rect(519, 58, 1, 26, C_CARD_BORDER);
    if (wifi_ssid[0]) {
        char f[40];
        snprintf(f, sizeof f, "%.34s", wifi_ssid);
        fb_text(96, 64, f, 2, C_TEXT);
    } else {
        fb_text(96, 64, "TAP TO INPUT", 2, C_MUTED);
    }

    fb_text(30, 92, "PASS", 2, C_TEXT);
    fb_rect(90, 86, 430, 26, C_WHITE);
    fb_rect(90, 86, 430, 1, C_CARD_BORDER);
    fb_rect(90, 111, 430, 1, C_CARD_BORDER);
    fb_rect(90, 86, 1, 26, C_CARD_BORDER);
    fb_rect(519, 86, 1, 26, C_CARD_BORDER);
    if (wifi_pass[0]) {
        char m[40];
        size_t n = strlen(wifi_pass);
        if (n > 34) n = 34;
        memset(m, '*', n);
        m[n] = 0;
        fb_text(96, 92, m, 2, C_TEXT);
    } else {
        fb_text(96, 92, "TAP TO INPUT", 2, C_MUTED);
    }
    draw_button_en(90, 118, 200, 28, "CONNECT", C_ACCENT);
    draw_button_en(310, 118, 160, 28, "BACK", C_ACCENT2);
}
static void draw_kb_page(void) {
    draw_background();
    fb_blend_rect(0, 0, ui_w, 28, C_WHITE, 220);
    fb_rect(0, 27, ui_w, 1, C_CARD_BORDER);
    fb_blend_rect(6, 2, 64, 24, C_ACCENT2, 255);
    fb_text_cn(12, 2, "返回", 1, C_TEXT);
    char shown[600];
    if (kb_mode == 1) {
        snprintf(shown, sizeof shown, "%s", ai_prompt);
    } else if (kb_mode == 2) {
        snprintf(shown, sizeof shown, "> %s", term_cmd);
    } else if (wifi_field == 0) {
        snprintf(shown, sizeof shown, "SSID %s", wifi_ssid);
    } else {
        char mask[64];
        size_t n = strlen(wifi_pass);
        if (n > 63) n = 63;
        memset(mask, '*', n);
        mask[n] = 0;
        snprintf(shown, sizeof shown, "PASS %s", mask);
    }
    if (kb_mode == 1 || kb_mode == 2) {
        const char *p = shown;
        if (strlen(p) > 60) p += strlen(p) - 60;
        fb_text_mixed(80, 8, p, C_TEXT);
    } else {
        int maxc = 39;
        if ((int)strlen(shown) > maxc) {
            const char *p = shown + strlen(shown) - maxc;
            fb_text(80, 8, p, 2, C_TEXT);
        } else {
            fb_text(80, 8, shown, 2, C_TEXT);
        }
    }
    const char *r0, *r1, *r2;
    kb_rows(&r0, &r1, &r2);
    for (int row = 0; row < 3; row++) {
        int y = 32 + row * 32;
        for (int col = 0; col < 10; col++) {
            int x = 10 + col * 54;
            if (!kb_symbols && row == 2 && col == 0) {
                kb_draw_key(x, y, 50, 28, "SHIFT", 1, kb_shift ? C_ACCENT : C_ACCENT2);
                continue;
            }
            char ch;
            if (kb_symbols) {
                ch = row == 0 ? r0[col] : row == 1 ? r1[col] : r2[col];
            } else {
                if (row == 0) ch = r0[col];
                else if (row == 1) ch = r1[col];
                else ch = r2[col - 1];
                if (kb_shift && ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
            }
            char lab[2] = {ch, 0};
            kb_draw_key(x, y, 50, 28, lab, 2, C_CARD);
        }
    }
    kb_draw_key(10, 128, 120, 28, kb_symbols ? "ABC" : "123", 2, C_ACCENT2);
    kb_draw_key(134, 128, 180, 28, "SPACE", 2, C_ACCENT2);
    kb_draw_key(318, 128, 100, 28, "BK", 2, C_ACCENT2);
    kb_draw_key(422, 128, 128, 28,
                kb_mode == 1 ? "SEND" : kb_mode == 2 ? "RUN" : "DONE", 2, C_ACCENT);
}
static uint32_t g2048_color(int v) {
    switch (v) {
    case 0: return 0xEDF7FF;
    case 2: return 0xD6ECFF;
    case 4: return 0xBEE1FF;
    case 8: return 0x9CCFF0;
    case 16: return 0x7CC4FF;
    case 32: return 0x5BB0F0;
    case 64: return 0x4FA8E8;
    case 128: return 0x3D8ED0;
    case 256: return 0x2F75B5;
    default: return 0x1F5F9A;
    }
}
static int dice_d1 = 0, dice_d2 = 0, dice_win = 0, dice_lose = 0, dice_msg = 0;
static int rps_you = 0, rps_ai = 0, rps_win = 0, rps_lose = 0, rps_draw = 0;
static int mole_pos = -1, mole_score = 0;
static void draw_dice_page(void) {
    draw_background();
    fb_blend_rect(0, 0, ui_w, 28, C_WHITE, 220);
    fb_rect(0, 27, ui_w, 1, C_CARD_BORDER);
    fb_blend_rect(6, 2, 64, 24, C_ACCENT2, 255);
    fb_text_cn(12, 2, "返回", 1, C_TEXT);
    fb_text_cn(84, 2, "猜大小", 1, C_TEXT);
    draw_card(20, 32, 520, 132, C_WHITE, 215);
    fb_text_mixed(40, 38, "猜两颗骰子点数之和是大(7-12)还是小(2-6)", C_MUTED);
    draw_button_cn(120, 62, 140, 36, "大", C_ACCENT2);
    draw_button_cn(300, 62, 140, 36, "小", C_ACCENT2);
    if (dice_msg) {
        char s[128];
        snprintf(s, sizeof s, "骰子 %d + %d = %d", dice_d1, dice_d2, dice_d1 + dice_d2);
        int w = fb_text_mixed_width(s);
        fb_text_mixed((ui_w - w) / 2, 104, s, C_TEXT);
        snprintf(s, sizeof s, "%s", dice_msg == 1 ? "你猜对了！" : "你猜错了");
        w = fb_text_mixed_width(s);
        fb_text_mixed((ui_w - w) / 2, 122, s, dice_msg == 1 ? C_ACCENT : C_DANGER);
        snprintf(s, sizeof s, "猜对 %d  猜错 %d", dice_win, dice_lose);
        w = fb_text_mixed_width(s);
        fb_text_mixed((ui_w - w) / 2, 144, s, C_MUTED);
    }
}
static void draw_rps_page(void) {
    draw_background();
    fb_blend_rect(0, 0, ui_w, 28, C_WHITE, 220);
    fb_rect(0, 27, ui_w, 1, C_CARD_BORDER);
    fb_blend_rect(6, 2, 64, 24, C_ACCENT2, 255);
    fb_text_cn(12, 2, "返回", 1, C_TEXT);
    fb_text_cn(84, 2, "石头剪刀布", 1, C_TEXT);
    draw_card(20, 32, 520, 132, C_WHITE, 215);
    draw_button_cn(40, 44, 150, 38, "石头", C_ACCENT2);
    draw_button_cn(205, 44, 150, 38, "剪刀", C_ACCENT2);
    draw_button_cn(370, 44, 150, 38, "布", C_ACCENT2);
    if (rps_you) {
        static const char *names[3] = {"石头", "剪刀", "布"};
        char s[128];
        int res;
        if (rps_you == rps_ai) res = 0;
        else if ((rps_you == 1 && rps_ai == 2) || (rps_you == 2 && rps_ai == 3) ||
                 (rps_you == 3 && rps_ai == 1)) res = 1;
        else res = 2;
        snprintf(s, sizeof s, "你出%s  对手出%s  %s", names[rps_you - 1], names[rps_ai - 1],
                 res == 0 ? "平局" : res == 1 ? "你赢了！" : "你输了");
        int w = fb_text_mixed_width(s);
        fb_text_mixed((ui_w - w) / 2, 94, s, res == 1 ? C_ACCENT : res == 2 ? C_DANGER : C_TEXT);
        snprintf(s, sizeof s, "赢 %d  输 %d  平 %d", rps_win, rps_lose, rps_draw);
        w = fb_text_mixed_width(s);
        fb_text_mixed((ui_w - w) / 2, 124, s, C_MUTED);
    }
}
static void draw_mole_page(void) {
    draw_background();
    fb_blend_rect(0, 0, ui_w, 28, C_WHITE, 220);
    fb_rect(0, 27, ui_w, 1, C_CARD_BORDER);
    fb_blend_rect(6, 2, 64, 24, C_ACCENT2, 255);
    fb_text_cn(12, 2, "返回", 1, C_TEXT);
    fb_text_cn(84, 2, "打地鼠", 1, C_TEXT);
    draw_card(20, 32, 520, 132, C_WHITE, 215);
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++) {
            int x = 30 + c * 39, y = 40 + r * 39;
            int idx = r * 3 + c;
            fb_rect(x, y, 36, 36, idx == mole_pos ? C_ACCENT2 : 0xE7EEF7);
            if (idx == mole_pos) {
                int w = fb_text_mixed_width("鼠");
                fb_text_mixed(x + (36 - w) / 2, y + 10, "鼠", C_WHITE);
            }
        }
    char s[64];
    snprintf(s, sizeof s, "得分 %d", mole_score);
    fb_text_mixed(170, 48, s, C_TEXT);
    fb_text_mixed(170, 82, "点中地鼠得分", C_MUTED);
}
static void draw_games_page(void) {
    draw_background();
    fb_blend_rect(0, 0, ui_w, 28, C_WHITE, 220);
    fb_rect(0, 27, ui_w, 1, C_CARD_BORDER);
    fb_blend_rect(6, 2, 64, 24, C_ACCENT2, 255);
    fb_text_cn(12, 2, "返回", 1, C_TEXT);
    fb_text_cn(84, 2, "游戏", 1, C_TEXT);
    draw_card(20, 32, 520, 132, C_WHITE, 210);
    fb_text(30, 36, "SELECT GAME", 1, C_MUTED);
    draw_button_en(40, 50, 140, 46, "2048", C_ACCENT2);
    draw_button_cn(210, 50, 140, 46, "贪吃蛇", C_ACCENT2);
    draw_button_cn(380, 50, 140, 46, "井字棋", C_ACCENT2);
    draw_button_cn(40, 104, 140, 46, "猜大小", C_ACCENT2);
    draw_button_cn(210, 104, 140, 46, "石头剪刀布", C_ACCENT2);
    draw_button_cn(380, 104, 140, 46, "打地鼠", C_ACCENT2);
}
static void draw_2048_page(void) {
    draw_background();
    fb_blend_rect(0, 0, ui_w, 28, C_WHITE, 220);
    fb_rect(0, 27, ui_w, 1, C_CARD_BORDER);
    fb_blend_rect(6, 2, 64, 24, C_ACCENT2, 255);
    fb_text_cn(12, 2, "返回", 1, C_TEXT);
    fb_text(84, 6, "2048", 2, C_TEXT);
    draw_card(20, 32, 520, 132, C_WHITE, 210);
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            int v = g2048[r][c];
            int x = 30 + c * 31, y = 38 + r * 31;
            fb_rect(x, y, 28, 28, g2048_color(v));
            if (v) {
                char s[12];
                snprintf(s, sizeof s, "%d", v);
                int sc = v < 100 ? 2 : 1;
                int tw = (int)strlen(s) * 6 * sc;
                fb_text(x + (28 - tw) / 2, y + (28 - 7 * sc) / 2, s, sc,
                        v >= 8 ? C_WHITE : C_TEXT);
            }
        }
    }
    fb_text_cn(175, 40, "得分", 1, C_MUTED);
    char sc[24];
    snprintf(sc, sizeof sc, "%d", g2048_score);
    fb_text(175, 70, sc, 3, C_TEXT);
    draw_button_cn(175, 105, 150, 32, "重新开始", C_ACCENT2);
    fb_text(350, 42, "SWIPE", 1, C_MUTED);
    if (g2048_over) {
        fb_blend_rect(30, 38, 121, 121, 0x0A2A40, 170);
        fb_text_cn(36, 84, "游戏结束", 1, C_WHITE);
    }
}
static void draw_snake_page(void) {
    draw_background();
    fb_blend_rect(0, 0, ui_w, 28, C_WHITE, 220);
    fb_rect(0, 27, ui_w, 1, C_CARD_BORDER);
    fb_blend_rect(6, 2, 64, 24, C_ACCENT2, 255);
    fb_text_cn(12, 2, "返回", 1, C_TEXT);
    fb_text_cn(84, 2, "贪吃蛇", 1, C_TEXT);
    draw_card(20, 32, 520, 132, C_WHITE, 210);
    fb_rect(23, 33, 310, 123, 0xEAF7FF);
    for (int i = 0; i < snake_len; i++) {
        int x = 24 + snake_x[i] * SNAKE_CELL;
        int y = 34 + snake_y[i] * SNAKE_CELL;
        fb_rect(x + 1, y + 1, SNAKE_CELL - 2, SNAKE_CELL - 2,
                i == 0 ? C_TEXT : C_GREEN);
    }
    fb_disc(24 + snake_food_x * SNAKE_CELL + SNAKE_CELL / 2,
            34 + snake_food_y * SNAKE_CELL + SNAKE_CELL / 2, 4, C_DANGER);
    fb_text_cn(350, 40, "得分", 1, C_MUTED);
    char sc[24];
    snprintf(sc, sizeof sc, "%d", snake_score);
    fb_text(350, 70, sc, 3, C_TEXT);
    draw_button_cn(350, 105, 150, 32, "重新开始", C_ACCENT2);
    if (snake_over) {
        fb_blend_rect(23, 33, 310, 123, 0x0A2A40, 170);
        fb_text_cn(100, 70, "游戏结束", 1, C_WHITE);
    }
}
static void draw_tictactoe_page(void) {
    draw_background();
    fb_blend_rect(0, 0, ui_w, 28, C_WHITE, 220);
    fb_rect(0, 27, ui_w, 1, C_CARD_BORDER);
    fb_blend_rect(6, 2, 64, 24, C_ACCENT2, 255);
    fb_text_cn(12, 2, "返回", 1, C_TEXT);
    fb_text_cn(84, 2, "井字棋", 1, C_TEXT);
    draw_card(20, 32, 520, 132, C_WHITE, 210);
    for (int r = 0; r < 3; r++) {
        for (int c = 0; c < 3; c++) {
            int x = 30 + c * 39, y = 38 + r * 39;
            fb_rect(x, y, 36, 36, 0xEAF7FF);
            if (ttt[r][c] == 1) {
                fb_line(x + 8, y + 8, x + 28, y + 28, 2, C_ACCENT);
                fb_line(x + 28, y + 8, x + 8, y + 28, 2, C_ACCENT);
            } else if (ttt[r][c] == 2) {
                fb_disc(x + 18, y + 18, 11, C_DANGER);
                fb_disc(x + 18, y + 18, 8, 0xEAF7FF);
            }
        }
    }
    if (ttt_result == 1) fb_text_cn(195, 40, "你赢", 1, C_GREEN);
    else if (ttt_result == 2) fb_text_cn(195, 40, "你输", 1, C_DANGER);
    else if (ttt_result == 3) fb_text_cn(195, 40, "平局", 1, C_MUTED);
    else fb_text(205, 44, "X", 3, C_ACCENT);
    draw_button_cn(190, 105, 150, 32, "重新开始", C_ACCENT2);
}
static void draw_original_page(void) {
    int fd = open("/tmp/stockfb", O_RDONLY);
    if (fd >= 0) {
        size_t total = (size_t)fb_stride * (size_t)fb_h;
        unsigned char *buf = malloc(total * 2);
        size_t got = 0;
        if (buf) {
            while (got < total * 2) {
                ssize_t r = read(fd, buf + got, total * 2 - got);
                if (r <= 0) break;
                got += (size_t)r;
            }
        }
        close(fd);
        if (buf && got >= total) {
            int s0 = 0, s1 = 0;
            for (size_t i = 0; i + 1 < total; i += 2) {
                if (buf[i] | buf[i + 1]) s0++;
                if (got >= total * 2 && (buf[total + i] | buf[total + i + 1])) s1++;
            }
            unsigned char *src = (s1 > s0) ? buf + total : buf;
            char *dst = (char *)fb_base + (size_t)fb_yoff * (size_t)fb_stride;
            memcpy(dst, src, total);
        }
        free(buf);
        return;
    }
    draw_background();
    fb_text_cn_center(76, "原厂应用启动中", 1, C_TEXT);
}
static void draw_confirm(void) {
    fb_blend_rect(0, 0, ui_w, ui_h, 0x000000, 140);
    draw_card(110, 40, 340, 90, C_WHITE, 250);
    fb_text_cn_center(56, "重启?", 1, C_TEXT);
    fb_rect(180, 92, 90, 28, C_ACCENT);
    fb_rect(290, 92, 90, 28, 0xE8F4FD);
    fb_text_cn(200, 94, "确定", 1, C_TEXT);
    fb_text_cn(310, 94, "取消", 1, C_TEXT);
}
static void draw_message(void) {
    if (!ui_msg[0] || time(NULL) >= ui_msg_until) return;
    int w = fb_text_mixed_width(ui_msg);
    int x = (ui_w - w) / 2 - 12;
    int bw = w + 24;
    if (x < 0) x = 0;
    if (bw > ui_w) bw = ui_w;
    fb_blend_rect(x, 112, bw, 24, 0x0A2A40, 180);
    fb_text_mixed(x + 12, 116, ui_msg, C_WHITE);
}
static void fb_present(void) {
    if (!fb_base || fb_stride <= 0 || fb_h <= 0) return;
    size_t buf_bytes = (size_t)fb_stride * (size_t)fb_h;
    if (fb_virtual_h >= fb_h * 2 && fb_size >= buf_bytes * 2) {
        size_t src = (size_t)fb_yoff * (size_t)fb_stride;
        size_t dst = (size_t)((fb_yoff == 0) ? fb_h : 0) * (size_t)fb_stride;
        if (src + buf_bytes <= fb_size && dst + buf_bytes <= fb_size && src != dst)
            memcpy(fb_base + dst, fb_base + src, buf_bytes);
    }
    if (fb_fd >= 0) {
        struct fb_var_screeninfo v;
        memset(&v, 0, sizeof v);
        if (ioctl(fb_fd, FBIOGET_VSCREENINFO, &v) == 0) {
            v.yoffset = (unsigned int)fb_yoff;
            ioctl(fb_fd, FBIOPAN_DISPLAY, &v);
        }
    }
}
static void ui_render(void) {
    if (!fb_base || ui_suspended || screen_off) return;
    if (locked) {
        draw_lock_page();
        draw_message();
        fb_present();
        last_render_view = ui_view;
        return;
    }
    if (confirm_action) {
        if (ui_view == 0) draw_clock_page();
        else if (ui_view == 1) draw_apps_page();
        else if (ui_view == 2) draw_settings_page();
        else if (ui_view == 3) draw_file_page();
        else if (ui_view == 4) draw_music_page();
        else if (ui_view == 5) draw_wifi_page();
        else if (ui_view == 6) draw_kb_page();
        else if (ui_view == 7) draw_games_page();
        else if (ui_view == 8) draw_2048_page();
        else if (ui_view == 9) draw_snake_page();
        else if (ui_view == 10) draw_tictactoe_page();
        else if (ui_view == 11) draw_apps2_page();
        else if (ui_view == 13) draw_ai_page();
        else if (ui_view == 14) draw_store_page();
        else if (ui_view == 15) draw_pomodoro_page();
        else if (ui_view == 16) draw_ne_page();
        else if (ui_view == 17) draw_book_page();
        else if (ui_view == 18) draw_txt_page();
        else if (ui_view == 19) draw_sched_page();
        else draw_kb_page();
        draw_confirm();
        fb_present();
        return;
    }
    switch (ui_view) {
    case 0: draw_clock_page(); break;
    case 1: draw_apps_page(); break;
    case 2: draw_settings_page(); break;
    case 3: draw_file_page(); break;
    case 4: draw_music_page(); break;
    case 5: draw_wifi_page(); break;
    case 6: draw_kb_page(); break;
    case 7: draw_games_page(); break;
    case 8: draw_2048_page(); break;
    case 9: draw_snake_page(); break;
    case 10: draw_tictactoe_page(); break;
    case 11: draw_apps2_page(); break;
    case 12: draw_original_page(); break;
    case 13: draw_ai_page(); break;
    case 14: draw_store_page(); break;
    case 15: draw_pomodoro_page(); break;
    case 16: draw_ne_page(); break;
    case 17: draw_book_page(); break;
    case 18: draw_txt_page(); break;
    case 19: draw_sched_page(); break;
    case 21: draw_control_center(); break;
    case 22: draw_dice_page(); break;
    case 23: draw_rps_page(); break;
    case 24: draw_mole_page(); break;
    case 25: draw_img_page(); break;
    case 26: draw_term_page(); break;
    case 27: draw_am_page(); break;
    case 29: draw_widgets_page(); break;
    default: draw_web_page(); break;
    }
    draw_message();
    size_t bytes = (size_t)fb_stride * (size_t)fb_h;
    int animate = fb_rot && last_render_view >= 0 &&
                   (last_render_view != ui_view || anim_force) &&
                   ui_view != 12 && last_render_view != 12;
    if (animate && fb_stride > 0 && fb_h > 0) {
        if (!ui_prev_frame) ui_prev_frame = malloc(bytes);
        if (!ui_anim_new) ui_anim_new = malloc(bytes);
        if (ui_prev_frame && ui_anim_new) {
            unsigned char *dst = fb_base + (size_t)fb_yoff * (size_t)fb_stride;
            memcpy(ui_anim_new, dst, bytes);
            int mode = anim_mode;
            anim_mode = 0;
            anim_force = 0;
            int w = ui_w;
            int rows = fb_h;
            int N = 6;
            for (int i = 1; i <= N; i++) {
                if (mode == 1 || mode == 2) {
                    int k = (ui_h * i) / N;
                    for (int r = 0; r < rows; r++) {
                        unsigned char *drow = dst + (size_t)r * fb_stride;
                        const unsigned char *orow =
                            ui_prev_frame + (size_t)r * fb_stride;
                        const unsigned char *nrow =
                            ui_anim_new + (size_t)r * fb_stride;
                        if (mode == 1) {
                            memcpy(drow, nrow, (size_t)k * 2);
                            memcpy(drow + k * 2, orow + k * 2, (size_t)(ui_h - k) * 2);
                        } else {
                            memcpy(drow, orow, (size_t)(ui_h - k) * 2);
                            memcpy(drow + (ui_h - k) * 2, nrow, (size_t)k * 2);
                        }
                    }
                } else if (mode == 3) {
                    int k = (w * i) / N;
                    for (int r = 0; r < rows; r++) {
                        int x = rows - 1 - r;
                        const unsigned char *src =
                            (x < k) ? (ui_anim_new + (size_t)r * (size_t)fb_stride)
                                    : (ui_prev_frame + (size_t)r * (size_t)fb_stride);
                        memcpy(dst + (size_t)r * fb_stride, src, (size_t)fb_stride);
                    }
                } else {
                    int dx = w - (w * i) / N;
                    for (int r = 0; r < rows; r++) {
                        int x = rows - 1 - r;
                        const unsigned char *src;
                        if (x < dx) {
                            src = ui_prev_frame + (size_t)r * (size_t)fb_stride;
                        } else {
                            int r2 = r + dx;
                            if (r2 >= rows) r2 = rows - 1;
                            src = ui_anim_new + (size_t)r2 * (size_t)fb_stride;
                        }
                        memcpy(dst + (size_t)r * fb_stride, src, (size_t)fb_stride);
                    }
                }
                fb_present();
                usleep(16000);
            }
            memcpy(dst, ui_anim_new, bytes);
        }
    } else {
        anim_mode = 0;
        anim_force = 0;
    }
    last_render_view = ui_view;
    fb_present();
    if (!ui_prev_frame && fb_stride > 0 && fb_h > 0) ui_prev_frame = malloc(bytes);
    if (ui_prev_frame && fb_stride > 0 && fb_h > 0)
        memcpy(ui_prev_frame, fb_base + (size_t)fb_yoff * (size_t)fb_stride, bytes);
}
static int fb_init(void) {
    if (getenv("PANEL_NOFB")) {
        logmsg("fb disabled by env");
        return -1;
    }
    fb_fd = open("/dev/fb0", O_RDWR);
    if (fb_fd < 0) {
        logmsg("fb open failed: %s", strerror(errno));
        return -1;
    }
    struct fb_var_screeninfo v;
    struct fb_fix_screeninfo f;
    memset(&v, 0, sizeof v);
    memset(&f, 0, sizeof f);
    if (ioctl(fb_fd, FBIOGET_VSCREENINFO, &v) < 0 ||
        ioctl(fb_fd, FBIOGET_FSCREENINFO, &f) < 0) {
        logmsg("fb ioctl failed");
        return -1;
    }
    fb_w = (int)v.xres;
    fb_h = (int)v.yres;
    fb_bpp = (int)v.bits_per_pixel;
    fb_stride = (int)f.line_length;
    fb_yoff = (int)v.yoffset;
    fb_virtual_h = (int)v.yres_virtual;
    fb_size = (size_t)f.smem_len;
    fb_rot = (fb_w < fb_h) ? 1 : 0;
    if (getenv("PANEL_NOROT")) fb_rot = 0;
    if (fb_rot) {
        ui_w = fb_h;
        ui_h = fb_w;
    } else {
        ui_w = fb_w;
        ui_h = fb_h;
    }
    fb_base = mmap(NULL, fb_size, PROT_READ | PROT_WRITE, MAP_SHARED, fb_fd, 0);
    if (fb_base == MAP_FAILED) {
        fb_base = NULL;
        logmsg("fb mmap failed");
        return -1;
    }
    logmsg("fb %dx%d %dbpp stride=%d vmem=%zu rot=%d ui=%dx%d yoff=%d vh=%d",
           fb_w, fb_h, fb_bpp, fb_stride, fb_size, fb_rot, ui_w, ui_h,
           fb_yoff, fb_virtual_h);
    return 0;
}

/* ---------- child process / audio ---------- */
static void stop_child(pid_t *pid) {
    if (*pid > 0) {
        kill(-*pid, SIGTERM);
        kill(*pid, SIGTERM);
        *pid = -1;
    }
}
static void stop_play(void) {
    stop_child(&play_pid);
    play_name[0] = 0;
    dirty = 1;
}
static void play_file(const char *path) {
    const char *dot = strrchr(path, '.');
    if (dot && !strcasecmp(dot, ".wav")) {
        execlp("aplay", "aplay", "-q", path, (char *)NULL);
        _exit(127);
    }
    FILE *f = fopen(path, "rb");
    if (!f) _exit(1);
    mp3dec_t dec;
    mp3dec_init(&dec);
    static unsigned char inbuf[65536];
    size_t have = 0;
    int eof = 0;
    FILE *p = NULL;
    for (;;) {
        if (!eof && have < sizeof(inbuf)) {
            size_t n = fread(inbuf + have, 1, sizeof(inbuf) - have, f);
            if (n > 0) have += n;
            else eof = 1;
        }
        size_t off = 0;
        while (off < have) {
            mp3dec_frame_info_t info;
            mp3d_sample_t pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];
            int samples = mp3dec_decode_frame(&dec, inbuf + off,
                                              (int)(have - off), pcm, &info);
            if (info.frame_bytes <= 0) break;
            off += (size_t)info.frame_bytes;
            if (samples > 0) {
                if (!p) {
                    char cmd[160];
                    snprintf(cmd, sizeof cmd,
                             "aplay -q -t raw -f S16_LE -r %d -c %d -",
                             info.hz, info.channels);
                    p = popen(cmd, "w");
                    if (!p) {
                        fclose(f);
                        _exit(2);
                    }
                }
                size_t fpcm = (size_t)samples * (size_t)info.channels;
                if (fwrite(pcm, sizeof(int16_t), fpcm, p) != fpcm) {
                    if (p) pclose(p);
                    fclose(f);
                    _exit(3);
                }
            }
        }
        if (off > 0) {
            memmove(inbuf, inbuf + off, have - off);
            have -= off;
        }
        if (eof) {
            if (have == 0 || off == 0) break;
        } else if (off == 0 && have == sizeof(inbuf)) {
            size_t drop = 4096;
            if (drop > have) drop = have;
            memmove(inbuf, inbuf + drop, have - drop);
            have -= drop;
        }
    }
    if (p) pclose(p);
    fclose(f);
}
static int start_playback(const char *path, const char *name, int client_fd) {
    stop_play();
    pid_t p = fork();
    if (p < 0) return -1;
    if (p == 0) {
        setpgid(0, 0);
        signal(SIGTERM, SIG_DFL);
        signal(SIGINT, SIG_DFL);
        signal(SIGPIPE, SIG_IGN);
        if (listen_fd >= 0) close(listen_fd);
        if (client_fd >= 0) close(client_fd);
        if (fb_fd >= 0) close(fb_fd);
        if (wd_fd >= 0) close(wd_fd);
        play_file(path);
        _exit(0);
    }
    setpgid(p, p);
    play_pid = p;
    strncpy(play_name, name, sizeof(play_name) - 1);
    play_name[sizeof(play_name) - 1] = 0;
    dirty = 1;
    logmsg("play start pid=%d name=%s", (int)p, name);
    return 0;
}

/* ---------- dict app ---------- */
static int app_path_id(const char *id, char *out, size_t n) {
    char ver[64] = "";
    char cp[PATH_MAX];
    snprintf(cp, sizeof cp, ROOT "/apps/%s/current", id);
    FILE *f = fopen(cp, "r");
    if (f) {
        if (fgets(ver, sizeof ver, f)) {
            char *p = ver;
            while (*p == '\n' || *p == '\r' || *p == ' ' || *p == '\t') p++;
            char *e = p + strlen(p);
            while (e > p && (e[-1] == '\n' || e[-1] == '\r' || e[-1] == ' ' || e[-1] == '\t'))
                *--e = 0;
            memmove(ver, p, strlen(p) + 1);
        }
        fclose(f);
    }
    if (ver[0]) snprintf(out, n, "%s/apps/%s/%s/app", ROOT, id, ver);
    else snprintf(out, n, "%s/apps/%s/1.0.2/app", ROOT, id);
    return access(out, X_OK) == 0 ? 0 : -1;
}
static void app_order_load(void) {
    app_order_count = 0;
    FILE *f = fopen(ROOT "/config/app_order", "r");
    if (!f) return;
    char line[80];
    while (app_order_count < MAX_APP_ENTRIES && fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!line[0]) continue;
        snprintf(app_order[app_order_count], sizeof app_order[0], "%s", line);
        app_order_count++;
    }
    fclose(f);
}
static void app_list_scan(void) {
    app_count = 0;
    DIR *d = opendir(ROOT "/apps");
    if (!d) return;
    struct dirent *de;
    while ((de = readdir(d)) && app_count < MAX_APP_ENTRIES) {
        if (de->d_name[0] == '.') continue;
        char id[64];
        snprintf(id, sizeof id, "%s", de->d_name);
        char app[PATH_MAX];
        if (app_path_id(id, app, sizeof app) != 0) continue;
        char mp[PATH_MAX];
        snprintf(mp, sizeof mp, ROOT "/apps/%s/manifest.json", id);
        char name[64] = "";
        FILE *f = fopen(mp, "rb");
        if (f) {
            fseek(f, 0, SEEK_END);
            long sz = ftell(f);
            fseek(f, 0, SEEK_SET);
            if (sz > 0 && sz < 256 * 1024) {
                char *buf = malloc((size_t)sz + 1);
                if (buf) {
                    size_t got = fread(buf, 1, (size_t)sz, f);
                    buf[got] = 0;
                    store_json_str(buf, got, "name", name, sizeof name);
                    free(buf);
                }
            }
            fclose(f);
        }
        if (!name[0]) snprintf(name, sizeof name, "%s", id);
        AppEntry *e = &app_list[app_count++];
        snprintf(e->id, sizeof e->id, "%s", id);
        snprintf(e->name, sizeof e->name, "%s", name);
    }
    closedir(d);
    for (int i = 0; i < app_count; i++)
        for (int j = i + 1; j < app_count; j++)
            if (strcmp(app_list[j].id, app_list[i].id) < 0) {
                AppEntry t = app_list[i];
                app_list[i] = app_list[j];
                app_list[j] = t;
            }
    app_order_load();
    if (app_order_count > 0) {
        AppEntry tmp[MAX_APP_ENTRIES];
        int tc = 0;
        for (int oi = 0; oi < app_order_count && tc < MAX_APP_ENTRIES; oi++) {
            for (int i = 0; i < app_count; i++) {
                if (strcmp(app_list[i].id, app_order[oi]) != 0) continue;
                int used = 0;
                for (int k = 0; k < tc; k++)
                    if (!strcmp(tmp[k].id, app_list[i].id)) { used = 1; break; }
                if (!used) tmp[tc++] = app_list[i];
                break;
            }
        }
        for (int i = 0; i < app_count && tc < MAX_APP_ENTRIES; i++) {
            int used = 0;
            for (int k = 0; k < tc; k++)
                if (!strcmp(tmp[k].id, app_list[i].id)) { used = 1; break; }
            if (!used) tmp[tc++] = app_list[i];
        }
        app_count = tc;
        memcpy(app_list, tmp, sizeof(AppEntry) * (size_t)app_count);
    }
    if (app_page >= apps_page_count()) app_page = 0;
    logmsg("apps scan count=%d", app_count);
}
static int dict_app_path(char *out, size_t n) {
    return app_path_id("dict", out, n);
}
static void ensure_dict_data(const char *appdir) {
    char src[PATH_MAX], dst[PATH_MAX];
    mkdir(ROOT "/apps/dict/data", 0755);
    snprintf(src, sizeof src, "%s/dict.dat", appdir);
    snprintf(dst, sizeof dst, ROOT "/apps/dict/data/dict.dat");
    if (access(dst, F_OK) == 0) return;
    if (access(src, R_OK) != 0) return;
    int in = open(src, O_RDONLY);
    if (in < 0) return;
    int out = open(dst, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (out < 0) {
        close(in);
        return;
    }
    char buf[65536];
    ssize_t n;
    while ((n = read(in, buf, sizeof buf)) > 0) {
        ssize_t off = 0;
        while (off < n) {
            ssize_t w = write(out, buf + off, (size_t)(n - off));
            if (w <= 0) break;
            off += w;
        }
        wd_feed();
    }
    fsync(out);
    close(out);
    close(in);
}
static void set_white_leds(int on) {
    const char *paths[2] = {
        "/sys/class/leds/white_led/brightness",
        "/sys/class/leds/white_led_2/brightness"
    };
    for (int i = 0; i < 2; i++) {
        int fd = open(paths[i], O_WRONLY);
        if (fd >= 0) {
            const char *v = on ? "255" : "0";
            ssize_t n = write(fd, v, strlen(v));
            (void)n;
            close(fd);
        }
    }
    logmsg("white leds %s", on ? "on" : "off");
}
static int launch_app_id(const char *id, int client_fd) {
    if (dict_pid > 0) return 0;
    char app[PATH_MAX];
    if (app_path_id(id, app, sizeof app) != 0) return -1;
    char appdir[PATH_MAX];
    strncpy(appdir, app, sizeof appdir - 1);
    appdir[sizeof appdir - 1] = 0;
    char *slash = strrchr(appdir, '/');
    if (!slash) return -1;
    *slash = 0;
    int is_dict = strcmp(id, "dict") == 0;
    if (is_dict) ensure_dict_data(appdir);
    stop_play();
    pid_t p = fork();
    if (p < 0) return -1;
    if (p == 0) {
        setpgid(0, 0);
        signal(SIGTERM, SIG_DFL);
        signal(SIGINT, SIG_DFL);
        signal(SIGPIPE, SIG_DFL);
        if (listen_fd >= 0) close(listen_fd);
        if (client_fd >= 0) close(client_fd);
        if (fb_fd >= 0) close(fb_fd);
        if (chdir(appdir) != 0) _exit(126);
        setenv("PATH", "/sbin:/usr/sbin:/bin:/usr/bin", 1);
        setenv("PANEL_VERSION", "0.7.0", 1);
        const char *logp = is_dict ? ROOT "/logs/dict.log" : ROOT "/logs/app.log";
        int lf = open(logp, O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (lf >= 0) {
            dup2(lf, 1);
            dup2(lf, 2);
            if (lf > 2) close(lf);
        }
        int dn = open("/dev/null", O_RDONLY);
        if (dn >= 0) {
            dup2(dn, 0);
            if (dn > 0) close(dn);
        }
        execl(app, "app", (char *)NULL);
        _exit(127);
    }
    setpgid(p, p);
    /* Hand touch + side keys to the foreground app.  The hidden stock app
       stays blocked because /tmp/stock_input_enabled is still 0. */
    app_input_release(1);
    dict_pid = p;
    strncpy(fg_app_id, id, sizeof(fg_app_id) - 1);
    fg_app_id[sizeof(fg_app_id) - 1] = 0;
    set_white_leds(is_dict ? 1 : (flash_on ? 1 : 0));
    ui_suspended = 1;
    suspend_touch_down = 0;
    suspend_touch_ms = 0;
    touch_slot = 0;
    dirty = 1;
    logmsg("app start id=%s pid=%d app=%s", id, (int)p, app);
    return 0;
}
static int launch_dict(int client_fd) {
    return launch_app_id("dict", client_fd);
}
static void stop_stock(void) {
    if (stock_pid > 0) {
        pid_t p = stock_pid;
        logmsg("stock stop pid=%d", (int)p);
        kill(-p, SIGTERM);
        kill(p, SIGTERM);
        usleep(200000);
        kill(-p, SIGKILL);
        kill(p, SIGKILL);
        waitpid(p, NULL, WNOHANG);
    }
    stock_pid = -1;
    dirty = 1;
}
static void stock_start(void) {
    if (stock_pid > 0) return;
    pid_t p = fork();
    if (p < 0) return;
    if (p == 0) {
        setpgid(0, 0);
        signal(SIGTERM, SIG_DFL);
        signal(SIGINT, SIG_DFL);
        signal(SIGPIPE, SIG_DFL);
        if (listen_fd >= 0) close(listen_fd);
        if (fb_fd >= 0) close(fb_fd);
        if (chdir("/mnt/userapp") != 0) _exit(126);
        setenv("PATH", "/sbin:/usr/sbin:/bin:/usr/bin", 1);
        setenv("LD_PRELOAD", "/sys_data/panel/libhidefb.so", 1);
        int lf = open(ROOT "/logs/stock.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (lf >= 0) {
            dup2(lf, 1);
            dup2(lf, 2);
            if (lf > 2) close(lf);
        }
        int dn = open("/dev/null", O_RDONLY);
        if (dn >= 0) {
            dup2(dn, 0);
            if (dn > 0) close(dn);
        }
        execl("/mnt/userapp/guliteos_test", "guliteos_test", (char *)NULL);
        _exit(127);
    }
    setpgid(p, p);
    stock_pid = p;
    last_stock_render = 0;
    dirty = 1;
    logmsg("stock start pid=%d", (int)p);
}
static void open_original(void) {
    if (stock_pid <= 0) stock_start();
    input_grab(0);
    ui_view = 12;
    dirty = 1;
}
static void stop_dict(void) {
    if (dict_pid > 0) {
        pid_t p = dict_pid;
        logmsg("dict stop pid=%d", (int)p);
        kill(-p, SIGTERM);
        kill(p, SIGTERM);
        for (int i = 0; i < 20; i++) {
            int st;
            pid_t r = waitpid(p, &st, WNOHANG);
            if (r == p || r < 0) break;
            wd_feed();
            usleep(50000);
        }
        int st;
        if (waitpid(p, &st, WNOHANG) == 0) {
            kill(-p, SIGKILL);
            kill(p, SIGKILL);
            waitpid(p, &st, WNOHANG);
        }
    }
    dict_pid = -1;
    set_white_leds(flash_on ? 1 : 0);
    fg_app_id[0] = 0;
    ui_suspended = 0;
    suspend_touch_down = 0;
    suspend_touch_ms = 0;
    touch_slot = 0;
    app_input_release(0);
    dirty = 1;
}
static char *ai_read_file(const char *path, size_t *outlen) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n < 0 || n > 1024 * 1024) { fclose(f); return NULL; }
    char *p = malloc((size_t)n + 1);
    if (!p) { fclose(f); return NULL; }
    size_t got = fread(p, 1, (size_t)n, f);
    fclose(f);
    p[got] = 0;
    if (outlen) *outlen = got;
    return p;
}
static void ai_json_escape(const char *in, char *out, size_t cap) {
    size_t o = 0;
    for (const unsigned char *p = (const unsigned char *)in; *p && o + 8 < cap; p++) {
        unsigned char c = *p;
        if (c == '"' || c == '\\') { out[o++] = '\\'; out[o++] = (char)c; }
        else if (c == '\n') { out[o++] = '\\'; out[o++] = 'n'; }
        else if (c == '\r') { out[o++] = '\\'; out[o++] = 'r'; }
        else if (c == '\t') { out[o++] = '\\'; out[o++] = 't'; }
        else if (c < 0x20) { o += (size_t)snprintf(out + o, cap - o, "\\u%04x", c); }
        else out[o++] = (char)c;
    }
    out[o] = 0;
}
static int ai_hex(int c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
static void ai_put_utf8(char *out, size_t cap, size_t *o, unsigned cp) {
    if (*o + 4 >= cap) return;
    if (cp < 0x80) out[(*o)++] = (char)cp;
    else if (cp < 0x800) {
        out[(*o)++] = (char)(0xC0 | (cp >> 6));
        out[(*o)++] = (char)(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        out[(*o)++] = (char)(0xE0 | (cp >> 12));
        out[(*o)++] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[(*o)++] = (char)(0x80 | (cp & 0x3F));
    } else {
        out[(*o)++] = (char)(0xF0 | (cp >> 18));
        out[(*o)++] = (char)(0x80 | ((cp >> 12) & 0x3F));
        out[(*o)++] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[(*o)++] = (char)(0x80 | (cp & 0x3F));
    }
}
static void ai_unescape_json(const char *s, size_t n, char *out, size_t cap) {
    size_t i = 0, o = 0;
    while (i < n && o + 4 < cap) {
        unsigned char c = (unsigned char)s[i++];
        if (c != '\\' || i >= n) { out[o++] = (char)c; continue; }
        char e = s[i++];
        if (e == '"' || e == '\\' || e == '/') out[o++] = e;
        else if (e == 'n') out[o++] = '\n';
        else if (e == 'r') out[o++] = '\r';
        else if (e == 't') out[o++] = '\t';
        else if (e == 'b') out[o++] = '\b';
        else if (e == 'f') out[o++] = '\f';
        else if (e == 'u' && i + 4 <= n) {
            unsigned cp = 0;
            int ok = 1;
            for (int k = 0; k < 4; k++) {
                int h = ai_hex((unsigned char)s[i + (size_t)k]);
                if (h < 0) { ok = 0; break; }
                cp = cp * 16 + (unsigned)h;
            }
            i += 4;
            if (ok && cp >= 0xD800 && cp <= 0xDBFF && i + 6 <= n &&
                s[i] == '\\' && s[i + 1] == 'u') {
                unsigned lo = 0;
                ok = 1;
                for (int k = 0; k < 4; k++) {
                    int h = ai_hex((unsigned char)s[i + 2 + (size_t)k]);
                    if (h < 0) { ok = 0; break; }
                    lo = lo * 16 + (unsigned)h;
                }
                if (ok && lo >= 0xDC00 && lo <= 0xDFFF) {
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    i += 6;
                }
            }
            if (ok) ai_put_utf8(out, cap, &o, cp);
        } else out[o++] = e;
    }
    out[o] = 0;
}
static void ai_parse_response(void) {
    ai_loading = 0;
    ai_pid = -1;
    size_t len = 0;
    char *resp = ai_read_file("/tmp/pen_ai_resp", &len);
    ai_answer[0] = 0;
    if (!resp || len == 0) {
        snprintf(ai_status, sizeof ai_status, "请求失败：没有响应");
        free(resp);
        dirty = 1;
        return;
    }
    const char *markers[] = {"\"content\":\"", "\"reasoning_content\":\"", "\"message\":\""};
    const char *q = NULL;
    const char *used = NULL;
    for (int m = 0; m < 3 && !q; m++) {
        const char *t = strstr(resp, markers[m]);
        if (t) {
            const char *body = t + strlen(markers[m]);
            const char *end = body;
            while (*end && *end != '"') {
                if (*end == '\\' && end[1]) end += 2;
                else end++;
            }
            if (end > body || m < 2) { q = body; used = markers[m]; break; }
        }
    }
    if (!q) {
        snprintf(ai_status, sizeof ai_status, "请求失败：无法解析响应");
        free(resp);
        dirty = 1;
        return;
    }
    const char *end = q;
    while (*end && *end != '"') {
        if (*end == '\\' && end[1]) end += 2;
        else end++;
    }
    ai_unescape_json(q, (size_t)(end - q), ai_answer, sizeof ai_answer);
    if (ai_answer[0]) snprintf(ai_status, sizeof ai_status, "回答完成");
    else snprintf(ai_status, sizeof ai_status, "没有返回内容");
    free(resp);
    dirty = 1;
    logmsg("ai done: %s", ai_status);
}
static void ai_send(void) {
    if (ai_loading) return;
    if (!ai_key[0]) {
        snprintf(ai_status, sizeof ai_status, "请先在网页设置中填写 API Key");
        dirty = 1;
        return;
    }
    if (!ai_prompt[0]) {
        snprintf(ai_status, sizeof ai_status, "请先输入问题");
        dirty = 1;
        return;
    }
    char user[3072];
    char sys[512];
    ai_json_escape(ai_prompt, user, sizeof user);
    ai_json_escape("你是一个简洁、准确的中文助手。请直接回答问题，必要时分点说明。",
                   sys, sizeof sys);
    char body[8192];
    snprintf(body, sizeof body,
             "{\"model\":\"%s\",\"messages\":[{\"role\":\"system\",\"content\":\"%s\"},"
             "{\"role\":\"user\",\"content\":\"%s\"}],\"stream\":false}",
             ai_model[0] ? ai_model : "deepseek-chat", sys, user);
    FILE *f = fopen("/tmp/pen_ai_req.json", "wb");
    if (f) { fwrite(body, 1, strlen(body), f); fclose(f); }
    f = fopen("/tmp/pen_ai_key", "wb");
    if (f) { fwrite(ai_key, 1, strlen(ai_key), f); fclose(f); }
    unlink("/tmp/pen_ai_resp");
    pid_t p = fork();
    if (p < 0) {
        snprintf(ai_status, sizeof ai_status, "启动失败");
        dirty = 1;
        return;
    }
    if (p == 0) {
        setpgid(0, 0);
        signal(SIGTERM, SIG_DFL);
        signal(SIGINT, SIG_DFL);
        signal(SIGPIPE, SIG_DFL);
        if (listen_fd >= 0) close(listen_fd);
        if (fb_fd >= 0) close(fb_fd);
        int lf = open(ROOT "/logs/ai.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (lf >= 0) {
            dup2(lf, 1);
            dup2(lf, 2);
            if (lf > 2) close(lf);
        }
        int dn = open("/dev/null", O_RDONLY);
        if (dn >= 0) {
            dup2(dn, 0);
            if (dn > 0) close(dn);
        }
        execl(ROOT "/ai_helper", "ai_helper", "/tmp/pen_ai_req.json",
              "/tmp/pen_ai_key", "/tmp/pen_ai_resp", (char *)NULL);
        _exit(127);
    }
    setpgid(p, p);
    ai_pid = p;
    ai_loading = 1;
    ai_answer[0] = 0;
    snprintf(ai_status, sizeof ai_status, "正在思考...");
    dirty = 1;
    logmsg("ai start pid=%d model=%s", (int)p, ai_model);
}
static void stop_ai(void) {
    if (ai_pid > 0) {
        kill(-ai_pid, SIGTERM);
        kill(ai_pid, SIGTERM);
        usleep(100000);
        kill(-ai_pid, SIGKILL);
        kill(ai_pid, SIGKILL);
        waitpid(ai_pid, NULL, WNOHANG);
    }
    ai_pid = -1;
    ai_loading = 0;
}

/* ---------- weather (wttr.in) ---------- */
static void weather_parse_file(void) {
    size_t got = 0;
    char *buf = ai_read_file("/tmp/pen_weather.txt", &got);
    if (!buf) return;
    char *e = buf + strlen(buf);
    while (e > buf && (e[-1] == '\n' || e[-1] == '\r' || e[-1] == ' ')) *--e = 0;
    if (!*buf) {
        free(buf);
        return;
    }
    snprintf(weather_raw, sizeof weather_raw, "%s", buf);
    char tmp[192];
    snprintf(tmp, sizeof tmp, "%s", buf);
    char *p1 = strchr(tmp, ':');
    char *p2 = p1 ? strchr(p1 + 1, ':') : NULL;
    char *p3 = p2 ? strchr(p2 + 1, ':') : NULL;
    if (p2) *p2 = 0;
    if (p3) *p3 = 0;
    const char *loc = tmp;
    const char *cond = p1 ? p1 + 1 : "";
    const char *temp = p2 ? p2 + 1 : "";
    char disp[96];
    int dl = 0;
    for (const char *s = loc; *s && *s != ',' && dl < 20; s++)
        if ((unsigned char)*s >= 0x20 && (unsigned char)*s < 0x7f) disp[dl++] = *s;
    disp[dl++] = ' ';
    for (const char *s = temp; *s && dl < (int)sizeof disp - 4; s++) {
        unsigned char c = (unsigned char)*s;
        if (c >= 0x20 && c < 0x7f) disp[dl++] = (char)c;
    }
    disp[dl++] = ' ';
    for (const char *s = cond; *s && dl < (int)sizeof disp - 1; s++)
        if ((unsigned char)*s >= 0x20 && (unsigned char)*s < 0x7f) disp[dl++] = *s;
    disp[dl] = 0;
    snprintf(weather_text, sizeof weather_text, "%s", disp);
    {
        const char *cnc = "多云";
        if (strstr(cond, "Sunny") || strstr(cond, "Clear")) cnc = "晴";
        else if (strstr(cond, "Partly")) cnc = "多云";
        else if (strstr(cond, "Overcast")) cnc = "阴";
        else if (strstr(cond, "Cloudy")) cnc = "多云";
        else if (strstr(cond, "Smoky") || strstr(cond, "haze") || strstr(cond, "Haze")) cnc = "霾";
        else if (strstr(cond, "Mist")) cnc = "薄雾";
        else if (strstr(cond, "Fog")) cnc = "雾";
        else if (strstr(cond, "Heavy rain")) cnc = "大雨";
        else if (strstr(cond, "Light rain") || strstr(cond, "Patchy rain")) cnc = "小雨";
        else if (strstr(cond, "rain") || strstr(cond, "Rain")) cnc = "雨";
        else if (strstr(cond, "Thunder")) cnc = "雷阵雨";
        else if (strstr(cond, "snow") || strstr(cond, "Snow")) cnc = "雪";
        else if (strstr(cond, "Windy")) cnc = "大风";
        else if (strstr(cond, "Drizzle") || strstr(cond, "drizzle")) cnc = "毛毛雨";
        char tbuf[16];
        int tl = 0;
        for (const char *s2 = temp; *s2 && tl < 12; s2++) {
            unsigned char c = (unsigned char)*s2;
            if (c >= 0x20 && c < 0x7f) tbuf[tl++] = (char)c;
        }
        tbuf[tl] = 0;
        snprintf(weather_cn, sizeof weather_cn, "%s %s", cnc, tbuf);
    }
    free(buf);
    dirty = 1;
}
static void weather_fetch(void) {
    if (weather_pid > 0 || weather_loading) return;
    weather_last = time(NULL);
    unlink("/tmp/pen_weather.txt");
    pid_t p = fork();
    if (p < 0) return;
    if (p == 0) {
        setpgid(0, 0);
        signal(SIGTERM, SIG_DFL);
        signal(SIGINT, SIG_DFL);
        signal(SIGPIPE, SIG_DFL);
        if (listen_fd >= 0) close(listen_fd);
        if (touch_fd >= 0) close(touch_fd);
        if (key_fd0 >= 0) close(key_fd0);
        if (key_fd3 >= 0) close(key_fd3);
        if (fb_fd >= 0) close(fb_fd);
        int lf = open(ROOT "/logs/weather.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (lf >= 0) {
            dup2(lf, 1);
            dup2(lf, 2);
            if (lf > 2) close(lf);
        }
        int dn = open("/dev/null", O_RDONLY);
        if (dn >= 0) {
            dup2(dn, 0);
            if (dn > 0) close(dn);
        }
        execl(ROOT "/store_get", "store_get", "https://wttr.in/?format=%l:%C:%t:%f",
              "/tmp/pen_weather.txt", (char *)NULL);
        _exit(127);
    }
    setpgid(p, p);
    weather_pid = p;
    weather_loading = 1;
}

/* ---------- custom store logic ---------- */
static const char *store_json_field(const char *obj, size_t len, const char *key) {
    char pat[96];
    int pn = snprintf(pat, sizeof pat, "\"%s\"", key);
    if (pn <= 0 || pn >= (int)sizeof pat) return NULL;
    size_t kl = (size_t)pn;
    if (kl > len) return NULL;
    for (size_t i = 0; i + kl <= len; i++) {
        if (memcmp(obj + i, pat, kl) != 0) continue;
        const char *p = obj + i + kl;
        const char *end = obj + len;
        while (p < end && isspace((unsigned char)*p)) p++;
        if (p < end && *p == ':') {
            p++;
            while (p < end && isspace((unsigned char)*p)) p++;
            return p;
        }
    }
    return NULL;
}
static int store_json_str(const char *obj, size_t len, const char *key,
                          char *out, size_t cap) {
    const char *v = store_json_field(obj, len, key);
    if (!v || *v != '"') return -1;
    const char *s = v + 1;
    const char *e = s;
    const char *end = obj + len;
    while (e < end) {
        if (*e == '\\') { e += 2; continue; }
        if (*e == '"') break;
        e++;
    }
    if (e >= end) return -1;
    ai_unescape_json(s, (size_t)(e - s), out, cap);
    return 0;
}
static long long store_json_num(const char *obj, size_t len, const char *key) {
    const char *v = store_json_field(obj, len, key);
    if (!v) return 0;
    return strtoll(v, NULL, 10);
}
static void store_rebuild(void) {
    store_count = 0;
    for (int i = 0; i < store_xs_count && store_count < MAX_STORE_APPS; i++)
        store_apps[store_count++] = store_xs_apps[i];
    for (int i = 0; i < store_gh_count && store_count < MAX_STORE_APPS; i++)
        store_apps[store_count++] = store_gh_apps[i];
    if (store_page >= store_page_count()) store_page = 0;
}
static int store_parse_file_src(const char *path, int src) {
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > 1024 * 1024) {
        fclose(f);
        return -1;
    }
    char *buf = malloc((size_t)sz + 1);
    if (!buf) {
        fclose(f);
        return -1;
    }
    size_t got = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[got] = 0;
    StoreApp *dst = src == STORE_SRC_GH ? store_gh_apps : store_xs_apps;
    int *dst_count = src == STORE_SRC_GH ? &store_gh_count : &store_xs_count;
    int old = *dst_count;
    *dst_count = 0;
    const char *apps = strstr(buf, "\"apps\"");
    const char *p = apps ? strchr(apps, '[') : NULL;
    if (!p) {
        free(buf);
        *dst_count = old;
        return -1;
    }
    p++;
    const char *end = buf + got;
    while (p < end && *dst_count < MAX_STORE_SRC_APPS) {
        while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r' ||
                           *p == ','))
            p++;
        if (p >= end || *p == ']') break;
        if (*p != '{') {
            p++;
            continue;
        }
        const char *obj = p;
        int depth = 0, instr = 0;
        const char *q = p;
        for (; q < end; q++) {
            if (instr) {
                if (*q == '\\') {
                    q++;
                    if (q >= end) break;
                    continue;
                }
                if (*q == '"') instr = 0;
            } else if (*q == '"') {
                instr = 1;
            } else if (*q == '{') {
                depth++;
            } else if (*q == '}') {
                depth--;
                if (depth == 0) {
                    q++;
                    break;
                }
            }
        }
        if (q > end) q = end;
        size_t olen = (size_t)(q - obj);
        StoreApp *a = &dst[*dst_count];
        memset(a, 0, sizeof *a);
        if (store_json_str(obj, olen, "id", a->id, sizeof a->id) == 0 && a->id[0]) {
            store_json_str(obj, olen, "name", a->name, sizeof a->name);
            store_json_str(obj, olen, "summary", a->summary, sizeof a->summary);
            store_json_str(obj, olen, "category", a->category, sizeof a->category);
            store_json_str(obj, olen, "latestVersion", a->version, sizeof a->version);
            store_json_str(obj, olen, "minPanelVersion", a->minver, sizeof a->minver);
            store_json_str(obj, olen, "downloadUrl", a->download, sizeof a->download);
            store_json_str(obj, olen, "sha256", a->sha256, sizeof a->sha256);
            a->size = store_json_num(obj, olen, "size");
            a->source = src;
            (*dst_count)++;
        }
        p = q;
    }
    free(buf);
    store_rebuild();
    store_loaded = 1;
    logmsg("store catalog src=%d apps=%d", src, *dst_count);
    return *dst_count;
}
static int store_parse_file(const char *path) {
    return store_parse_file_src(path, STORE_SRC_XS);
}
static void store_load_cached(void) {
    struct stat sb;
    if (stat(STORE_JSON, &sb) == 0)
        store_parse_file_src(STORE_JSON, STORE_SRC_XS);
    if (stat(STORE_GH_JSON, &sb) == 0)
        store_parse_file_src(STORE_GH_JSON, STORE_SRC_GH);
    store_loaded = 1;
}
static void store_update_loading(void) {
    store_loading = (store_fetch_pid > 0 || store_gh_pid > 0) ? 1 : 0;
}
static void store_fetch_start_src(int src) {
    pid_t *pp = src == STORE_SRC_GH ? &store_gh_pid : &store_fetch_pid;
    if (*pp > 0) return;
    const char *tmp = src == STORE_SRC_GH ? STORE_GH_TMP : STORE_TMP;
    const char *url = STORE_CATALOG_URL;
    if (src == STORE_SRC_GH) {
        int n = (int)(sizeof(STORE_GH_URLS) / sizeof(STORE_GH_URLS[0]));
        url = STORE_GH_URLS[store_gh_try % n];
    }
    const char *nm = src == STORE_SRC_GH ? "GitHub" : "xs源";
    unlink(tmp);
    pid_t p = fork();
    if (p < 0) {
        snprintf(store_status, sizeof store_status, "%s网络错误", nm);
        dirty = 1;
        return;
    }
    if (p == 0) {
        setpgid(0, 0);
        signal(SIGTERM, SIG_DFL);
        signal(SIGINT, SIG_DFL);
        signal(SIGPIPE, SIG_DFL);
        if (listen_fd >= 0) close(listen_fd);
        if (touch_fd >= 0) close(touch_fd);
        if (key_fd0 >= 0) close(key_fd0);
        if (key_fd3 >= 0) close(key_fd3);
        if (fb_fd >= 0) close(fb_fd);
        char logp[PATH_MAX];
        snprintf(logp, sizeof logp, ROOT "/logs/%s",
                 src == STORE_SRC_GH ? "store-xs.log" : "store.log");
        int lf = open(logp, O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (lf >= 0) {
            dup2(lf, 1);
            dup2(lf, 2);
            if (lf > 2) close(lf);
        }
        int dn = open("/dev/null", O_RDONLY);
        if (dn >= 0) {
            dup2(dn, 0);
            if (dn > 0) close(dn);
        }
        execl(ROOT "/store_get", "store_get", url, tmp,
              src == STORE_SRC_GH ? "20" : "30", (char *)NULL);
        _exit(127);
    }
    setpgid(p, p);
    *pp = p;
    store_update_loading();
    snprintf(store_status, sizeof store_status, "正在获取应用列表");
    dirty = 1;
    logmsg("store fetch src=%d pid=%d", src, (int)p);
}
static void store_fetch_start(void) {
    store_fetch_start_src(STORE_SRC_XS);
    store_fetch_start_src(STORE_SRC_GH);
}
static void store_fetch_done_src(int st, int src) {
    const char *tmp = src == STORE_SRC_GH ? STORE_GH_TMP : STORE_TMP;
    const char *json = src == STORE_SRC_GH ? STORE_GH_JSON : STORE_JSON;
    const char *nm = src == STORE_SRC_GH ? "xs源" : "翔速";
    struct stat sb;
    int ok = 0;
    if (WIFEXITED(st) && WEXITSTATUS(st) == 0 && stat(tmp, &sb) == 0 &&
        sb.st_size > 64) {
        rename(tmp, json);
        if (store_parse_file_src(json, src) >= 0) {
            ok = 1;
        } else {
            snprintf(store_status, sizeof store_status, "%s列表解析失败", nm);
        }
    } else {
        snprintf(store_status, sizeof store_status, "%s网络错误", nm);
    }
    if (src == STORE_SRC_GH) {
        if (ok) {
            store_gh_try = 0;
            if (store_fetch_pid <= 0 && store_gh_pid <= 0) store_status[0] = 0;
        } else {
            int n = (int)(sizeof(STORE_GH_URLS) / sizeof(STORE_GH_URLS[0]));
            store_gh_try++;
            if (store_gh_try < n) {
                store_fetch_start_src(STORE_SRC_GH);
            } else {
                store_gh_try = 0;
            }
        }
    } else if (ok) {
        if (store_fetch_pid <= 0 && store_gh_pid <= 0) store_status[0] = 0;
    }
    store_update_loading();
    dirty = 1;
    logmsg("store fetch done src=%d status=%d apps=%d", src, st, store_count);
}
static void store_read_status(void) {
    FILE *f = fopen(STORE_STATUS, "r");
    if (!f) return;
    char line[160] = "";
    if (fgets(line, sizeof line, f)) {
        char *e = line + strlen(line);
        while (e > line && (e[-1] == '\n' || e[-1] == '\r')) *--e = 0;
        char *bar = strchr(line, '|');
        if (bar) *bar = 0;
        if (line[0]) {
            if (!strcmp(line, "完成"))
                snprintf(store_status, sizeof store_status, "安装完成");
            else if (!strcmp(line, "失败"))
                snprintf(store_status, sizeof store_status, "安装失败");
            else
                snprintf(store_status, sizeof store_status, "%s", line);
            dirty = 1;
        }
    }
    fclose(f);
}
static void store_install_start(const char *id) {
    if (store_install_pid > 0) {
        show_msg("正在安装其他应用", 2);
        return;
    }
    StoreApp *a = NULL;
    for (int i = 0; i < store_count; i++)
        if (!strcmp(store_apps[i].id, id)) {
            a = &store_apps[i];
            break;
        }
    if (!a || !a->download[0] || !a->version[0] || !a->id[0]) {
        show_msg("安装包无效", 2);
        return;
    }
    if (dict_pid > 0 && !strcmp(fg_app_id, id)) stop_dict();
    unlink(STORE_STATUS);
    pid_t p = fork();
    if (p < 0) {
        show_msg("安装失败", 2);
        return;
    }
    if (p == 0) {
        setpgid(0, 0);
        signal(SIGTERM, SIG_DFL);
        signal(SIGINT, SIG_DFL);
        signal(SIGPIPE, SIG_DFL);
        if (listen_fd >= 0) close(listen_fd);
        if (touch_fd >= 0) close(touch_fd);
        if (key_fd0 >= 0) close(key_fd0);
        if (key_fd3 >= 0) close(key_fd3);
        if (fb_fd >= 0) close(fb_fd);
        int lf = open(ROOT "/logs/store-install.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (lf >= 0) {
            dup2(lf, 1);
            dup2(lf, 2);
            if (lf > 2) close(lf);
        }
        int dn = open("/dev/null", O_RDONLY);
        if (dn >= 0) {
            dup2(dn, 0);
            if (dn > 0) close(dn);
        }
        execl("/bin/sh", "sh", ROOT "/store_install.sh", a->id, a->version,
              a->download, a->sha256, (char *)NULL);
        _exit(127);
    }
    setpgid(p, p);
    store_install_pid = p;
    strncpy(store_installing, id, sizeof store_installing - 1);
    store_installing[sizeof store_installing - 1] = 0;
    snprintf(store_status, sizeof store_status, "下载中");
    dirty = 1;
    logmsg("store install start id=%s ver=%s pid=%d", id, a->version, (int)p);
}
static void store_tick(void) {
    if (store_install_pid > 0) {
        long now = now_ms();
        if (store_status_ms == 0 || now - store_status_ms >= 300 || now < store_status_ms) {
            store_status_ms = now;
            store_read_status();
        }
    }
}
static void store_page_open(void) {
    struct stat sb;
    if (stat(STORE_JSON, &sb) == 0) {
        store_parse_file_src(STORE_JSON, STORE_SRC_XS);
        if (time(NULL) - sb.st_mtime > 3600 && store_fetch_pid < 0)
            store_fetch_start_src(STORE_SRC_XS);
    } else if (store_fetch_pid < 0) {
        store_fetch_start_src(STORE_SRC_XS);
    }
    if (stat(STORE_GH_JSON, &sb) == 0) {
        store_parse_file_src(STORE_GH_JSON, STORE_SRC_GH);
        if (time(NULL) - sb.st_mtime > 3600 && store_gh_pid < 0)
            store_fetch_start_src(STORE_SRC_GH);
    } else if (store_gh_pid < 0) {
        store_fetch_start_src(STORE_SRC_GH);
    }
    ui_view = 14;
    dirty = 1;
}
static void store_tap(int ex, int ey, int dx, int dy) {
    if (ex < 80 && ey < 32) {
        ui_view = 1;
        dirty = 1;
        return;
    }
    if (ex >= 436 && ex < 520 && ey < 28) {
        store_fetch_start();
        return;
    }
    if (ex >= 330 && ex < 410 && ey < 28) {
        store_page = (store_page + 1) % store_page_count();
        dirty = 1;
        return;
    }
    if (abs(dy) > 40) {
        store_page = (store_page + 1) % store_page_count();
        dirty = 1;
        return;
    }
    for (int k = 0; k < STORE_ROWS; k++) {
        int idx = store_page * STORE_ROWS + k;
        if (idx >= store_count) break;
        int y = 49 + k * 39;
        if (ey >= y && ey < y + 36) {
            StoreApp *a = &store_apps[idx];
            char inst[64] = "";
            int has = store_installed_ver(a->id, inst, sizeof inst) == 0;
            int uptodate = has && !strcmp(inst, a->version);
            if (store_install_pid > 0 && !strcmp(store_installing, a->id)) {
                show_msg("正在安装", 1);
                return;
            }
            if (store_install_pid > 0) {
                show_msg("正在安装其他应用", 2);
                return;
            }
            if (uptodate) launch_app_id(a->id, -1);
            else store_install_start(a->id);
            return;
        }
    }
}

/* ---------- pen-side NetEase logic ---------- */
static void ne_fetch_done(int st) {
    ne_loading = 0;
    if (!(WIFEXITED(st) && WEXITSTATUS(st) == 0)) {
        snprintf(ne_status, sizeof ne_status, "网络错误");
        dirty = 1;
        return;
    }
    size_t got = 0;
    char *buf = ai_read_file("/tmp/ne_chart.json", &got);
    if (!buf) {
        snprintf(ne_status, sizeof ne_status, "读取失败");
        dirty = 1;
        return;
    }
    ne_count = 0;
    ne_page = 0;
    const char *tracks = strstr(buf, "\"tracks\"");
    const char *p = tracks ? strchr(tracks, '[') : NULL;
    if (p) {
        p++;
        const char *end = buf + got;
        while (p < end && ne_count < NE_SONGS_MAX) {
            while (p < end && (*p == ' ' || *p == ',' || *p == '\n' || *p == '\r' ||
                               *p == '\t'))
                p++;
            if (p >= end || *p == ']') break;
            if (*p != '{') {
                p++;
                continue;
            }
            const char *obj = p;
            int d = 0, inq = 0;
            const char *q = p;
            for (; q < end; q++) {
                char c = *q;
                if (inq) {
                    if (c == '\\') q++;
                    else if (c == '"') inq = 0;
                } else if (c == '"') {
                    inq = 1;
                } else if (c == '{') {
                    d++;
                } else if (c == '}') {
                    d--;
                    if (d == 0) {
                        q++;
                        break;
                    }
                }
            }
            size_t olen = (size_t)(q - obj);
            long long id = 0;
            char name[96] = "", artist[64] = "";
            int fee = -1;
            ne_song_walk(obj, olen, &id, name, sizeof name, artist, sizeof artist, &fee);
            if (id > 0) {
                NeSong *s = &ne_songs[ne_count++];
                s->id = id;
                s->fee = fee;
                snprintf(s->name, sizeof s->name, "%s", name);
                snprintf(s->artist, sizeof s->artist, "%s", artist);
            }
            p = q;
        }
    }
    free(buf);
    if (ne_count == 0) snprintf(ne_status, sizeof ne_status, "榜单为空");
    else snprintf(ne_status, sizeof ne_status, "%s", NE_CHART_NAMES[ne_chart]);
    dirty = 1;
    logmsg("ne chart songs=%d", ne_count);
}
static void ne_fetch_start(void) {
    if (ne_fetch_pid > 0 || ne_loading) return;
    unlink("/tmp/ne_chart.json");
    pid_t p = fork();
    if (p < 0) {
        snprintf(ne_status, sizeof ne_status, "网络错误");
        dirty = 1;
        return;
    }
    if (p == 0) {
        setpgid(0, 0);
        signal(SIGTERM, SIG_DFL);
        signal(SIGINT, SIG_DFL);
        signal(SIGPIPE, SIG_DFL);
        if (listen_fd >= 0) close(listen_fd);
        if (touch_fd >= 0) close(touch_fd);
        if (key_fd0 >= 0) close(key_fd0);
        if (key_fd3 >= 0) close(key_fd3);
        if (fb_fd >= 0) close(fb_fd);
        int lf = open(ROOT "/logs/netease.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (lf >= 0) {
            dup2(lf, 1);
            dup2(lf, 2);
            if (lf > 2) close(lf);
        }
        int dn = open("/dev/null", O_RDONLY);
        if (dn >= 0) {
            dup2(dn, 0);
            if (dn > 0) close(dn);
        }
        char url[128];
        snprintf(url, sizeof url,
                 "https://music.163.com/api/playlist/detail?id=%ld&n=20",
                 NE_CHART_IDS[ne_chart]);
        execl(ROOT "/store_get", "store_get", url, "/tmp/ne_chart.json", (char *)NULL);
        _exit(127);
    }
    setpgid(p, p);
    ne_fetch_pid = p;
    ne_loading = 1;
    snprintf(ne_status, sizeof ne_status, "正在获取%s", NE_CHART_NAMES[ne_chart]);
    dirty = 1;
    logmsg("ne fetch pid=%d", (int)p);
}
static void ne_page_open(void) {
    if (ne_count == 0 && ne_fetch_pid < 0 && !ne_loading) ne_fetch_start();
    ui_view = 16;
    dirty = 1;
}
static void ne_play_song(int idx) {
    if (idx < 0 || idx >= ne_count) return;
    if (ne_dl_pid > 0) {
        show_msg("正在下载其他歌曲", 2);
        return;
    }
    NeSong *s = &ne_songs[idx];
    char label[200];
    if (s->artist[0]) snprintf(label, sizeof label, "%s - %s", s->artist, s->name);
    else snprintf(label, sizeof label, "%s", s->name);
    char ids[32];
    snprintf(ids, sizeof ids, "%lld", s->id);
    unlink("/tmp/ne_play_status");
    pid_t p = fork();
    if (p < 0) {
        show_msg("下载失败", 2);
        return;
    }
    if (p == 0) {
        setpgid(0, 0);
        signal(SIGTERM, SIG_DFL);
        signal(SIGINT, SIG_DFL);
        signal(SIGPIPE, SIG_DFL);
        if (listen_fd >= 0) close(listen_fd);
        if (touch_fd >= 0) close(touch_fd);
        if (key_fd0 >= 0) close(key_fd0);
        if (key_fd3 >= 0) close(key_fd3);
        if (fb_fd >= 0) close(fb_fd);
        int lf = open(ROOT "/logs/netease.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (lf >= 0) {
            dup2(lf, 1);
            dup2(lf, 2);
            if (lf > 2) close(lf);
        }
        int dn = open("/dev/null", O_RDONLY);
        if (dn >= 0) {
            dup2(dn, 0);
            if (dn > 0) close(dn);
        }
        execl("/bin/sh", "sh", ROOT "/ne_play.sh", ids, label, (char *)NULL);
        _exit(127);
    }
    setpgid(p, p);
    ne_dl_pid = p;
    ne_dl_index = idx;
    snprintf(ne_status, sizeof ne_status, "下载中");
    dirty = 1;
    logmsg("ne play start id=%s", ids);
}
static void ne_tap(int ex, int ey, int dx, int dy) {
    if (ex < 80 && ey < 32) {
        app_list_scan();
        ui_view = 11;
        dirty = 1;
        return;
    }
    if (ex >= 200 && ex < 324 && ey < 28) {
        if (ne_dl_pid > 0) {
            show_msg("正在下载", 1);
            return;
        }
        if (ne_fetch_pid > 0) return;
        ne_chart = (ne_chart + 1) % 3;
        ne_count = 0;
        ne_page = 0;
        snprintf(ne_status, sizeof ne_status, "%s", NE_CHART_NAMES[ne_chart]);
        ne_fetch_start();
        return;
    }
    if (ex >= 436 && ex < 520 && ey < 28) {
        if (ne_fetch_pid < 0) ne_fetch_start();
        return;
    }
    if (ex >= 330 && ex < 410 && ey < 28) {
        ne_page = (ne_page + 1) % ne_page_count();
        dirty = 1;
        return;
    }
    if (abs(dy) > 40) {
        ne_page = (ne_page + 1) % ne_page_count();
        dirty = 1;
        return;
    }
    for (int k = 0; k < NE_ROWS; k++) {
        int idx = ne_page * NE_ROWS + k;
        if (idx >= ne_count) break;
        int y = 49 + k * 39;
        if (ey >= y && ey < y + 36) {
            ne_play_song(idx);
            return;
        }
    }
}

/* ---------- pomodoro logic ---------- */
static void pomo_start(void) {
    if (pomo_remaining <= 0) pomo_remaining = pomo_total_sec();
    pomo_end_ms = now_ms() + (long)pomo_remaining * 1000L;
    pomo_running = 1;
    dirty = 1;
}
static void pomo_pause(void) {
    if (pomo_running) {
        long left = (pomo_end_ms - now_ms()) / 1000L;
        if (left < 0) left = 0;
        pomo_remaining = (int)left;
    }
    pomo_running = 0;
    dirty = 1;
}
static void pomo_reset(void) {
    pomo_running = 0;
    pomo_remaining = pomo_total_sec();
    dirty = 1;
}
static void pomo_set_mode(int m) {
    pomo_mode = m ? 1 : 0;
    pomo_running = 0;
    pomo_remaining = pomo_total_sec();
    dirty = 1;
}
static void pomo_toggle(void) {
    if (pomo_running) pomo_pause();
    else pomo_start();
}
static void pomo_tick(void) {
    if (!pomo_running) return;
    long left = (pomo_end_ms - now_ms() + 999L) / 1000L;
    if (left < 0) left = 0;
    if (left != pomo_remaining) {
        pomo_remaining = (int)left;
        dirty = 1;
    }
    if (left <= 0) {
        pomo_running = 0;
        if (pomo_mode == 0) {
            pomo_done++;
            pomo_mode = 1;
        } else {
            pomo_mode = 0;
        }
        pomo_remaining = pomo_total_sec();
        show_msg("时间到", 5);
        logmsg("pomodoro done next_mode=%d count=%d", pomo_mode, pomo_done);
        dirty = 1;
    }
}
static void pomo_tap(int ex, int ey) {
    if (ex < 80 && ey < 32) {
        app_list_scan();
        ui_view = 11;
        dirty = 1;
        return;
    }
    if (ey >= 130 && ey < 160) {
        if (ex >= 30 && ex < 180) {
            pomo_toggle();
            return;
        }
        if (ex >= 200 && ex < 320) {
            pomo_reset();
            return;
        }
        if (ex >= 340 && ex < 490) {
            pomo_set_mode(!pomo_mode);
            return;
        }
    }
}

static void reap_children(void) {
    int st;
    pid_t p;
    while ((p = waitpid(-1, &st, WNOHANG)) > 0) {
        int w_hit = 0;
        for (int wi = 0; wi < MAX_WIDGETS; wi++) {
            if (w_pid[wi] == p) {
                w_pid[wi] = -1;
                widgets_read(wi);
                w_hit = 1;
                dirty = 1;
                break;
            }
        }
        if (w_hit) continue;
        if (p == play_pid) {
            play_pid = -1;
            play_name[0] = 0;
            dirty = 1;
            logmsg("play exit");
        } else if (p == dict_pid) {
            dict_pid = -1;
    set_white_leds(flash_on ? 1 : 0);
    fg_app_id[0] = 0;
            ui_suspended = 0;
            suspend_touch_down = 0;
            suspend_touch_ms = 0;
            touch_slot = 0;
            app_input_release(0);
            app_list_scan();
            dirty = 1;
            if (WIFEXITED(st)) logmsg("dict exit status=%d", WEXITSTATUS(st));
            else if (WIFSIGNALED(st)) logmsg("dict exit signal=%d", WTERMSIG(st));
            else logmsg("dict exit");
        } else if (p == ext_pid) {
            ext_pid = -1;
            ext_name[0] = 0;
            ui_suspended = 0;
            suspend_touch_down = 0;
            suspend_touch_ms = 0;
            touch_slot = 0;
            dirty = 1;
            logmsg("ext exit");
        } else if (p == stock_pid) {
            stock_pid = -1;
            if (ui_view == 12) {
                ui_view = 1;
                input_grab(1);
            }
            dirty = 1;
            logmsg("stock exit");
        } else if (p == ai_pid) {
            ai_parse_response();
            logmsg("ai helper exit");
        } else if (p == store_fetch_pid) {
            store_fetch_pid = -1;
            store_fetch_done_src(st, STORE_SRC_XS);
        } else if (p == store_gh_pid) {
            store_gh_pid = -1;
            store_fetch_done_src(st, STORE_SRC_GH);
        } else if (p == store_install_pid) {
            store_install_pid = -1;
            store_read_status();
            if (WIFEXITED(st) && WEXITSTATUS(st) == 0) {
                snprintf(store_status, sizeof store_status, "安装完成");
                show_msg("安装完成", 3);
                app_list_scan();
                logmsg("store install done id=%s", store_installing);
            } else {
                snprintf(store_status, sizeof store_status, "安装失败");
                show_msg("安装失败", 3);
                logmsg("store install failed id=%s st=%d", store_installing, st);
            }
            store_installing[0] = 0;
            dirty = 1;
        } else if (p == ne_fetch_pid) {
            ne_fetch_pid = -1;
            ne_fetch_done(st);
        } else if (p == term_pid) {
            term_pid = -1;
            term_read_out();
            dirty = 1;
        } else if (p == pack_pid) {
            pack_pid = -1;
            {
                FILE *pf = fopen("/tmp/pen_pack_status", "r");
                pack_status[0] = 0;
                if (pf) {
                    if (fgets(pack_status, sizeof pack_status, pf))
                        pack_status[strcspn(pack_status, "\r\n")] = 0;
                    fclose(pf);
                }
            }
            app_list_scan();
            if (ui_view == 27 && am_tab == 1) {
                am_open_packages();
                if (am_page >= am_page_count()) am_page = 0;
            }
            if (!strncmp(pack_status, "OK", 2)) show_msg("安装完成", 1);
            else if (!strncmp(pack_status, "FAIL", 4)) show_msg("安装失败", 2);
            dirty = 1;
        } else if (p == img_pid) {
            img_pid = -1;
            img_load_result();
            dirty = 1;
        } else if (p == ftp_pid) {
            ftp_pid = -1;
            ftp_on = 0;
            dirty = 1;
            logmsg("ftp exit");
        } else if (p == weather_pid) {
            weather_pid = -1;
            weather_loading = 0;
            weather_last = time(NULL);
            weather_parse_file();
            logmsg("weather fetch done");
        } else if (p == ne_dl_pid) {
            ne_dl_pid = -1;
            char line[PATH_MAX + 16] = "";
            FILE *f = fopen("/tmp/ne_play_status", "r");
            if (f) {
                if (fgets(line, sizeof line, f)) {
                    char *e = line + strlen(line);
                    while (e > line && (e[-1] == '\n' || e[-1] == '\r')) *--e = 0;
                }
                fclose(f);
            }
            int idx = ne_dl_index;
            if (!strncmp(line, "ok|", 3)) {
                char *path = line + 3;
                char pname[200] = "netease";
                if (idx >= 0 && idx < ne_count) {
                    NeSong *s = &ne_songs[idx];
                    if (s->artist[0])
                        snprintf(pname, sizeof pname, "%s - %s", s->artist, s->name);
                    else
                        snprintf(pname, sizeof pname, "%s", s->name);
                }
                refresh_counts();
                if (start_playback(path, pname, -1) == 0) {
                    snprintf(ne_status, sizeof ne_status, "正在播放");
                    show_msg("正在播放", 2);
                } else {
                    snprintf(ne_status, sizeof ne_status, "播放失败");
                }
            } else if (!strncmp(line, "vip|", 4)) {
                snprintf(ne_status, sizeof ne_status, "VIP歌曲无法播放");
                show_msg("VIP歌曲无法播放", 3);
            } else {
                snprintf(ne_status, sizeof ne_status, "下载失败");
                show_msg("下载失败", 3);
            }
            ne_dl_index = -1;
            dirty = 1;
        }
    }
}

/* ---------- touch ---------- */
static long now_ms(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (long)tv.tv_sec * 1000L + (long)tv.tv_usec / 1000L;
}
static void game_2048_add(void) {
    int emp[16][2], n = 0;
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++)
            if (!g2048[r][c]) { emp[n][0] = r; emp[n][1] = c; n++; }
    if (!n) return;
    int k = rand() % n;
    g2048[emp[k][0]][emp[k][1]] = (rand() % 10 == 0) ? 4 : 2;
}
static int game_2048_can_move(void) {
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++) {
            if (!g2048[r][c]) return 1;
            if (c < 3 && g2048[r][c] == g2048[r][c + 1]) return 1;
            if (r < 3 && g2048[r][c] == g2048[r + 1][c]) return 1;
        }
    return 0;
}
static void game_2048_init(void) {
    memset(g2048, 0, sizeof g2048);
    g2048_score = 0;
    g2048_over = 0;
    g2048_started = 1;
    srand((unsigned)time(NULL));
    game_2048_add();
    game_2048_add();
}
static void game_2048_move(int dir) {
    if (g2048_over) return;
    int old[4][4];
    memcpy(old, g2048, sizeof old);
    for (int i = 0; i < 4; i++) {
        int line[4];
        for (int j = 0; j < 4; j++) {
            int r, c;
            if (dir == 0) { r = i; c = j; }
            else if (dir == 1) { r = i; c = 3 - j; }
            else if (dir == 2) { r = j; c = i; }
            else { r = 3 - j; c = i; }
            line[j] = g2048[r][c];
        }
        int out[4] = {0, 0, 0, 0}, pos = 0;
        for (int j = 0; j < 4; j++) {
            if (!line[j]) continue;
            if (pos > 0 && out[pos - 1] == line[j]) {
                out[pos - 1] *= 2;
                g2048_score += out[pos - 1];
            } else {
                out[pos++] = line[j];
            }
        }
        for (int j = 0; j < 4; j++) {
            int r, c;
            if (dir == 0) { r = i; c = j; }
            else if (dir == 1) { r = i; c = 3 - j; }
            else if (dir == 2) { r = j; c = i; }
            else { r = 3 - j; c = i; }
            g2048[r][c] = out[j];
        }
    }
    if (memcmp(old, g2048, sizeof old) != 0) {
        game_2048_add();
        if (!game_2048_can_move()) g2048_over = 1;
    }
}
static void game_2048_tap(int ex, int ey, int dx, int dy, int dur) {
    (void)dur;
    if (ex < 80 && ey < 32) {
        ui_view = 7;
        dirty = 1;
        return;
    }
    if (ex >= 175 && ex < 325 && ey >= 105 && ey < 137) {
        game_2048_init();
        dirty = 1;
        return;
    }
    if (abs(dx) > 30 || abs(dy) > 30) {
        int dir;
        if (abs(dx) > abs(dy)) dir = dx < 0 ? 0 : 1;
        else dir = dy < 0 ? 2 : 3;
        game_2048_move(dir);
        dirty = 1;
    }
}
static void game_snake_spawn(void) {
    for (int tries = 0; tries < 300; tries++) {
        int x = rand() % SNAKE_W, y = rand() % SNAKE_H;
        int hit = 0;
        for (int i = 0; i < snake_len; i++)
            if (snake_x[i] == x && snake_y[i] == y) { hit = 1; break; }
        if (!hit) {
            snake_food_x = x;
            snake_food_y = y;
            return;
        }
    }
    snake_over = 1;
}
static void game_snake_init(void) {
    snake_len = 3;
    snake_x[0] = 10; snake_y[0] = 5;
    snake_x[1] = 9; snake_y[1] = 5;
    snake_x[2] = 8; snake_y[2] = 5;
    snake_dir = 0;
    snake_score = 0;
    snake_over = 0;
    snake_started = 1;
    srand((unsigned)time(NULL));
    game_snake_spawn();
    snake_last_ms = now_ms();
}
static void game_snake_step(void) {
    if (!snake_started || snake_over) return;
    int nx = snake_x[0], ny = snake_y[0];
    if (snake_dir == 0) nx++;
    else if (snake_dir == 1) ny++;
    else if (snake_dir == 2) nx--;
    else ny--;
    if (nx < 0 || nx >= SNAKE_W || ny < 0 || ny >= SNAKE_H) {
        snake_over = 1;
        return;
    }
    for (int i = 0; i < snake_len; i++)
        if (snake_x[i] == nx && snake_y[i] == ny) {
            snake_over = 1;
            return;
        }
    if (nx == snake_food_x && ny == snake_food_y) {
        if (snake_len < 512) snake_len++;
        for (int i = snake_len - 1; i > 0; i--) {
            snake_x[i] = snake_x[i - 1];
            snake_y[i] = snake_y[i - 1];
        }
        snake_x[0] = nx; snake_y[0] = ny;
        snake_score++;
        game_snake_spawn();
    } else {
        for (int i = snake_len - 1; i > 0; i--) {
            snake_x[i] = snake_x[i - 1];
            snake_y[i] = snake_y[i - 1];
        }
        snake_x[0] = nx; snake_y[0] = ny;
    }
}
static void game_snake_tap(int ex, int ey, int dx, int dy) {
    if (ex < 80 && ey < 32) {
        ui_view = 7;
        dirty = 1;
        return;
    }
    if (ex >= 350 && ex < 500 && ey >= 105 && ey < 137) {
        game_snake_init();
        dirty = 1;
        return;
    }
    if (abs(dx) > 20 || abs(dy) > 20) {
        int nd = (abs(dx) > abs(dy)) ? (dx < 0 ? 2 : 0) : (dy < 0 ? 3 : 1);
        if (nd != (snake_dir ^ 2)) snake_dir = nd;
        dirty = 1;
    }
}
static void game_tick(void) {
    if (ui_view == 9 && snake_started && !snake_over) {
        long now = now_ms();
        if (now - snake_last_ms >= 250) {
            snake_last_ms = now;
            game_snake_step();
            dirty = 1;
        }
    }
}
static void game_ttt_init(void) {
    memset(ttt, 0, sizeof ttt);
    ttt_result = 0;
    ttt_started = 1;
    srand((unsigned)time(NULL));
}
static int game_ttt_winner(void) {
    for (int i = 0; i < 3; i++) {
        if (ttt[i][0] && ttt[i][0] == ttt[i][1] && ttt[i][1] == ttt[i][2])
            return ttt[i][0];
        if (ttt[0][i] && ttt[0][i] == ttt[1][i] && ttt[1][i] == ttt[2][i])
            return ttt[0][i];
    }
    if (ttt[0][0] && ttt[0][0] == ttt[1][1] && ttt[1][1] == ttt[2][2])
        return ttt[0][0];
    if (ttt[0][2] && ttt[0][2] == ttt[1][1] && ttt[1][1] == ttt[2][0])
        return ttt[0][2];
    int full = 1;
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++)
            if (!ttt[r][c]) full = 0;
    return full ? 3 : 0;
}
static void game_ttt_ai(void) {
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++)
            if (!ttt[r][c]) {
                ttt[r][c] = 2;
                if (game_ttt_winner() == 2) return;
                ttt[r][c] = 0;
            }
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++)
            if (!ttt[r][c]) {
                ttt[r][c] = 1;
                if (game_ttt_winner() == 1) {
                    ttt[r][c] = 2;
                    return;
                }
                ttt[r][c] = 0;
            }
    if (!ttt[1][1]) {
        ttt[1][1] = 2;
        return;
    }
    int emp[9][2], n = 0;
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++)
            if (!ttt[r][c]) { emp[n][0] = r; emp[n][1] = c; n++; }
    if (n) {
        int k = rand() % n;
        ttt[emp[k][0]][emp[k][1]] = 2;
    }
}
static void game_ttt_tap(int ex, int ey) {
    if (ex < 80 && ey < 32) {
        ui_view = 7;
        dirty = 1;
        return;
    }
    if (ex >= 190 && ex < 340 && ey >= 105 && ey < 137) {
        game_ttt_init();
        dirty = 1;
        return;
    }
    if (ttt_result != 0) return;
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++) {
            int x = 30 + c * 39, y = 38 + r * 39;
            if (ex >= x && ex < x + 36 && ey >= y && ey < y + 36 && !ttt[r][c]) {
                ttt[r][c] = 1;
                int w = game_ttt_winner();
                if (w == 1) ttt_result = 1;
                else if (w == 3) ttt_result = 3;
                else {
                    game_ttt_ai();
                    w = game_ttt_winner();
                    if (w == 2) ttt_result = 2;
                    else if (w == 3) ttt_result = 3;
                }
                dirty = 1;
                return;
            }
        }
}
static void dice_tap(int ex, int ey) {
    if (ex < 80 && ey < 32) {
        ui_view = 7;
        dirty = 1;
        return;
    }
    int choice = 0;
    if (ex >= 120 && ex < 260 && ey >= 62 && ey < 98) choice = 1;
    else if (ex >= 300 && ex < 440 && ey >= 62 && ey < 98) choice = 2;
    if (!choice) return;
    dice_d1 = rand() % 6 + 1;
    dice_d2 = rand() % 6 + 1;
    int big = (dice_d1 + dice_d2) >= 7;
    if ((choice == 1 && big) || (choice == 2 && !big)) {
        dice_win++;
        dice_msg = 1;
    } else {
        dice_lose++;
        dice_msg = 2;
    }
    dirty = 1;
}
static void rps_tap(int ex, int ey) {
    if (ex < 80 && ey < 32) {
        ui_view = 7;
        dirty = 1;
        return;
    }
    int choice = 0;
    if (ex >= 40 && ex < 190 && ey >= 44 && ey < 82) choice = 1;
    else if (ex >= 205 && ex < 355 && ey >= 44 && ey < 82) choice = 2;
    else if (ex >= 370 && ex < 520 && ey >= 44 && ey < 82) choice = 3;
    if (!choice) return;
    rps_you = choice;
    rps_ai = rand() % 3 + 1;
    int res;
    if (rps_you == rps_ai) {
        res = 0;
        rps_draw++;
    } else if ((rps_you == 1 && rps_ai == 2) || (rps_you == 2 && rps_ai == 3) ||
               (rps_you == 3 && rps_ai == 1)) {
        res = 1;
        rps_win++;
    } else {
        res = 2;
        rps_lose++;
    }
    dirty = 1;
}
static void mole_tap(int ex, int ey) {
    if (ex < 80 && ey < 32) {
        ui_view = 7;
        dirty = 1;
        return;
    }
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++) {
            int x = 30 + c * 39, y = 40 + r * 39;
            if (ex >= x && ex < x + 36 && ey >= y && ey < y + 36) {
                if (r * 3 + c == mole_pos) {
                    mole_score++;
                    int np;
                    do {
                        np = rand() % 9;
                    } while (np == mole_pos);
                    mole_pos = np;
                }
                dirty = 1;
                return;
            }
        }
}
static void games_tap(int ex, int ey) {
    if (ex < 80 && ey < 32) {
        ui_view = 1;
        dirty = 1;
        return;
    }
    if (ex >= 40 && ex < 180 && ey >= 50 && ey < 96) {
        game_2048_init();
        ui_view = 8;
        dirty = 1;
        return;
    }
    if (ex >= 210 && ex < 350 && ey >= 50 && ey < 96) {
        game_snake_init();
        ui_view = 9;
        dirty = 1;
        return;
    }
    if (ex >= 380 && ex < 520 && ey >= 50 && ey < 96) {
        game_ttt_init();
        ui_view = 10;
        dirty = 1;
        return;
    }
    if (ex >= 40 && ex < 180 && ey >= 104 && ey < 150) {
        dice_msg = 0;
        ui_view = 22;
        dirty = 1;
        return;
    }
    if (ex >= 210 && ex < 350 && ey >= 104 && ey < 150) {
        rps_you = 0;
        ui_view = 23;
        dirty = 1;
        return;
    }
    if (ex >= 380 && ex < 520 && ey >= 104 && ey < 150) {
        mole_pos = rand() % 9;
        ui_view = 24;
        dirty = 1;
        return;
    }
}
static void do_reboot(void) {
    sync();
    if (reboot(RB_AUTOBOOT) != 0) {
        logmsg("reboot failed: %s", strerror(errno));
        system("reboot");
    }
}
static void do_stock_once(void) {
    FILE *f = fopen(BOOT_STOCK_FLAG, "w");
    if (f) {
        fputs("1\n", f);
        fclose(f);
    }
    sync();
    logmsg("mode: stock once (desktop)");
    do_reboot();
}
static void toggle_music(void) {
    logmsg("music toggle");
    if (play_pid > 0) {
        stop_play();
        show_msg("STOPPED", 2);
        return;
    }
    DIR *d = opendir(MEDIA_MUSIC);
    if (!d) {
        show_msg("NO MUSIC", 2);
        return;
    }
    char name[256] = "";
    struct dirent *de;
    while ((de = readdir(d))) {
        if (de->d_name[0] == '.') continue;
        const char *dot = strrchr(de->d_name, '.');
        if (!dot) continue;
        if (strcasecmp(dot, ".mp3") && strcasecmp(dot, ".wav")) continue;
        char p[PATH_MAX];
        snprintf(p, sizeof p, "%s/%s", MEDIA_MUSIC, de->d_name);
        struct stat st;
        if (stat(p, &st) == 0 && S_ISREG(st.st_mode)) {
            strncpy(name, de->d_name, sizeof(name) - 1);
            break;
        }
    }
    closedir(d);
    if (!name[0]) {
        logmsg("music none");
        show_msg("NO MUSIC", 2);
        return;
    }
    char p[PATH_MAX];
    snprintf(p, sizeof p, "%s/%s", MEDIA_MUSIC, name);
    if (start_playback(p, name, -1) == 0) {
        logmsg("music play %s", name);
        show_msg("PLAYING", 2);
    } else {
        logmsg("music play failed");
        show_msg("PLAY FAILED", 2);
    }
}
static int music_cmp(const void *a, const void *b) {
    return strcasecmp((const char *)a, (const char *)b);
}
static void music_reload(void) {
    music_tracks_count = 0;
    DIR *d = opendir(MEDIA_MUSIC);
    if (d) {
        struct dirent *de;
        while ((de = readdir(d)) && music_tracks_count < MAX_MUSIC_TRACKS) {
            if (de->d_name[0] == '.') continue;
            const char *dot = strrchr(de->d_name, '.');
            if (!dot) continue;
            if (strcasecmp(dot, ".mp3") && strcasecmp(dot, ".wav")) continue;
            char p[PATH_MAX];
            snprintf(p, sizeof p, "%s/%s", MEDIA_MUSIC, de->d_name);
            struct stat st;
            if (stat(p, &st) == 0 && S_ISREG(st.st_mode)) {
                strncpy(music_tracks[music_tracks_count], de->d_name, 255);
                music_tracks[music_tracks_count][255] = 0;
                music_tracks_count++;
            }
        }
        closedir(d);
    }
    qsort(music_tracks, music_tracks_count, sizeof(music_tracks[0]), music_cmp);
    if (play_pid > 0 && play_name[0]) {
        for (int i = 0; i < music_tracks_count; i++) {
            if (!strcmp(music_tracks[i], play_name)) {
                music_sel = i;
                break;
            }
        }
    }
    if (music_tracks_count <= 0) music_sel = 0;
    else if (music_sel >= music_tracks_count) music_sel = music_tracks_count - 1;
    else if (music_sel < 0) music_sel = 0;
}
static void music_play_index(int idx) {
    music_reload();
    if (music_tracks_count <= 0) {
        show_msg("没有音乐", 2);
        return;
    }
    if (idx < 0) idx = music_tracks_count - 1;
    if (idx >= music_tracks_count) idx = 0;
    music_sel = idx;
    char p[PATH_MAX];
    snprintf(p, sizeof p, "%s/%s", MEDIA_MUSIC, music_tracks[idx]);
    if (start_playback(p, music_tracks[idx], -1) == 0) {
        logmsg("music play idx=%d %s", idx, music_tracks[idx]);
        show_msg("播放中", 2);
    } else {
        show_msg("播放失败", 2);
    }
}
static void wifi_escape(const char *in, char *out, size_t n) {
    size_t j = 0;
    for (const unsigned char *p = (const unsigned char *)in; *p && j + 2 < n; p++) {
        if (*p == '"' || *p == '\\') out[j++] = '\\';
        out[j++] = (char)*p;
    }
    out[j] = 0;
}
static int wifi_apply(void) {
    if (!wifi_ssid[0]) {
        show_msg("NO SSID", 2);
        return -1;
    }
    const char *path = "/sys_data/wifi/wpa_supplicant.conf";
    char old[8192];
    size_t oldlen = 0;
    FILE *f = fopen(path, "rb");
    if (f) {
        oldlen = fread(old, 1, sizeof(old) - 1, f);
        fclose(f);
    }
    old[oldlen] = 0;
    if (!strstr(old, "ctrl_interface=")) {
        const char *hdr =
            "ctrl_interface=/var/run/wpa_supplicant\n"
            "update_config=1\n"
            "bss_expiration_scan_count=1\n"
            "ignore_old_scan_res=1\n\n";
        size_t hl = strlen(hdr);
        if (oldlen + hl >= sizeof old) {
            show_msg("WIFI TOO BIG", 2);
            return -1;
        }
        memmove(old + hl, old, oldlen + 1);
        memcpy(old, hdr, hl);
        oldlen += hl;
    }
    if (oldlen > 0) {
        FILE *b = fopen("/sys_data/wifi/wpa_supplicant.conf.bak", "wb");
        if (b) {
            fwrite(old, 1, oldlen, b);
            fclose(b);
        }
    }
    char *first = strstr(old, "network=");
    size_t hlen = first ? (size_t)(first - old) : oldlen;
    char es[128], ep[128];
    wifi_escape(wifi_ssid, es, sizeof es);
    wifi_escape(wifi_pass, ep, sizeof ep);
    char block[512];
    if (wifi_pass[0])
        snprintf(block, sizeof block,
                 "network={\n\tssid=\"%s\"\n\tpsk=\"%s\"\n\tpriority=999\n}\n\n", es, ep);
    else
        snprintf(block, sizeof block,
                 "network={\n\tssid=\"%s\"\n\tkey_mgmt=NONE\n\tpriority=999\n}\n\n", es);
    size_t bl = strlen(block);
    size_t need = hlen + bl + (oldlen - hlen) + 1;
    char *out = malloc(need);
    if (!out) {
        show_msg("OOM", 2);
        return -1;
    }
    memcpy(out, old, hlen);
    memcpy(out + hlen, block, bl);
    memcpy(out + hlen + bl, old + hlen, oldlen - hlen);
    out[hlen + bl + oldlen - hlen] = 0;
    const char *tmp = "/sys_data/wifi/wpa_supplicant.conf.tmp";
    FILE *w = fopen(tmp, "wb");
    if (!w) {
        free(out);
        show_msg("WIFI WRITE FAIL", 2);
        return -1;
    }
    fwrite(out, 1, strlen(out), w);
    fflush(w);
    fsync(fileno(w));
    fclose(w);
    free(out);
    if (rename(tmp, path) != 0) {
        show_msg("WIFI WRITE FAIL", 2);
        return -1;
    }
    char reply[256];
    if (wpa_request("RECONFIGURE\n", reply, sizeof reply) == 0)
        logmsg("wpa reconfigure: %s", reply);
    else
        logmsg("wpa reconfigure failed");
    system("(sleep 2; killall udhcpc 2>/dev/null; "
           "udhcpc -n -T 3 -t 3 -i wlan0 -p /var/run/udhcpc_wlan0.pid "
           "-x hostname:virgo-44e64a004dd2 >/dev/null 2>&1) &");
    logmsg("wifi apply ssid=%s", wifi_ssid);
    show_msg("CONNECTING", 2);
    return 0;
}
static void music_tap(int ex, int ey) {
    music_reload();
    if (ex < 80 && ey < 32) {
        ui_view = 1;
        dirty = 1;
        return;
    }
    if (ex >= 28 && ex < 532) {
        int start = music_window_start();
        for (int r = 0; r < 3; r++) {
            int y = 54 + r * 24;
            if (ey >= y && ey < y + 22) {
                int idx = start + r;
                if (idx < music_tracks_count) {
                    music_sel = idx;
                    music_play_index(idx);
                }
                return;
            }
        }
    }
    if (ey >= 134 && ey < 160) {
        if (ex >= 20 && ex < 140) {
            if (music_tracks_count > 0) {
                int n = music_sel - 1;
                if (n < 0) n = music_tracks_count - 1;
                music_play_index(n);
            }
            return;
        }
        if (ex >= 150 && ex < 270) {
            if (music_tracks_count > 0 && play_pid > 0 && !strcmp(play_name, music_tracks[music_sel]))
                stop_play();
            else
                music_play_index(music_sel);
            return;
        }
        if (ex >= 280 && ex < 400) {
            if (music_tracks_count > 0) {
                int n = music_sel + 1;
                if (n >= music_tracks_count) n = 0;
                music_play_index(n);
            }
            return;
        }
        if (ex >= 410 && ex < 530) {
            stop_play();
            ui_view = 1;
            dirty = 1;
            return;
        }
    }
}
static void wifi_tap(int ex, int ey) {
    if (ex < 80 && ey < 32) {
        ui_view = 1;
        dirty = 1;
        return;
    }
    if (ex >= 90 && ex < 520 && ey >= 58 && ey < 84) {
        wifi_field = 0;
        kb_mode = 0;
        ui_view = 6;
        kb_shift = 0;
        kb_symbols = 0;
        dirty = 1;
        return;
    }
    if (ex >= 90 && ex < 520 && ey >= 86 && ey < 112) {
        wifi_field = 1;
        kb_mode = 0;
        ui_view = 6;
        kb_shift = 0;
        kb_symbols = 0;
        dirty = 1;
        return;
    }
    if (ex >= 90 && ex < 290 && ey >= 118 && ey < 146) {
        wifi_apply();
        return;
    }
    if (ex >= 310 && ex < 470 && ey >= 118 && ey < 146) {
        ui_view = 1;
        dirty = 1;
        return;
    }
}
static void kb_tap(int ex, int ey) {
    if (ex < 80 && ey < 32) {
        ui_view = kb_mode == 1 ? 13 : kb_mode == 2 ? 26 : 5;
        dirty = 1;
        return;
    }
    if (ey >= 128 && ey < 156) {
        if (ex >= 10 && ex < 130) {
            kb_symbols = !kb_symbols;
            kb_shift = 0;
            dirty = 1;
            return;
        }
        if (ex >= 134 && ex < 314) {
            kb_append(' ');
            dirty = 1;
            return;
        }
        if (ex >= 318 && ex < 418) {
            char *b;
            if (kb_mode == 1) b = ai_prompt;
            else if (kb_mode == 2) b = term_cmd;
            else b = (wifi_field == 0) ? wifi_ssid : wifi_pass;
            size_t l = strlen(b);
            if (l > 0) b[l - 1] = 0;
            dirty = 1;
            return;
        }
        if (ex >= 422 && ex < 550) {
            if (kb_mode == 1) {
                ui_view = 13;
                ai_send();
            } else if (kb_mode == 2) {
                ui_view = 26;
                term_run();
            } else {
                ui_view = 5;
            }
            dirty = 1;
            return;
        }
        return;
    }
    if (ey < 32) return;
    int row = -1;
    if (ey >= 32 && ey < 60) row = 0;
    else if (ey >= 64 && ey < 92) row = 1;
    else if (ey >= 96 && ey < 124) row = 2;
    if (row < 0) return;
    if (ex < 10) return;
    int col = (ex - 10) / 54;
    int kx = 10 + col * 54;
    if (col < 0 || col >= 10 || ex >= kx + 50) return;
    if (!kb_symbols && row == 2 && col == 0) {
        kb_shift = !kb_shift;
        dirty = 1;
        return;
    }
    const char *r0, *r1, *r2;
    kb_rows(&r0, &r1, &r2);
    char ch;
    if (kb_symbols) {
        ch = row == 0 ? r0[col] : row == 1 ? r1[col] : r2[col];
    } else {
        if (row == 0) ch = r0[col];
        else if (row == 1) ch = r1[col];
        else ch = r2[col - 1];
        if (kb_shift && ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
    }
    kb_append(ch);
    if (!kb_symbols) kb_shift = 0;
    dirty = 1;
}
static void stop_ext(void) {
    if (ext_pid > 0) {
        pid_t p = ext_pid;
        logmsg("ext stop %s pid=%d", ext_name, (int)p);
        kill(-p, SIGTERM);
        kill(p, SIGTERM);
        for (int i = 0; i < 20; i++) {
            int st;
            pid_t r = waitpid(p, &st, WNOHANG);
            if (r == p || r < 0) break;
            wd_feed();
            usleep(50000);
        }
        int st;
        if (waitpid(p, &st, WNOHANG) == 0) {
            kill(-p, SIGKILL);
            kill(p, SIGKILL);
            waitpid(p, &st, WNOHANG);
        }
    }
    ext_pid = -1;
    ext_name[0] = 0;
    ui_suspended = 0;
    suspend_touch_down = 0;
    suspend_touch_ms = 0;
    touch_slot = 0;
    dirty = 1;
}
static void launch_camera(void) {
    if (dict_pid > 0 || ext_pid > 0) return;
    const char *script = ROOT "/camera.sh";
    if (access(script, X_OK) != 0) {
        FILE *f = fopen(script, "w");
        if (f) {
            fputs("#!/bin/sh\nexec /usr/bin/video_preview -d /dev/video3\n", f);
            fclose(f);
            chmod(script, 0755);
        }
    }
    pid_t p = fork();
    if (p < 0) {
        show_msg("CAMERA FAIL", 2);
        return;
    }
    if (p == 0) {
        setpgid(0, 0);
        signal(SIGTERM, SIG_DFL);
        signal(SIGINT, SIG_DFL);
        signal(SIGPIPE, SIG_DFL);
        if (listen_fd >= 0) close(listen_fd);
        if (fb_fd >= 0) close(fb_fd);
        int lf = open(ROOT "/logs/camera.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (lf >= 0) {
            dup2(lf, 1);
            dup2(lf, 2);
            if (lf > 2) close(lf);
        }
        int dn = open("/dev/null", O_RDONLY);
        if (dn >= 0) {
            dup2(dn, 0);
            if (dn > 0) close(dn);
        }
        setenv("PATH", "/sbin:/usr/sbin:/bin:/usr/bin", 1);
        execl("/bin/sh", "sh", script, (char *)NULL);
        _exit(127);
    }
    setpgid(p, p);
    ext_pid = p;
    strncpy(ext_name, "camera", sizeof(ext_name) - 1);
    ui_suspended = 1;
    suspend_touch_down = 0;
    suspend_touch_ms = 0;
    touch_slot = 0;
    dirty = 1;
    logmsg("ext start camera pid=%d", (int)p);
}
static void stop_active_app(void) {
    if (dict_pid > 0) stop_dict();
    else if (ext_pid > 0) stop_ext();
}
static void pen_tip(void) {
    if (locked) return;
    if (dict_pid > 0) {
        logmsg("pen tip: app handles scan");
        return;
    }
    if (ext_pid > 0) return;
    if (stock_pid > 0) {
        if (ui_view == 12) {
            logmsg("pen tip: original app handles scan");
            return;
        }
        logmsg("pen tip: open original app");
        open_original();
        return;
    }
    logmsg("pen tip: open original app");
    open_original();
}
static void do_poweroff(void) {
    sync();
    logmsg("poweroff key");
    if (reboot(RB_POWER_OFF) != 0) system("poweroff");
}
static void quick_back(void) {
    if (locked) return;
    if (dict_pid > 0) {
        stop_dict();
        ui_view = 1;
        dirty = 1;
        return;
    }
    if (ext_pid > 0) {
        stop_ext();
        ui_view = 1;
        dirty = 1;
        return;
    }
    if (ui_view == 6) {
        ui_view = kb_mode == 1 ? 13 : 5;
        dirty = 1;
        return;
    }
    if (ui_view >= 8 && ui_view <= 10) {
        ui_view = 7;
        dirty = 1;
        return;
    }
    if (ui_view == 7) {
        ui_view = 1;
        dirty = 1;
        return;
    }
    if (ui_view == 11) {
        ui_view = 1;
        dirty = 1;
        return;
    }
    if (ui_view == 12) {
        ui_view = 1;
        input_grab(1);
        dirty = 1;
        return;
    }
    if (ui_view == 13) {
        ui_view = 11;
        dirty = 1;
        return;
    }
    if (ui_view == 15) {
        app_list_scan();
        ui_view = 11;
        dirty = 1;
        return;
    }
    if (ui_view == 16) {
        app_list_scan();
        ui_view = 11;
        dirty = 1;
        return;
    }
    if (ui_view == 18) {
        txt_progress_save();
        ui_view = txt_back_view;
        if (txt_back_view == 3) fm_reload();
        dirty = 1;
        return;
    }
    if (ui_view == 17 || ui_view == 19) {
        app_list_scan();
        ui_view = 11;
        dirty = 1;
        return;
    }
    if (ui_view == 14) {
        ui_view = 1;
        dirty = 1;
        return;
    }
    if (ui_view == 5 || ui_view == 4 || ui_view == 3 || ui_view == 2) {
        ui_view = 1;
        dirty = 1;
        return;
    }
    if (ui_view == 1) {
        ui_view = 0;
        dirty = 1;
    }
}
static void apps2_tap(int ex, int ey, int dx, int dy) {
    int total = launcher_total();
    int pages = (total + 7) / 8;
    if (pages < 1) pages = 1;
    if (abs(dy) > 40 && abs(dy) > abs(dx)) {
        if (dy < 0) {
            anim_mode = 2;
            ui_view = 0;
        } else {
            control_center_open();
        }
        dirty = 1;
        return;
    }
    if (abs(dx) > 30 && abs(dx) >= abs(dy)) {
        if (pages > 1) {
            int np = apps_scroll + (dx < 0 ? 1 : -1);
            if (np < 0) np = pages - 1;
            if (np >= pages) np = 0;
            if (np != apps_scroll) {
                apps_scroll = np;
                anim_force = 1;
                anim_mode = (dx < 0) ? 0 : 3;
                dirty = 1;
            }
        }
        return;
    }
    if (abs(dx) > 12 || abs(dy) > 12) return;
    if (ey < 28 && ex >= 330 && ex < 410) {
        if (pages > 1) {
            apps_scroll = (apps_scroll + 1) % pages;
            anim_force = 1;
            anim_mode = 0;
            dirty = 1;
        }
        return;
    }
    if (ey < 34 || ey > 158) return;
    int col = (ex - 8) / 138, row = (ey - 34) / 64;
    if (col < 0 || col > 3 || row < 0 || row > 1) return;
    int idx = apps_scroll * 8 + row * 4 + col;
    if (idx < 0 || idx >= total) return;
    if (ex >= 8 + col * 138 + 130 || ey >= 34 + row * 64 + 58) return;
    if (idx < LINKS_COUNT) {
        logmsg("home tap %s", LINKS[idx].label);
        launcher_do_action(LINKS[idx].action);
    } else {
        int ai = launcher_app_index(idx - LINKS_COUNT);
        if (ai >= 0) launch_app_id(app_list[ai].id, -1);
    }
    dirty = 1;
}
static void ai_tap(int ex, int ey) {
    if (ex < 80 && ey < 32) {
        ui_view = 11;
        dirty = 1;
        return;
    }
    if (ey >= 30 && ey < 62) {
        kb_mode = 1;
        kb_shift = 0;
        kb_symbols = 0;
        ui_view = 6;
        dirty = 1;
        return;
    }
    if (ey >= 132 && ey < 160) {
        if (ex >= 10 && ex < 130) {
            kb_mode = 1;
            kb_shift = 0;
            kb_symbols = 0;
            ui_view = 6;
            dirty = 1;
            return;
        }
        if (ex >= 140 && ex < 260) {
            ai_send();
            return;
        }
        if (ex >= 270 && ex < 390) {
            ai_prompt[0] = 0;
            ai_answer[0] = 0;
            ai_status[0] = 0;
            dirty = 1;
            return;
        }
    }
}
static void touch_map(int raw_x, int raw_y, int *px, int *py) {
    /* This panel's absinfo advertises X 0..170 / Y 0..540, but the events
       actually carry the long axis (0..559) on ABS_MT_POSITION_X and the
       short axis (0..169) on ABS_MT_POSITION_Y.  The UI is landscape, so
       map raw X directly to physical X and raw Y directly to physical Y. */
    int x = raw_x;
    int y = raw_y;
    if (x < 0) x = 0;
    if (x > 559) x = 559;
    if (y < 0) y = 0;
    if (y > 169) y = 169;
    int px_ = (int)((long)x * (ui_w > 1 ? ui_w - 1 : 0) / 559);
    int py_ = (int)((long)y * (ui_h > 1 ? ui_h - 1 : 0) / 169);
    if (px_ < 0) px_ = 0;
    if (px_ >= ui_w) px_ = ui_w - 1;
    if (py_ < 0) py_ = 0;
    if (py_ >= ui_h) py_ = ui_h - 1;
    *px = px_;
    *py = py_;
}
static void touch_gesture(int sx, int sy, int ex, int ey, int dur) {
    if (wake_ignore_touch) {
        wake_ignore_touch = 0;
        return;
    }
    int dx = ex - sx, dy = ey - sy;
    if (screen_off) {
        return;
    }
    if (locked) {
        if (!lock_entry_visible) {
            if (dy > 30 && abs(dy) > abs(dx)) {
                lock_entry_visible = 1;
                pin_entry[0] = 0;
                dirty = 1;
            }
        } else {
            if (dy < -30 && abs(dy) > abs(dx)) {
                lock_entry_visible = 0;
                pin_entry[0] = 0;
                dirty = 1;
                return;
            }
            lock_tap(ex, ey);
        }
        return;
    }

    if (confirm_action) {
        if (ex >= 180 && ex <= 270 && ey >= 92 && ey <= 120) {
            confirm_action = 0;
            do_reboot();
            return;
        }
        confirm_action = 0;
        dirty = 1;
        return;
    }

    if (ui_view == 2) {
        if (ex < 80 && ey < 32) {
            ui_view = 1;
            dirty = 1;
            return;
        }
        if (ey >= 32 && ey < 64) {
            if (ex < 140) {
                auto_off_sec = auto_off_sec > 0 ? 0 : 10;
                save_settings();
                dirty = 1;
                return;
            }
            if (ex < 272) {
                standby_toggle();
                dirty = 1;
                return;
            }
            if (ex < 404) {
                auto_lock = !auto_lock;
                save_settings();
                dirty = 1;
                return;
            }
            if (ex < 536) {
                if (pin[0]) {
                    pin[0] = 0;
                    save_settings();
                    show_msg("PIN 已关闭", 2);
                } else {
                    snprintf(pin, sizeof pin, "1234");
                    save_settings();
                    show_msg("PIN 已设为 1234", 2);
                }
                dirty = 1;
                return;
            }
        }
        if (ex >= 24 && ex <= 320 && ey >= 100 && ey <= 124) {
            int b = 1 + (ex - 24) * 9 / 296;
            if (b < 1) b = 1;
            if (b > 10) b = 10;
            brightness = b;
            apply_brightness(brightness);
            save_settings();
            dirty = 1;
            return;
        }
        if (ex >= 24 && ex <= 320 && ey >= 140 && ey <= 164) {
            int vol = (ex - 24) * 100 / 296;
            if (vol < 0) vol = 0;
            if (vol > 100) vol = 100;
            volume = vol;
            apply_volume(volume);
            save_settings();
            dirty = 1;
            return;
        }
        if (ex >= 356 && ex <= 536) {
            if (ey >= 76 && ey < 100) {
                char fn[64];
                if (screenshot_save(fn, sizeof fn) == 0) show_msg("已截图", 1);
                else show_msg("截图失败", 2);
                return;
            }
            if (ey >= 104 && ey < 128) {
                ui_view = 5;
                dirty = 1;
                return;
            }
            if (ey >= 132 && ey < 156) {
                lock_engage();
                return;
            }
        }
        return;
    }
    if (ui_view == 3) {
        file_tap(ex, ey, dx, dy);
        return;
    }
    if (ui_view == 4) {
        music_tap(ex, ey);
        return;
    }
    if (ui_view == 5) {
        wifi_tap(ex, ey);
        return;
    }
    if (ui_view == 6) {
        kb_tap(ex, ey);
        return;
    }
    if (ui_view == 7) {
        games_tap(ex, ey);
        return;
    }
    if (ui_view == 8) {
        game_2048_tap(ex, ey, dx, dy, dur);
        return;
    }
    if (ui_view == 9) {
        game_snake_tap(ex, ey, dx, dy);
        return;
    }
    if (ui_view == 10) {
        game_ttt_tap(ex, ey);
        return;
    }
    if (ui_view == 1 || ui_view == 11) {
        apps2_tap(ex, ey, dx, dy);
        return;
    }
    if (ui_view == 12) return;
    if (ui_view == 13) {
        ai_tap(ex, ey);
        return;
    }
    if (ui_view == 14) {
        store_tap(ex, ey, dx, dy);
        return;
    }
    if (ui_view == 15) {
        pomo_tap(ex, ey);
        return;
    }
    if (ui_view == 16) {
        ne_tap(ex, ey, dx, dy);
        return;
    }
    if (ui_view == 17) {
        book_tap(ex, ey, dx, dy);
        return;
    }
    if (ui_view == 18) {
        txt_tap(ex, ey, dx, dy);
        return;
    }
    if (ui_view == 19) {
        sched_tap(ex, ey, dx, dy);
        return;
    }
    if (ui_view == 21) {
        if (abs(dy) > 40 && abs(dy) > abs(dx)) {
            if (dy < 0) {
                anim_mode = 2;
                ui_view = cc_prev_view;
                dirty = 1;
            }
            return;
        }
        control_center_tap(ex, ey);
        return;
    }
    if (ui_view == 22) {
        dice_tap(ex, ey);
        return;
    }
    if (ui_view == 23) {
        rps_tap(ex, ey);
        return;
    }
    if (ui_view == 24) {
        mole_tap(ex, ey);
        return;
    }
    if (ui_view == 25) {
        img_tap(ex, ey, dx, dy);
        return;
    }
    if (ui_view == 26) {
        term_tap(ex, ey, dx, dy);
        return;
    }
    if (ui_view == 27) {
        am_tap(ex, ey, dx, dy);
        return;
    }
    if (ui_view == 29) {
        widgets_tap(ex, ey, dx, dy);
        return;
    }

    int dot_y = (ui_view == 0) ? 156 : 14;
    if (ey >= dot_y - 12 && ey <= dot_y + 12) {
        if (ex >= ui_w - 44 && ex <= ui_w - 28) {
            ui_view = 0;
            dirty = 1;
            return;
        }
        if (ex >= ui_w - 28 && ex <= ui_w - 12) {
            ui_view = 1;
            dirty = 1;
            return;
        }
    }

    if (abs(dy) > 50 && abs(dy) > abs(dx) * 3 / 2) {
        if (ui_view == 0 && dy > 0) {
            control_center_open();
        } else if (ui_view == 0 && dy < 0) {
            anim_mode = 2;
            widgets_page_open();
        } else if (ui_view == 1 && dy < 0) {
            anim_mode = 2;
            ui_view = 0;
            dirty = 1;
        } else if (ui_view == 1 && dy > 0) {
            control_center_open();
        }
        return;
    }

    if (abs(dx) > 50 && abs(dx) > abs(dy) * 3 / 2) {
        if (ui_view == 0 && dx < 0) {
            anim_mode = 0;
            ui_view = 1;
            dirty = 1;
        } else if (ui_view == 1 && dx > 0) {
            anim_mode = 3;
            ui_view = 0;
            dirty = 1;
        }
        return;
    }

    if (abs(dx) < 20 && abs(dy) < 20 && dur < 800 && ui_view == 1) {
        for (int i = 0; i < HOME_TILES_COUNT; i++) {
            if (ex >= HOME_TILES[i].x && ex < HOME_TILES[i].x + HOME_TILES[i].w &&
                ey >= HOME_TILES[i].y && ey < HOME_TILES[i].y + HOME_TILES[i].h) {
                logmsg("home tap %s", HOME_TILES[i].label);
                switch (HOME_TILES[i].action) {
                case 0: launch_dict(-1); break;
                case 1:
                    music_reload();
                    ui_view = 4;
                    dirty = 1;
                    break;
                case 2: file_page_open(); break;
                case 3: ui_view = 2; dirty = 1; break;
                case 4: open_original(); break;
                case 5: confirm_action = 2; dirty = 1; break;
                case 6: ui_view = 5; dirty = 1; break;
                case 7: ui_view = 7; dirty = 1; break;
                case 8: app_list_scan(); ui_view = 11; dirty = 1; break;
                case 9: store_page_open(); break;
                }
                return;
            }
        }
    }
}
static void touch_init(void) {
    if (getenv("PANEL_NOTOUCH")) {
        logmsg("touch disabled by env");
        return;
    }
    touch_fd = open(TOUCH_DEV, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (touch_fd < 0) {
        logmsg("touch open failed: %s", strerror(errno));
        return;
    }
    struct input_absinfo ax, ay;
    memset(&ax, 0, sizeof ax);
    memset(&ay, 0, sizeof ay);
    if (ioctl(touch_fd, EVIOCGABS(ABS_MT_POSITION_X), &ax) == 0) {
        touch_minx = ax.minimum;
        touch_maxx = ax.maximum;
    }
    if (ioctl(touch_fd, EVIOCGABS(ABS_MT_POSITION_Y), &ay) == 0) {
        touch_miny = ay.minimum;
        touch_maxy = ay.maximum;
    }
    if (touch_maxx <= touch_minx) {
        touch_minx = 0;
        touch_maxx = 170;
    }
    if (touch_maxy <= touch_miny) {
        touch_miny = 0;
        touch_maxy = 540;
    }
    logmsg("touch x=%d..%d y=%d..%d", touch_minx, touch_maxx, touch_miny, touch_maxy);
    logmsg("touch map: raw X=long(0..559)->phys X, raw Y=short(0..169)->phys Y");
}
static void handle_touch_input(void) {
    if (touch_fd < 0) return;
    struct input_event ev;
    for (;;) {
        ssize_t n = read(touch_fd, &ev, sizeof ev);
        if (n < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) break;
            if (errno == EINTR) continue;
            break;
        }
        if (n != (ssize_t)sizeof ev) break;
        if (ev.type == EV_KEY && ev.code == BTN_TOUCH && ev.value == 1) {
            last_activity_ms = now_ms();
            if (screen_off) {
                long now = now_ms();
                if (off_tap_pending && now - off_tap_ms <= 800) {
                    off_tap_pending = 0;
                    screen_off_set(0);
                    wake_ignore_touch = 1;
                } else {
                    off_tap_pending = 1;
                    off_tap_ms = now;
                }
            }
        }
        if (ui_suspended) {
            touch_down = 0;
            touch_pending_down = 0;
            touch_pending_up = 0;
            if (ev.type == EV_ABS) {
                if (ev.code == ABS_MT_SLOT) {
                    touch_slot = ev.value;
                } else if (ev.code == ABS_MT_TRACKING_ID && touch_slot == 0) {
                    if (ev.value >= 0) {
                        if (!suspend_touch_down) {
                            suspend_touch_down = 1;
                            suspend_touch_ms = now_ms();
                        }
                    } else {
                        suspend_touch_down = 0;
                    }
                }
            } else if (ev.type == EV_KEY && ev.code == BTN_TOUCH) {
                if (ev.value) {
                    if (!suspend_touch_down) {
                        suspend_touch_down = 1;
                        suspend_touch_ms = now_ms();
                    }
                } else {
                    suspend_touch_down = 0;
                }
            }
            continue;
        }
        if (ev.type == EV_ABS) {
            if (ev.code == ABS_MT_SLOT) {
                touch_slot = ev.value;
            } else if (ev.code == ABS_MT_POSITION_X) {
                if (touch_slot == 0) touch_raw_x = ev.value;
            } else if (ev.code == ABS_MT_POSITION_Y) {
                if (touch_slot == 0) touch_raw_y = ev.value;
            } else if (ev.code == ABS_MT_TRACKING_ID) {
                if (touch_slot == 0) {
                    if (ev.value >= 0) touch_pending_down = 1;
                    else touch_pending_up = 1;
                }
            }
        } else if (ev.type == EV_KEY) {
            if (ev.code == BTN_TOUCH) {
                if (ev.value) touch_pending_down = 1;
                else touch_pending_up = 1;
            }
        } else if (ev.type == EV_SYN && ev.code == SYN_REPORT) {
            if (touch_pending_down && !touch_down) {
                touch_down = 1;
                touch_map(touch_raw_x, touch_raw_y, &touch_start_x, &touch_start_y);
                touch_start_ms = now_ms();
            }
            if (touch_pending_up && touch_down) {
                touch_down = 0;
                int ex, ey;
                touch_map(touch_raw_x, touch_raw_y, &ex, &ey);
                long dur = now_ms() - touch_start_ms;
                logmsg("touch raw=(%d,%d) phys=(%d,%d)->(%d,%d) %ldms",
                       touch_raw_x, touch_raw_y, touch_start_x, touch_start_y, ex, ey, dur);
                touch_gesture(touch_start_x, touch_start_y, ex, ey, (int)dur);
            }
            touch_pending_down = 0;
            touch_pending_up = 0;
        }
    }
}

static void keys_init(void) {
    key_fd0 = open("/dev/input/event0", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    key_fd3 = open("/dev/input/event3", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    logmsg("keys: event0=%d event3=%d", key_fd0, key_fd3);
}
static void input_grab(int on) {
    int v = on ? 1 : 0;
    if (touch_fd >= 0) ioctl(touch_fd, EVIOCGRAB, v);
    if (key_fd3 >= 0) ioctl(key_fd3, EVIOCGRAB, v);
    if (key_fd0 >= 0) ioctl(key_fd0, EVIOCGRAB, 1);
    FILE *f = fopen("/tmp/stock_input_enabled", "w");
    if (f) {
        fputc(on ? '0' : '1', f);
        fclose(f);
    }
    logmsg("input grab %d", on);
}
/* Foreground Xiangsu app mode: release touch + side keys to the app while
   keeping the hidden stock app blocked (flag stays 0). */
static void app_input_release(int release) {
    int v = release ? 0 : 1;
    if (touch_fd >= 0) ioctl(touch_fd, EVIOCGRAB, v);
    if (key_fd3 >= 0) ioctl(key_fd3, EVIOCGRAB, v);
    if (key_fd0 >= 0) ioctl(key_fd0, EVIOCGRAB, 1);
    FILE *f = fopen("/tmp/stock_input_enabled", "w");
    if (f) {
        fputc('0', f);
        fclose(f);
    }
    logmsg("app input release %d", release);
}
static void handle_key_input(int fd, int devno) {
    if (fd < 0) return;
    struct input_event ev;
    for (;;) {
        ssize_t n = read(fd, &ev, sizeof ev);
        if (n < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) break;
            if (errno == EINTR) continue;
            break;
        }
        if (n != (ssize_t)sizeof ev) break;
        if (ev.type == EV_KEY) {
            if (ui_suspended && ev.code != 116) continue; /* foreground app owns side keys */
            if (ev.value != 2)
                logmsg("key dev%d code=%d value=%d", devno, ev.code, ev.value);
            last_activity_ms = now_ms();
            if (ev.code == 116) {
                if (ev.value == 1) {
                    power_key_down = 1;
                    power_key_down_ms = now_ms();
                    if (key_back_down && !shot_combo) {
                        shot_combo = 1;
                        char fn[64];
                        if (screenshot_save(fn, sizeof fn) == 0) show_msg("已截图", 1);
                        else show_msg("截图失败", 2);
                    }
                } else if (ev.value == 0 && power_key_down) {
                    long held = now_ms() - power_key_down_ms;
                    power_key_down = 0;
                    if (shot_combo) shot_combo = 0;
                    else if (held >= 2000) do_poweroff();
                    else screen_off_set(!screen_off);
                }
            } else if (ev.code == 115) {
                if (ev.value == 1) {
                    key_back_down = 1;
                    if (power_key_down && !shot_combo) {
                        shot_combo = 1;
                        char fn[64];
                        if (screenshot_save(fn, sizeof fn) == 0) show_msg("已截图", 1);
                        else show_msg("截图失败", 2);
                    }
                } else if (ev.value == 0 && key_back_down) {
                    key_back_down = 0;
                    if (shot_combo) shot_combo = 0;
                    else quick_back();
                }
            } else if (ev.value == 1) {
                if (ev.code == 106) pen_tip();
            }
        }
    }
}

/* ---------- HTTP ---------- */
static void send_all(int fd, const void *buf, size_t n) {
    const char *p = (const char *)buf;
    while (n > 0) {
        ssize_t w = send(fd, p, n, 0);
        if (w < 0) {
            if (errno == EINTR) continue;
            break;
        }
        if (w == 0) break;
        p += w;
        n -= (size_t)w;
    }
}
static void http_reply(int fd, int code, const char *type, const void *body, size_t n) {
    const char *st = "200 OK";
    switch (code) {
    case 204: st = "204 No Content"; break;
    case 400: st = "400 Bad Request"; break;
    case 404: st = "404 Not Found"; break;
    case 405: st = "405 Method Not Allowed"; break;
    case 409: st = "409 Conflict"; break;
    case 413: st = "413 Payload Too Large"; break;
    case 500: st = "500 Internal Server Error"; break;
    default: break;
    }
    char h[512];
    int hn = snprintf(h, sizeof h,
                      "HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\n"
                      "Connection: close\r\nCache-Control: no-store\r\n\r\n",
                      st, type, n);
    send_all(fd, h, (size_t)hn);
    if (n > 0 && body) send_all(fd, body, n);
}
static void http_json(int fd, int code, const char *json) {
    http_reply(fd, code, "application/json; charset=utf-8", json, strlen(json));
}
static void err_json(int fd, int code, const char *msg) {
    Str s = {0};
    str_add(&s, "{\"error\":");
    str_json(&s, msg);
    str_add(&s, "}");
    http_json(fd, code, s.p);
    free(s.p);
}
static const char *ctype_for(const char *name) {
    const char *e = strrchr(name, '.');
    if (!e) return "application/octet-stream";
    if (!strcasecmp(e, ".mp3")) return "audio/mpeg";
    if (!strcasecmp(e, ".wav")) return "audio/wav";
    if (!strcasecmp(e, ".jpg") || !strcasecmp(e, ".jpeg")) return "image/jpeg";
    if (!strcasecmp(e, ".png")) return "image/png";
    if (!strcasecmp(e, ".gif")) return "image/gif";
    if (!strcasecmp(e, ".webp")) return "image/webp";
    if (!strcasecmp(e, ".bmp")) return "image/bmp";
    if (!strcasecmp(e, ".txt")) return "text/plain; charset=utf-8";
    return "application/octet-stream";
}
static void serve_index(int fd) {
    FILE *f = fopen(WWW_INDEX, "rb");
    if (!f) {
        const char *m = "PenOS Lite: /sys_data/panel/www/index.html missing\n";
        http_reply(fd, 500, "text/plain; charset=utf-8", m, strlen(m));
        return;
    }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz < 0 || sz > 2 * 1024 * 1024) {
        fclose(f);
        err_json(fd, 500, "index size error");
        return;
    }
    char *buf = malloc((size_t)sz + 1);
    if (!buf) {
        fclose(f);
        err_json(fd, 500, "oom");
        return;
    }
    size_t got = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    http_reply(fd, 200, "text/html; charset=utf-8", buf, got);
    free(buf);
}
static void serve_media(int fd, const char *dir, const char *name, int inline_mode) {
    const char *base = dir_base(dir);
    if (!base || !safe_name(name)) {
        err_json(fd, 400, "bad request");
        return;
    }
    char path[PATH_MAX];
    snprintf(path, sizeof path, "%s/%s", base, name);
    struct stat st;
    if (stat(path, &st) != 0 || !S_ISREG(st.st_mode)) {
        err_json(fd, 404, "not found");
        return;
    }
    int f = open(path, O_RDONLY);
    if (f < 0) {
        err_json(fd, 500, "open failed");
        return;
    }
    char enc[1024];
    pct_encode(name, enc, sizeof enc);
    char h[1400];
    int hn = snprintf(h, sizeof h,
                      "HTTP/1.1 200 OK\r\nContent-Type: %s\r\nContent-Length: %lld\r\n"
                      "Connection: close\r\nCache-Control: no-store\r\n"
                      "Content-Disposition: %s; filename*=UTF-8''%s\r\n\r\n",
                      ctype_for(name), (long long)st.st_size,
                      inline_mode ? "inline" : "attachment", enc);
    send_all(fd, h, (size_t)hn);
    char buf[65536];
    ssize_t n;
    while ((n = read(f, buf, sizeof buf)) > 0) {
        send_all(fd, buf, (size_t)n);
        wd_feed();
    }
    close(f);
}
static void api_status(int fd) {
    char ip[64] = "";
    int has_ip = (get_ip(ip, sizeof ip) == 0);
    Str s = {0};
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    char tb[32];
    strftime(tb, sizeof tb, "%Y-%m-%d %H:%M:%S", &tm);
    str_add(&s, "{\"ip\":");
    str_json(&s, has_ip ? ip : "");
    str_printf(&s, ",\"port\":%d,\"brightness\":%d,\"volume\":%d,\"playing\":%s,\"play\":",
               port_num, brightness, volume, play_pid > 0 ? "true" : "false");
    str_json(&s, play_name);
    str_printf(&s, ",\"dict\":%s,\"watchdog\":%s,\"view\":%d,\"confirm\":%d,\"screen_w\":%d,\"screen_h\":%d,\"wallpaper\":%s,\"ai\":%s,\"ai_loading\":%s,\"version\":\"0.14\",\"model\":\"%s\"",
               dict_pid > 0 ? "true" : "false", wd_fd >= 0 ? "true" : "false",
               ui_view, confirm_action, ui_w, ui_h, wallpaper ? "true" : "false",
               ai_key[0] ? "true" : "false", ai_loading ? "true" : "false", PANEL_MODEL);
    str_printf(&s, ",\"pomo_running\":%s,\"pomo_mode\":%d,\"pomo_remaining\":%d,\"pomo_done\":%d",
               pomo_running ? "true" : "false", pomo_mode, pomo_remaining, pomo_done);
    str_printf(&s, ",\"store_loading\":%s,\"store_count\":%d,\"store_installing\":",
               store_loading ? "true" : "false", store_count);
    str_json(&s, store_installing);
    str_add(&s, ",\"store_status\":");
    str_json(&s, store_status);
    str_printf(&s, ",\"ne_loading\":%s,\"ne_count\":%d,\"ne_busy\":%s",
               ne_loading ? "true" : "false", ne_count, ne_dl_pid > 0 ? "true" : "false");
    str_add(&s, ",\"ne_status\":");
    str_json(&s, ne_status);
    str_printf(&s, ",\"temp\":%d,\"flash\":%s,\"ftp\":%s", cpu_temp_c,
               flash_on ? "true" : "false", ftp_on ? "true" : "false");
    str_printf(&s, ",\"locked\":%s,\"pin\":%s", locked ? "true" : "false",
               pin[0] ? "true" : "false");
    str_printf(&s, ",\"battery\":%d,\"charging\":%s,\"standby\":%s", battery_pct,
               charging ? "true" : "false", standby ? "true" : "false");
    str_printf(&s, ",\"clock_flip\":%s", clock_flip ? "true" : "false");
    str_add(&s, ",\"home_custom\":");
    str_json(&s, home_custom);
    str_printf(&s, ",\"auto_off\":%d,\"auto_lock\":%s,\"clock_color\":\"%06X\"", auto_off_sec, auto_lock ? "true" : "false", (unsigned)clock_color);
    str_add(&s, ",\"time\":");
    str_json(&s, tb);
    str_add(&s, "}");
    http_json(fd, 200, s.p);
    free(s.p);
}
static void api_files(int fd, const char *dir) {
    const char *base = dir_base(dir);
    if (!base) {
        err_json(fd, 400, "bad dir");
        return;
    }
    DIR *d = opendir(base);
    if (!d) {
        err_json(fd, 500, "open dir failed");
        return;
    }
    Str s = {0};
    str_add(&s, "{\"dir\":");
    str_json(&s, dir);
    str_add(&s, ",\"files\":[");
    struct dirent *de;
    int first = 1;
    while ((de = readdir(d))) {
        if (de->d_name[0] == '.') continue;
        char p[PATH_MAX];
        snprintf(p, sizeof p, "%s/%s", base, de->d_name);
        struct stat st;
        if (stat(p, &st) != 0 || !S_ISREG(st.st_mode)) continue;
        if (!first) str_add(&s, ",");
        str_add(&s, "{\"name\":");
        str_json(&s, de->d_name);
        str_printf(&s, ",\"size\":%lld}", (long long)st.st_size);
        first = 0;
    }
    closedir(d);
    str_add(&s, "]}");
    http_json(fd, 200, s.p);
    free(s.p);
}
static void api_delete(int fd, const char *query) {
    char dir[32] = "music", name[256] = "";
    kv_get(query, "dir", dir, sizeof dir);
    kv_get(query, "name", name, sizeof name);
    const char *base = dir_base(dir);
    if (!base || !safe_name(name)) {
        err_json(fd, 400, "bad file");
        return;
    }
    if (play_pid > 0 && !strcmp(play_name, name)) stop_play();
    char p[PATH_MAX];
    snprintf(p, sizeof p, "%s/%s", base, name);
    if (unlink(p) != 0) {
        if (errno == ENOENT) err_json(fd, 404, "not found");
        else err_json(fd, 500, "unlink failed");
        return;
    }
    refresh_counts();
    dirty = 1;
    http_json(fd, 200, "{\"ok\":true}");
}
static void api_ai_ask(int fd, const char *body) {
    char text[512];
    if (kv_get(body, "text", text, sizeof text) != 0 || !text[0]) {
        err_json(fd, 400, "missing text");
        return;
    }
    strncpy(ai_prompt, text, sizeof ai_prompt - 1);
    ai_prompt[sizeof ai_prompt - 1] = 0;
    ai_answer[0] = 0;
    ai_status[0] = 0;
    ui_view = 13;
    confirm_action = 0;
    dirty = 1;
    ai_send();
    http_json(fd, 200, "{\"ok\":true}");
}
static void api_config(int fd, const char *body) {
    char v[512];
    if (kv_get(body, "brightness", v, sizeof v) == 0) {
        int b = atoi(v);
        if (b < 0) b = 0;
        if (b > 10) b = 10;
        brightness = b;
        apply_brightness(b);
    }
    if (kv_get(body, "volume", v, sizeof v) == 0) {
        int x = atoi(v);
        if (x < 0) x = 0;
        if (x > 100) x = 100;
        volume = x;
        apply_volume(x);
    }
    if (kv_get(body, "ai_key", v, sizeof v) == 0) {
        strncpy(ai_key, v, sizeof ai_key - 1);
        ai_key[sizeof ai_key - 1] = 0;
    }
    if (kv_get(body, "ai_model", v, sizeof v) == 0 && v[0]) {
        strncpy(ai_model, v, sizeof ai_model - 1);
        ai_model[sizeof ai_model - 1] = 0;
    }
    if (kv_get(body, "pin", v, sizeof v) == 0) {
        if (!v[0]) pin[0] = 0;
        else if (strlen(v) == 4 && strspn(v, "0123456789") == 4)
            snprintf(pin, sizeof pin, "%s", v);
    }
    if (kv_get(body, "standby", v, sizeof v) == 0) {
        standby = atoi(v) ? 1 : 0;
        if (standby && stock_pid > 0) {
            if (ui_view == 12) ui_view = 0;
            stop_stock();
        }
    }
    if (kv_get(body, "clock_flip", v, sizeof v) == 0) clock_flip = atoi(v) ? 1 : 0;
    if (kv_get(body, "clock_color", v, sizeof v) == 0) {
        clock_color = (uint32_t)(strtoul(v, NULL, 16) & 0xFFFFFFu);
        dirty = 1;
    }
    if (kv_get(body, "auto_lock", v, sizeof v) == 0) auto_lock = atoi(v) ? 1 : 0;
    if (kv_get(body, "auto_off", v, sizeof v) == 0) {
        int n = atoi(v);
        if (n < 0) n = 0;
        if (n > 600) n = 600;
        auto_off_sec = n;
    }
    if (kv_get(body, "home_custom", v, sizeof v) == 0) {
        for (char *p = v; *p; p++)
            if (*p == '\n' || *p == '\r') *p = ' ';
        snprintf(home_custom, sizeof home_custom, "%s", v);
        dirty = 1;
    }
    save_settings();
    dirty = 1;
    http_json(fd, 200, "{\"ok\":true}");
}
static void api_store(int fd, int force) {
    if (!store_loaded) store_load_cached();
    if (force || (store_count == 0 && !store_loading)) {
        if (store_fetch_pid < 0) store_fetch_start_src(STORE_SRC_XS);
        if (store_gh_pid < 0) store_fetch_start_src(STORE_SRC_GH);
    }
    Str s = {0};
    str_add(&s, "{\"loading\":");
    str_add(&s, store_loading ? "true" : "false");
    str_add(&s, ",\"installing\":");
    str_json(&s, store_installing);
    str_add(&s, ",\"status\":");
    str_json(&s, store_status);
    str_printf(&s, ",\"sources\":{\"xiangsu\":%d,\"github\":%d}",
               store_xs_count, store_gh_count);
    str_add(&s, ",\"apps\":[");
    for (int i = 0; i < store_count; i++) {
        StoreApp *a = &store_apps[i];
        char inst[64] = "";
        int has = store_installed_ver(a->id, inst, sizeof inst) == 0;
        if (i) str_add(&s, ",");
        str_add(&s, "{\"id\":");
        str_json(&s, a->id);
        str_add(&s, ",\"name\":");
        str_json(&s, a->name);
        str_add(&s, ",\"summary\":");
        str_json(&s, a->summary);
        str_add(&s, ",\"category\":");
        str_json(&s, a->category);
        str_add(&s, ",\"source\":");
        str_json(&s, a->source == STORE_SRC_GH ? "github" : "xiangsu");
        str_add(&s, ",\"version\":");
        str_json(&s, a->version);
        str_add(&s, ",\"minPanelVersion\":");
        str_json(&s, a->minver);
        str_printf(&s, ",\"size\":%lld,\"installing\":%s,\"installed\":",
                   a->size,
                   (store_install_pid > 0 && !strcmp(store_installing, a->id)) ? "true"
                                                                               : "false");
        if (has) str_json(&s, inst);
        else str_add(&s, "null");
        str_add(&s, "}");
    }
    str_add(&s, "]}");
    http_json(fd, 200, s.p);
    free(s.p);
}
static void api_store_install(int fd, const char *query) {
    char id[64] = "";
    if (kv_get(query, "id", id, sizeof id) != 0 || !id[0]) {
        err_json(fd, 400, "missing id");
        return;
    }
    StoreApp *a = NULL;
    for (int i = 0; i < store_count; i++)
        if (!strcmp(store_apps[i].id, id)) {
            a = &store_apps[i];
            break;
        }
    if (!a) {
        err_json(fd, 404, "app not found");
        return;
    }
    if (store_install_pid > 0) {
        err_json(fd, 409, "install in progress");
        return;
    }
    store_install_start(id);
    if (store_install_pid <= 0) {
        err_json(fd, 500, "install failed to start");
        return;
    }
    http_json(fd, 200, "{\"ok\":true}");
}
static void api_pomodoro(int fd, const char *query, const char *body) {
    char action[16] = "";
    char v[16] = "";
    if (kv_get(query, "action", action, sizeof action) != 0)
        kv_get(body, "action", action, sizeof action);
    if (!action[0]) {
        err_json(fd, 400, "missing action");
        return;
    }
    if (!strcmp(action, "start"))
        pomo_start();
    else if (!strcmp(action, "pause"))
        pomo_pause();
    else if (!strcmp(action, "toggle"))
        pomo_toggle();
    else if (!strcmp(action, "reset"))
        pomo_reset();
    else if (!strcmp(action, "mode")) {
        int m = 0;
        if (kv_get(query, "mode", v, sizeof v) != 0)
            kv_get(body, "mode", v, sizeof v);
        pomo_set_mode(atoi(v));
    } else {
        err_json(fd, 400, "unknown action");
        return;
    }
    http_json(fd, 200, "{\"ok\":true}");
}
/* ---------- NetEase Cloud Music (search + free-track download, no login) ---------- */
static void ne_url_encode(const char *in, char *out, size_t cap) {
    static const char *hex = "0123456789ABCDEF";
    size_t o = 0;
    for (const unsigned char *p = (const unsigned char *)in; *p && o + 4 < cap; p++) {
        unsigned char c = *p;
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') {
            out[o++] = (char)c;
        } else {
            out[o++] = '%';
            out[o++] = hex[c >> 4];
            out[o++] = hex[c & 15];
        }
    }
    out[o] = 0;
}
static int ne_helper(const char *url, const char *outpath, int timeout_ms) {
    pid_t p = fork();
    if (p < 0) return -1;
    if (p == 0) {
        setpgid(0, 0);
        signal(SIGTERM, SIG_DFL);
        signal(SIGINT, SIG_DFL);
        signal(SIGPIPE, SIG_DFL);
        if (listen_fd >= 0) close(listen_fd);
        if (touch_fd >= 0) close(touch_fd);
        if (key_fd0 >= 0) close(key_fd0);
        if (key_fd3 >= 0) close(key_fd3);
        if (fb_fd >= 0) close(fb_fd);
        int lf = open(ROOT "/logs/netease.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (lf >= 0) {
            dup2(lf, 1);
            dup2(lf, 2);
            if (lf > 2) close(lf);
        }
        int dn = open("/dev/null", O_RDONLY);
        if (dn >= 0) {
            dup2(dn, 0);
            if (dn > 0) close(dn);
        }
        execl(ROOT "/store_get", "store_get", url, outpath, (char *)NULL);
        _exit(127);
    }
    setpgid(p, p);
    int st = -1;
    long deadline = now_ms() + timeout_ms;
    for (;;) {
        pid_t r = waitpid(p, &st, WNOHANG);
        if (r == p) return (WIFEXITED(st) && WEXITSTATUS(st) == 0) ? 0 : -1;
        if (r < 0) return -1;
        if (now_ms() > deadline) {
            kill(-p, SIGKILL);
            kill(p, SIGKILL);
            waitpid(p, NULL, 0);
            return -2;
        }
        wd_feed();
        struct timespec ts = {0, 50000000L};
        nanosleep(&ts, NULL);
    }
}
static void ne_song_walk(const char *obj, size_t olen, long long *id,
                         char *name, size_t ncap, char *artist, size_t acap, int *fee) {
    *id = 0;
    name[0] = 0;
    artist[0] = 0;
    *fee = -1;
    size_t i = 1;
    while (i < olen) {
        while (i < olen && (obj[i] == ' ' || obj[i] == ',' || obj[i] == '\n' ||
                            obj[i] == '\r' || obj[i] == '\t'))
            i++;
        if (i >= olen || obj[i] == '}') break;
        if (obj[i] != '"') {
            i++;
            continue;
        }
        size_t ks = i + 1, ke = ks;
        while (ke < olen && obj[ke] != '"') {
            if (obj[ke] == '\\') ke++;
            ke++;
        }
        if (ke >= olen) break;
        size_t klen = ke - ks;
        i = ke + 1;
        while (i < olen && obj[i] != ':') i++;
        if (i >= olen) break;
        i++;
        while (i < olen && (obj[i] == ' ' || obj[i] == '\n' || obj[i] == '\r' ||
                            obj[i] == '\t'))
            i++;
        if (i >= olen) break;
        if (obj[i] == '"') {
            size_t vs = i + 1, ve = vs;
            while (ve < olen && obj[ve] != '"') {
                if (obj[ve] == '\\') ve++;
                ve++;
            }
            if (ve >= olen) break;
            if (klen == 4 && !memcmp(obj + ks, "name", 4) && !name[0])
                ai_unescape_json(obj + vs, ve - vs, name, ncap);
            i = ve + 1;
        } else if (obj[i] == '{' || obj[i] == '[') {
            size_t vs = i;
            int d = 0, inq = 0;
            size_t j = i;
            for (; j < olen; j++) {
                char c = obj[j];
                if (inq) {
                    if (c == '\\') j++;
                    else if (c == '"') inq = 0;
                } else if (c == '"') {
                    inq = 1;
                } else if (c == '{' || c == '[') {
                    d++;
                } else if (c == '}' || c == ']') {
                    d--;
                    if (d == 0) {
                        j++;
                        break;
                    }
                }
            }
            size_t vend = j > olen ? olen : j;
            if (klen == 7 && !memcmp(obj + ks, "artists", 7) && !artist[0]) {
                const char *lim = obj + vend;
                const char *p = memmem(obj + vs, vend - vs, "\"name\"", 6);
                if (p) {
                    p += 6;
                    while (p < lim && *p != ':') p++;
                    if (p < lim) p++;
                    while (p < lim && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r'))
                        p++;
                    if (p < lim && *p == '"') {
                        const char *s2 = p + 1, *e2 = s2;
                        while (e2 < lim && *e2 != '"') {
                            if (*e2 == '\\') e2++;
                            e2++;
                        }
                        if (e2 <= lim) ai_unescape_json(s2, e2 - s2, artist, acap);
                    }
                }
            }
            i = vend;
        } else {
            size_t vs = i;
            while (i < olen && obj[i] != ',' && obj[i] != '}') i++;
            if (klen == 2 && !memcmp(obj + ks, "id", 2))
                *id = strtoll(obj + vs, NULL, 10);
            else if (klen == 3 && !memcmp(obj + ks, "fee", 3))
                *fee = atoi(obj + vs);
        }
    }
}
static void api_ne_search(int fd, const char *body) {
    char q[128] = "";
    if (kv_get(body, "q", q, sizeof q) != 0 || !q[0]) {
        err_json(fd, 400, "missing q");
        return;
    }
    char enc[384];
    ne_url_encode(q, enc, sizeof enc);
    char url[640];
    snprintf(url, sizeof url, "https://music.163.com/api/search/get?s=%s&type=1&limit=15", enc);
    const char *tmp = "/tmp/ne_search.json";
    unlink(tmp);
    if (ne_helper(url, tmp, 15000) != 0) {
        err_json(fd, 502, "网络错误");
        return;
    }
    size_t got = 0;
    char *buf = ai_read_file(tmp, &got);
    if (!buf) {
        err_json(fd, 502, "读取失败");
        return;
    }
    Str s = {0};
    str_add(&s, "{\"songs\":[");
    const char *songs = strstr(buf, "\"songs\"");
    const char *p = songs ? strchr(songs, '[') : NULL;
    int count = 0;
    if (p) {
        p++;
        const char *end = buf + got;
        while (p < end && count < 15) {
            while (p < end && (*p == ' ' || *p == ',' || *p == '\n' || *p == '\r' ||
                               *p == '\t'))
                p++;
            if (p >= end || *p == ']') break;
            if (*p != '{') {
                p++;
                continue;
            }
            const char *obj = p;
            int d = 0, inq = 0;
            const char *q2 = p;
            for (; q2 < end; q2++) {
                char c = *q2;
                if (inq) {
                    if (c == '\\') q2++;
                    else if (c == '"') inq = 0;
                } else if (c == '"') {
                    inq = 1;
                } else if (c == '{') {
                    d++;
                } else if (c == '}') {
                    d--;
                    if (d == 0) {
                        q2++;
                        break;
                    }
                }
            }
            size_t olen = (size_t)(q2 - obj);
            long long id = 0;
            char name[128] = "", artist[96] = "";
            int fee = -1;
            ne_song_walk(obj, olen, &id, name, sizeof name, artist, sizeof artist, &fee);
            if (id > 0) {
                if (count) str_add(&s, ",");
                str_printf(&s, "{\"id\":%lld,\"name\":", id);
                str_json(&s, name);
                str_add(&s, ",\"artist\":");
                str_json(&s, artist);
                str_printf(&s, ",\"fee\":%d}", fee);
                count++;
            }
            p = q2;
        }
    }
    free(buf);
    str_add(&s, "]}");
    http_json(fd, 200, s.p);
    free(s.p);
}
static void api_ne_download(int fd, const char *body) {
    char id[32] = "", name[96] = "";
    kv_get(body, "id", id, sizeof id);
    kv_get(body, "name", name, sizeof name);
    if (!id[0] || strspn(id, "0123456789") != strlen(id)) {
        err_json(fd, 400, "bad id");
        return;
    }
    char url[320];
    snprintf(url, sizeof url,
             "https://music.163.com/api/song/enhance/player/url?id=%s&ids=%%5B%s%%5D&br=128000",
             id, id);
    const char *tmpj = "/tmp/ne_url.json";
    unlink(tmpj);
    if (ne_helper(url, tmpj, 12000) != 0) {
        err_json(fd, 502, "网络错误");
        return;
    }
    size_t got = 0;
    char *buf = ai_read_file(tmpj, &got);
    if (!buf) {
        err_json(fd, 502, "读取失败");
        return;
    }
    char mp3[1024] = "";
    const char *p = strstr(buf, "\"url\":");
    if (p) {
        p += 6;
        while (*p == ' ') p++;
        if (*p == '"') {
            p++;
            const char *e = p;
            while (*e && *e != '"') {
                if (*e == '\\') e++;
                e++;
            }
            size_t n = (size_t)(e - p);
            if (n < sizeof mp3) {
                memcpy(mp3, p, n);
                mp3[n] = 0;
            }
        }
    }
    free(buf);
    if (!mp3[0] || !strncmp(mp3, "null", 4)) {
        err_json(fd, 404, "VIP/版权歌曲，免登录无法播放");
        return;
    }
    char https_url[1200];
    if (!strncmp(mp3, "http://", 7))
        snprintf(https_url, sizeof https_url, "https://%s", mp3 + 7);
    else
        snprintf(https_url, sizeof https_url, "%s", mp3);
    char fn[160];
    size_t o = 0;
    for (const unsigned char *q = (const unsigned char *)name; *q && o + 8 < sizeof fn; q++) {
        if (*q == '/' || *q == '\\' || *q == '?' || *q == '*' || *q == ':' || *q == '"' ||
            *q == '<' || *q == '>' || *q == '|' || *q < 0x20)
            continue;
        fn[o++] = (*q == ' ') ? '_' : (char)*q;
    }
    fn[o] = 0;
    if (!fn[0]) snprintf(fn, sizeof fn, "ne_%s", id);
    char final[PATH_MAX], part[PATH_MAX];
    snprintf(final, sizeof final, MEDIA_MUSIC "/%s.mp3", fn);
    snprintf(part, sizeof part, MEDIA_MUSIC "/.%s.part", fn);
    unlink(part);
    if (ne_helper(https_url, part, 60000) != 0) {
        unlink(part);
        err_json(fd, 502, "下载失败");
        return;
    }
    struct stat st;
    if (stat(part, &st) != 0 || st.st_size < 1024) {
        unlink(part);
        err_json(fd, 502, "音频无效");
        return;
    }
    if (rename(part, final) != 0) {
        unlink(part);
        err_json(fd, 500, "保存失败");
        return;
    }
    refresh_counts();
    dirty = 1;
    char fname[200];
    snprintf(fname, sizeof fname, "%s.mp3", fn);
    Str rs = {0};
    str_add(&rs, "{\"ok\":true,\"file\":");
    str_json(&rs, fname);
    str_add(&rs, "}");
    http_json(fd, 200, rs.p);
    free(rs.p);
}
static void api_schedule_get(int fd) {
    Str s = {0};
    str_add(&s, "{\"courses\":[");
    for (int i = 0; i < course_count; i++) {
        if (i) str_add(&s, ",");
        str_printf(&s, "{\"weekday\":%d,\"time\":", courses[i].weekday);
        str_json(&s, courses[i].time);
        str_add(&s, ",\"title\":");
        str_json(&s, courses[i].title);
        str_add(&s, "}");
    }
    str_add(&s, "],\"alarms\":[");
    for (int i = 0; i < alarm_count; i++) {
        if (i) str_add(&s, ",");
        str_add(&s, "{\"time\":");
        str_json(&s, alarms[i].time);
        str_add(&s, ",\"title\":");
        str_json(&s, alarms[i].title);
        str_printf(&s, ",\"enabled\":%s}", alarms[i].enabled ? "true" : "false");
    }
    str_add(&s, "]}");
    http_json(fd, 200, s.p);
    free(s.p);
}
static void sched_title_clean(char *t) {
    for (char *p = t; *p; p++)
        if (*p == '\t' || *p == '\n' || *p == '\r') *p = ' ';
}
static void api_schedule_post(int fd, const char *body) {
    char action[24] = "";
    if (kv_get(body, "action", action, sizeof action) != 0 || !action[0]) {
        err_json(fd, 400, "missing action");
        return;
    }
    if (!strcmp(action, "add_course")) {
        char wd[8] = "", tm[8] = "", title[64] = "";
        kv_get(body, "weekday", wd, sizeof wd);
        kv_get(body, "time", tm, sizeof tm);
        kv_get(body, "title", title, sizeof title);
        int w = atoi(wd);
        sched_title_clean(title);
        if (w < 1 || w > 7 || !valid_hhmm(tm) || !title[0]) {
            err_json(fd, 400, "bad course");
            return;
        }
        if (course_count >= MAX_COURSES) {
            err_json(fd, 409, "too many courses");
            return;
        }
        Course *c = &courses[course_count++];
        c->weekday = w;
        snprintf(c->time, sizeof c->time, "%s", tm);
        snprintf(c->title, sizeof c->title, "%s", title);
        save_schedule();
        sched_build_today();
        http_json(fd, 200, "{\"ok\":true}");
    } else if (!strcmp(action, "add_alarm")) {
        char tm[8] = "", title[64] = "";
        kv_get(body, "time", tm, sizeof tm);
        kv_get(body, "title", title, sizeof title);
        sched_title_clean(title);
        if (!valid_hhmm(tm) || !title[0]) {
            err_json(fd, 400, "bad alarm");
            return;
        }
        if (alarm_count >= MAX_ALARMS) {
            err_json(fd, 409, "too many alarms");
            return;
        }
        Alarm *a = &alarms[alarm_count++];
        snprintf(a->time, sizeof a->time, "%s", tm);
        snprintf(a->title, sizeof a->title, "%s", title);
        a->enabled = 1;
        save_schedule();
        sched_build_today();
        http_json(fd, 200, "{\"ok\":true}");
    } else if (!strcmp(action, "del_course") || !strcmp(action, "del_alarm")) {
        char idxv[16] = "";
        kv_get(body, "index", idxv, sizeof idxv);
        int idx = atoi(idxv);
        if (!strcmp(action, "del_course")) {
            if (idx < 0 || idx >= course_count) {
                err_json(fd, 404, "bad index");
                return;
            }
            for (int i = idx; i + 1 < course_count; i++) courses[i] = courses[i + 1];
            course_count--;
        } else {
            if (idx < 0 || idx >= alarm_count) {
                err_json(fd, 404, "bad index");
                return;
            }
            for (int i = idx; i + 1 < alarm_count; i++) alarms[i] = alarms[i + 1];
            alarm_count--;
        }
        save_schedule();
        sched_build_today();
        http_json(fd, 200, "{\"ok\":true}");
    } else if (!strcmp(action, "toggle_alarm")) {
        char idxv[16] = "";
        kv_get(body, "index", idxv, sizeof idxv);
        int idx = atoi(idxv);
        if (idx < 0 || idx >= alarm_count) {
            err_json(fd, 404, "bad index");
            return;
        }
        alarms[idx].enabled = !alarms[idx].enabled;
        save_schedule();
        sched_build_today();
        http_json(fd, 200, "{\"ok\":true}");
    } else {
        err_json(fd, 400, "unknown action");
    }
}
static void api_weather(int fd) {
    if (!weather_text[0] && weather_pid < 0 && !weather_loading) weather_fetch();
    Str s = {0};
    str_add(&s, "{\"text\":");
    str_json(&s, weather_text);
    str_add(&s, ",\"raw\":");
    str_json(&s, weather_raw);
    str_printf(&s, ",\"loading\":%s}",
               (weather_pid > 0 || weather_loading) ? "true" : "false");
    http_json(fd, 200, s.p);
    free(s.p);
}
static void api_screenshot(int fd) {
    char fn[64] = "";
    if (screenshot_save(fn, sizeof fn) != 0) {
        err_json(fd, 500, "screenshot failed");
        return;
    }
    Str s = {0};
    str_add(&s, "{\"ok\":true,\"file\":");
    str_json(&s, fn);
    str_add(&s, "}");
    http_json(fd, 200, s.p);
    free(s.p);
    refresh_counts();
}
static void api_push(int fd, const char *body) {
    char text[128] = "";
    if (kv_get(body, "text", text, sizeof text) != 0 || !text[0]) {
        err_json(fd, 400, "missing text");
        return;
    }
    for (char *p = text; *p; p++)
        if (*p == '\n' || *p == '\r' || *p == '\t') *p = ' ';
    if (screen_off) screen_off_set(0);
    show_msg(text, 10);
    logmsg("push: %s", text);
    http_json(fd, 200, "{\"ok\":true}");
}
static long long dir_size(const char *path) {
    struct stat st;
    if (lstat(path, &st) != 0) return 0;
    if (S_ISREG(st.st_mode)) return (long long)st.st_size;
    if (!S_ISDIR(st.st_mode)) return 0;
    long long total = 0;
    DIR *d = opendir(path);
    if (!d) return 0;
    struct dirent *de;
    while ((de = readdir(d))) {
        if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, "..")) continue;
        char p[PATH_MAX];
        snprintf(p, sizeof p, "%s/%s", path, de->d_name);
        total += dir_size(p);
    }
    closedir(d);
    return total;
}
static int rm_rf(const char *path) {
    struct stat st;
    if (lstat(path, &st) != 0) return -1;
    if (S_ISDIR(st.st_mode)) {
        DIR *d = opendir(path);
        if (d) {
            struct dirent *de;
            while ((de = readdir(d))) {
                if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, "..")) continue;
                char p[PATH_MAX];
                snprintf(p, sizeof p, "%s/%s", path, de->d_name);
                rm_rf(p);
            }
            closedir(d);
        }
        return rmdir(path);
    }
    return unlink(path);
}
static void api_apps(int fd) {
    Str s = {0};
    str_add(&s, "{\"apps\":[");
    DIR *d = opendir(ROOT "/apps");
    int first = 1;
    if (d) {
        struct dirent *de;
        while ((de = readdir(d))) {
            if (de->d_name[0] == '.') continue;
            char id[80];
            snprintf(id, sizeof id, "%s", de->d_name);
            char app[PATH_MAX];
            if (app_path_id(id, app, sizeof app) != 0) continue;
            char name[80] = "";
            char mp[PATH_MAX];
            snprintf(mp, sizeof mp, ROOT "/apps/%s/manifest.json", id);
            FILE *f = fopen(mp, "rb");
            if (f) {
                fseek(f, 0, SEEK_END);
                long sz = ftell(f);
                fseek(f, 0, SEEK_SET);
                if (sz > 0 && sz < 256 * 1024) {
                    char *buf = malloc((size_t)sz + 1);
                    if (buf) {
                        size_t got = fread(buf, 1, (size_t)sz, f);
                        buf[got] = 0;
                        store_json_str(buf, got, "name", name, sizeof name);
                        free(buf);
                    }
                }
                fclose(f);
            }
            if (!name[0]) snprintf(name, sizeof name, "%s", id);
            char ver[64] = "";
            char cp[PATH_MAX];
            snprintf(cp, sizeof cp, ROOT "/apps/%s/current", id);
            FILE *vf = fopen(cp, "r");
            if (vf) {
                if (fgets(ver, sizeof ver, vf)) ver[strcspn(ver, "\r\n")] = 0;
                fclose(vf);
            }
            char dp[PATH_MAX];
            snprintf(dp, sizeof dp, ROOT "/apps/%s", id);
            long long sz2 = dir_size(dp);
            if (!first) str_add(&s, ",");
            first = 0;
            str_add(&s, "{\"id\":");
            str_json(&s, id);
            str_add(&s, ",\"name\":");
            str_json(&s, name);
            str_add(&s, ",\"version\":");
            str_json(&s, ver);
            str_printf(&s, ",\"size\":%lld,\"running\":%s}", sz2,
                       (!strcmp(fg_app_id, id) && ui_suspended) ? "true" : "false");
        }
        closedir(d);
    }
    str_add(&s, "]}");
    http_json(fd, 200, s.p);
    free(s.p);
}
static void api_app_order(int fd) {
    app_list_scan();
    Str s = {0};
    str_add(&s, "{\"apps\":[");
    int first = 1;
    for (int i = 0; i < app_count; i++) {
        if (!strcmp(app_list[i].id, "dict")) continue;
        if (!first) str_add(&s, ",");
        first = 0;
        str_add(&s, "{\"id\":");
        str_json(&s, app_list[i].id);
        str_add(&s, ",\"name\":");
        str_json(&s, app_list[i].name);
        str_add(&s, "}");
    }
    str_add(&s, "]}");
    http_json(fd, 200, s.p);
    free(s.p);
}
static void api_app_order_set(int fd, const char *body) {
    char val[4096] = "";
    if (kv_get(body, "order", val, sizeof val) != 0) {
        err_json(fd, 400, "missing order");
        return;
    }
    char tmp[PATH_MAX], dst[PATH_MAX];
    snprintf(tmp, sizeof tmp, ROOT "/config/app_order.new");
    snprintf(dst, sizeof dst, ROOT "/config/app_order");
    FILE *f = fopen(tmp, "w");
    if (!f) {
        err_json(fd, 500, "write failed");
        return;
    }
    int n = 0;
    char *p = val;
    while (*p && n < MAX_APP_ENTRIES) {
        char *comma = strchr(p, ',');
        size_t l = comma ? (size_t)(comma - p) : strlen(p);
        while (l > 0 && (*p == ' ' || *p == '\t')) { p++; l--; }
        while (l > 0 && (p[l - 1] == ' ' || p[l - 1] == '\t')) l--;
        if (l > 0 && l < 64) {
            char id[64];
            memcpy(id, p, l);
            id[l] = 0;
            if (safe_name(id) && strcmp(id, "dict") != 0) {
                fprintf(f, "%s\n", id);
                n++;
            }
        }
        if (!comma) break;
        p = comma + 1;
    }
    fclose(f);
    rename(tmp, dst);
    app_list_scan();
    dirty = 1;
    logmsg("app order saved n=%d", n);
    http_json(fd, 200, "{\"ok\":true}");
}
static void api_app_launch(int fd, const char *query) {
    char id[80] = "";
    if (kv_get(query, "id", id, sizeof id) != 0 || !safe_name(id)) {
        err_json(fd, 400, "bad id");
        return;
    }
    char app[PATH_MAX];
    if (app_path_id(id, app, sizeof app) != 0) {
        err_json(fd, 404, "app not found");
        return;
    }
    if (ui_suspended) stop_active_app();
    if (launch_app_id(id, -1) == 0) http_json(fd, 200, "{\"ok\":true}");
    else err_json(fd, 500, "launch failed");
}
static void api_app_uninstall(int fd, const char *query) {
    char id[80] = "";
    if (kv_get(query, "id", id, sizeof id) != 0 || !safe_name(id) || strchr(id, '/')) {
        err_json(fd, 400, "bad id");
        return;
    }
    char dp[PATH_MAX];
    snprintf(dp, sizeof dp, ROOT "/apps/%s", id);
    struct stat st;
    if (stat(dp, &st) != 0 || !S_ISDIR(st.st_mode)) {
        err_json(fd, 404, "app not found");
        return;
    }
    if (ui_suspended && !strcmp(fg_app_id, id)) stop_active_app();
    if (!strcmp(id, "dict") && dict_pid > 0) stop_dict();
    rm_rf(dp);
    app_list_scan();
    logmsg("uninstall app %s", id);
    dirty = 1;
    http_json(fd, 200, "{\"ok\":true}");
}
static void sh_quote(const char *in, char *out, size_t n) {
    size_t o = 0;
    if (n < 4) { if (n) out[0] = 0; return; }
    out[o++] = '\'';
    for (const char *p = in; *p && o + 5 < n; p++) {
        if (*p == '\'') {
            memcpy(out + o, "'\\''", 4);
            o += 4;
        } else {
            out[o++] = *p;
        }
    }
    out[o++] = '\'';
    out[o] = 0;
}
static void api_term(int fd, const char *body) {
    char cmd[512] = "";
    if (kv_get(body, "cmd", cmd, sizeof cmd) != 0 || !cmd[0]) {
        err_json(fd, 400, "missing cmd");
        return;
    }
    logmsg("web term: %s", cmd);
    char q[1100], full[1200];
    sh_quote(cmd, q, sizeof q);
    snprintf(full, sizeof full, "/usr/bin/timeout 8 /bin/sh -c %s 2>&1", q);
    FILE *pp = popen(full, "r");
    if (!pp) {
        err_json(fd, 500, "run failed");
        return;
    }
    char out[8192];
    size_t n = 0, r;
    char buf[1024];
    while ((r = fread(buf, 1, sizeof buf, pp)) > 0) {
        if (n < sizeof out - 1) {
            size_t c = r;
            if (n + c > sizeof out - 1) c = sizeof out - 1 - n;
            memcpy(out + n, buf, c);
            n += c;
        }
    }
    pclose(pp);
    out[n] = 0;
    Str s = {0};
    str_add(&s, "{\"ok\":true,\"out\":");
    str_json(&s, out);
    str_add(&s, "}");
    http_json(fd, 200, s.p);
    free(s.p);
}
static void api_pack_install(int fd, const char *query) {
    char name[160] = "";
    if (kv_get(query, "name", name, sizeof name) != 0 || !safe_name(name)) {
        err_json(fd, 400, "missing name");
        return;
    }
    if (pack_pid > 0) {
        err_json(fd, 409, "busy");
        return;
    }
    char path[PATH_MAX];
    snprintf(path, sizeof path, "%s/media/packages/%s", ROOT, name);
    struct stat st;
    if (stat(path, &st) != 0 || !S_ISREG(st.st_mode)) {
        err_json(fd, 404, "package not found");
        return;
    }
    unlink("/tmp/pen_pack_status");
    pack_status[0] = 0;
    pid_t p = fork();
    if (p < 0) {
        err_json(fd, 500, "fork failed");
        return;
    }
    if (p == 0) {
        setpgid(0, 0);
        signal(SIGTERM, SIG_DFL);
        signal(SIGINT, SIG_DFL);
        signal(SIGPIPE, SIG_DFL);
        if (listen_fd >= 0) close(listen_fd);
        if (touch_fd >= 0) close(touch_fd);
        if (key_fd0 >= 0) close(key_fd0);
        if (key_fd3 >= 0) close(key_fd3);
        if (fb_fd >= 0) close(fb_fd);
        if (wd_fd >= 0) close(wd_fd);
        int lf = open(ROOT "/logs/pack-install.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (lf >= 0) {
            dup2(lf, 1);
            dup2(lf, 2);
            if (lf > 2) close(lf);
        }
        int dn = open("/dev/null", O_RDONLY);
        if (dn >= 0) {
            dup2(dn, 0);
            if (dn > 0) close(dn);
        }
        execl(ROOT "/ppk_install.sh", "ppk_install.sh", path, (char *)NULL);
        _exit(127);
    }
    setpgid(p, p);
    pack_pid = p;
    dirty = 1;
    logmsg("pack install %s", name);
    http_json(fd, 200, "{\"ok\":true}");
}
static void api_pack_status(int fd) {
    char st[256] = "";
    FILE *rf = fopen("/tmp/pen_pack_status", "r");
    if (rf) {
        if (fgets(st, sizeof st, rf)) st[strcspn(st, "\r\n")] = 0;
        fclose(rf);
    }
    if (st[0]) snprintf(pack_status, sizeof pack_status, "%s", st);
    Str s = {0};
    str_add(&s, "{\"busy\":");
    str_add(&s, (pack_pid > 0) ? "true" : "false");
    str_add(&s, ",\"status\":");
    str_json(&s, pack_status);
    str_add(&s, "}");
    http_json(fd, 200, s.p);
    free(s.p);
}
static void api_play(int fd, const char *query, int client_fd) {
    char dir[32] = "", name[256] = "";
    kv_get(query, "dir", dir, sizeof dir);
    kv_get(query, "name", name, sizeof name);
    if (strcmp(dir, "music") != 0 || !safe_name(name)) {
        err_json(fd, 400, "bad file");
        return;
    }
    const char *dot = strrchr(name, '.');
    if (!dot || (strcasecmp(dot, ".mp3") && strcasecmp(dot, ".wav"))) {
        err_json(fd, 400, "only MP3/WAV supported");
        return;
    }
    if (dict_pid > 0) {
        err_json(fd, 409, "dict app is running");
        return;
    }
    char p[PATH_MAX];
    snprintf(p, sizeof p, "%s/%s", MEDIA_MUSIC, name);
    struct stat st;
    if (stat(p, &st) != 0 || !S_ISREG(st.st_mode)) {
        err_json(fd, 404, "not found");
        return;
    }
    if (start_playback(p, name, client_fd) != 0) {
        err_json(fd, 500, "play failed");
        return;
    }
    http_json(fd, 200, "{\"ok\":true}");
}
static int ocl_rel_ok(const char *rel) {
    if (!rel || !rel[0]) return 0;
    for (const char *p = rel; *p; p++)
        if (!isalnum((unsigned char)*p) && *p != '.' && *p != '_' && *p != '-' && *p != '/')
            return 0;
    if (strstr(rel, "..")) return 0;
    return 1;
}
static void ocl_json_esc(char *out, size_t cap, const char *in) {
    size_t o = 0;
    for (; *in && o + 2 < cap; in++) {
        unsigned char c = (unsigned char)*in;
        if (c == '"' || c == '\\') {
            out[o++] = '\\';
            out[o++] = (char)c;
        } else if (c >= 0x20) {
            out[o++] = (char)c;
        }
    }
    out[o] = 0;
}
static void api_ocl_list(int fd) {
    char buf[16000];
    int n = 0;
    char ac[160], al[160];
    ocl_read_active("clock", ac, sizeof ac);
    ocl_read_active("lock", al, sizeof al);
    char ec[320], el[320];
    ocl_json_esc(ec, sizeof ec, ac);
    ocl_json_esc(el, sizeof el, al);
    n += snprintf(buf + n, sizeof buf - (size_t)n,
                  "{\"ok\":true,\"clock\":\"%s\",\"lock\":\"%s\",\"faces\":[", ec, el);
    int first = 1;
    DIR *d = opendir(ROOT "/ocl");
    if (d) {
        struct dirent *de;
        while ((de = readdir(d)) && n < (int)sizeof buf - 2000) {
            if (de->d_name[0] == '.') continue;
            if (!strncmp(de->d_name, "active_", 7)) continue;
            char idir[PATH_MAX];
            snprintf(idir, sizeof idir, ROOT "/ocl/%s", de->d_name);
            DIR *vd = opendir(idir);
            if (!vd) continue;
            struct dirent *ve;
            while ((ve = readdir(vd)) && n < (int)sizeof buf - 1200) {
                if (ve->d_name[0] == '.') continue;
                char rel[200], mp[PATH_MAX];
                snprintf(rel, sizeof rel, "%s/%s", de->d_name, ve->d_name);
                snprintf(mp, sizeof mp, ROOT "/ocl/%s/manifest.json", rel);
                FILE *mf = fopen(mp, "rb");
                if (!mf) continue;
                char mb[4096];
                size_t mn = fread(mb, 1, sizeof mb - 1, mf);
                fclose(mf);
                mb[mn] = 0;
                char name[128] = "", target[24] = "", engine[16] = "";
                store_json_str(mb, mn, "name", name, sizeof name);
                store_json_str(mb, mn, "target", target, sizeof target);
                store_json_str(mb, mn, "engine", engine, sizeof engine);
                int overlay = 1;
                const char *ov = strstr(mb, "\"overlay\"");
                if (ov) overlay = strstr(ov, "false") != NULL ? 0 : 1;
                char hp[PATH_MAX], fp[PATH_MAX];
                snprintf(hp, sizeof hp, ROOT "/ocl/%s/index.html", rel);
                snprintf(fp, sizeof fp, ROOT "/ocl/%s/face.rgb565", rel);
                struct stat st;
                int has_html = stat(hp, &st) == 0;
                int has_face = stat(fp, &st) == 0;
                char en[360];
                ocl_json_esc(en, sizeof en, name);
                char et[80];
                ocl_json_esc(et, sizeof et, target);
                n += snprintf(buf + n, sizeof buf - (size_t)n,
                    "%s{\"id\":\"%s\",\"ver\":\"%s\",\"name\":\"%s\",\"target\":\"%s\",\"engine\":\"%s\","
                    "\"overlay\":%s,\"has_html\":%s,\"has_face\":%s,\"clock_active\":%s,\"lock_active\":%s}",
                    first ? "" : ",", de->d_name, ve->d_name, en, et, engine,
                    overlay ? "true" : "false", has_html ? "true" : "false",
                    has_face ? "true" : "false", strcmp(rel, ac) == 0 ? "true" : "false",
                    strcmp(rel, al) == 0 ? "true" : "false");
                first = 0;
            }
            closedir(vd);
        }
        closedir(d);
    }
    n += snprintf(buf + n, sizeof buf - (size_t)n, "]}");
    http_json(fd, 200, buf);
}
static void handle_ocl_file(int fd, const char *query) {
    char id[80] = "", ver[80] = "", path[200] = "";
    kv_get(query, "id", id, sizeof id);
    kv_get(query, "ver", ver, sizeof ver);
    kv_get(query, "path", path, sizeof path);
    if (!path[0]) snprintf(path, sizeof path, "index.html");
    if (!ocl_rel_ok(id) || !ocl_rel_ok(ver) || !ocl_rel_ok(path) || !id[0] || !ver[0]) {
        err_json(fd, 400, "bad path");
        return;
    }
    if (!strcmp(path, "") ) snprintf(path, sizeof path, "index.html");
    char fp[PATH_MAX];
    snprintf(fp, sizeof fp, ROOT "/ocl/%s/%s/%s", id, ver, path);
    FILE *f = fopen(fp, "rb");
    if (!f) {
        err_json(fd, 404, "not found");
        return;
    }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz < 0 || sz > 2 * 1024 * 1024) {
        fclose(f);
        err_json(fd, 413, "too large");
        return;
    }
    char *data = malloc((size_t)sz + 1);
    if (!data) {
        fclose(f);
        err_json(fd, 500, "oom");
        return;
    }
    size_t got = fread(data, 1, (size_t)sz, f);
    fclose(f);
    data[got] = 0;
    const char *ct = "application/octet-stream";
    const char *dot = strrchr(path, '.');
    if (dot) {
        if (!strcasecmp(dot, ".html") || !strcasecmp(dot, ".htm")) ct = "text/html; charset=utf-8";
        else if (!strcasecmp(dot, ".css")) ct = "text/css; charset=utf-8";
        else if (!strcasecmp(dot, ".js")) ct = "application/javascript; charset=utf-8";
        else if (!strcasecmp(dot, ".svg")) ct = "image/svg+xml";
        else if (!strcasecmp(dot, ".png")) ct = "image/png";
        else if (!strcasecmp(dot, ".json")) ct = "application/json";
    }
    http_reply(fd, 200, ct, data, got);
    free(data);
}
static void handle_ocl_install(int fd, const char *query) {
    char file[160] = "";
    kv_get(query, "file", file, sizeof file);
    for (char *p = file; *p; p++)
        if (!isalnum((unsigned char)*p) && *p != '.' && *p != '_' && *p != '-') {
            err_json(fd, 400, "bad file");
            return;
        }
    char path[PATH_MAX];
    snprintf(path, sizeof path, ROOT "/media/packages/%s", file);
    char cmd[PATH_MAX + 128];
    snprintf(cmd, sizeof cmd, "/bin/sh " ROOT "/ocl_install.sh '%s' >/dev/null 2>&1", path);
    int rc = system(cmd);
    (void)rc;
    char st[512] = "";
    FILE *f = fopen("/tmp/pen_ocl_status", "r");
    if (f) {
        size_t n = fread(st, 1, sizeof st - 1, f);
        fclose(f);
        st[n] = 0;
        st[strcspn(st, "\r\n")] = 0;
    }
    if (!strncmp(st, "OK|", 3)) {
        char out[700];
        char e[600];
        ocl_json_esc(e, sizeof e, st);
        snprintf(out, sizeof out, "{\"ok\":true,\"status\":\"%s\"}", e);
        http_json(fd, 200, out);
    } else {
        char e[400];
        ocl_json_esc(e, sizeof e, st[0] ? st : "install failed");
        char out[500];
        snprintf(out, sizeof out, "{\"ok\":false,\"error\":\"%s\"}", e);
        http_json(fd, 400, out);
    }
}
static void handle_ocl_activate(int fd, const char *query) {
    char target[16] = "", rel[160] = "";
    kv_get(query, "target", target, sizeof target);
    kv_get(query, "rel", rel, sizeof rel);
    if ((strcmp(target, "clock") && strcmp(target, "lock")) || !ocl_rel_ok(rel) || !strchr(rel, '/')) {
        err_json(fd, 400, "bad target/rel");
        return;
    }
    char mp[PATH_MAX];
    snprintf(mp, sizeof mp, ROOT "/ocl/%s/manifest.json", rel);
    FILE *mf = fopen(mp, "rb");
    char tgt[24] = "", eng[16] = "";
    int mf_ok = 0;
    if (mf) {
        mf_ok = 1;
        char mb[4096];
        size_t mn = fread(mb, 1, sizeof mb - 1, mf);
        fclose(mf);
        mb[mn] = 0;
        store_json_str(mb, mn, "target", tgt, sizeof tgt);
        store_json_str(mb, mn, "engine", eng, sizeof eng);
    }
    if (!mf_ok || !tgt[0]) {
        err_json(fd, 400, "face not installed");
        return;
    }
    if (strcmp(tgt, "both") && strcmp(tgt, target)) {
        err_json(fd, 400, "target mismatch");
        return;
    }
    if (strcmp(eng, "html")) {
        char fp[PATH_MAX];
        snprintf(fp, sizeof fp, ROOT "/ocl/%s/face.rgb565", rel);
        struct stat fst;
        if (stat(fp, &fst) != 0) {
            err_json(fd, 400, "face not baked");
            return;
        }
    }
    char ap[PATH_MAX];
    snprintf(ap, sizeof ap, ROOT "/ocl/active_%s", target);
    FILE *f = fopen(ap, "w");
    if (!f) {
        err_json(fd, 500, "write failed");
        return;
    }
    fprintf(f, "%s\n", rel);
    fclose(f);
    ocl_load_active();
    http_json(fd, 200, "{\"ok\":true}");
}
static void handle_ocl_deactivate(int fd, const char *query) {
    char target[16] = "";
    kv_get(query, "target", target, sizeof target);
    if (strcmp(target, "clock") && strcmp(target, "lock")) {
        err_json(fd, 400, "bad target");
        return;
    }
    char ap[PATH_MAX];
    snprintf(ap, sizeof ap, ROOT "/ocl/active_%s", target);
    unlink(ap);
    ocl_load_active();
    http_json(fd, 200, "{\"ok\":true}");
}
static void handle_ocl_bake(int fd, const char *query, const char *body_pre,
                            size_t body_pre_len, unsigned long long clen, int has_cl) {
    char target[16] = "", rel[160] = "";
    kv_get(query, "target", target, sizeof target);
    kv_get(query, "rel", rel, sizeof rel);
    if ((strcmp(target, "clock") && strcmp(target, "lock")) || !ocl_rel_ok(rel) || !strchr(rel, '/')) {
        err_json(fd, 400, "bad target/rel");
        return;
    }
    unsigned long long want = (unsigned long long)ui_w * (unsigned long long)ui_h * 2ULL;
    if (!has_cl || clen != want) {
        err_json(fd, 400, "face size mismatch");
        return;
    }
    char fp[PATH_MAX], tmp[PATH_MAX];
    snprintf(fp, sizeof fp, ROOT "/ocl/%s/face.rgb565", rel);
    snprintf(tmp, sizeof tmp, "%s.tmp", fp);
    int out = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (out < 0) {
        err_json(fd, 500, "open failed");
        return;
    }
    size_t pre = (clen < (unsigned long long)body_pre_len) ? (size_t)clen : body_pre_len;
    size_t off = 0;
    while (off < pre) {
        ssize_t w = write(out, body_pre + off, pre - off);
        if (w <= 0) {
            close(out);
            unlink(tmp);
            err_json(fd, 500, "write failed");
            return;
        }
        off += (size_t)w;
    }
    unsigned long long remain = clen - pre;
    char rbuf[32768];
    while (remain > 0) {
        size_t wn = remain > sizeof rbuf ? sizeof rbuf : (size_t)remain;
        ssize_t rd = read(fd, rbuf, wn);
        if (rd < 0 && errno == EINTR) continue;
        if (rd <= 0) {
            close(out);
            unlink(tmp);
            err_json(fd, 400, "upload interrupted");
            return;
        }
        ssize_t wo = 0;
        while (wo < rd) {
            ssize_t w = write(out, rbuf + wo, (size_t)(rd - wo));
            if (w <= 0) {
                close(out);
                unlink(tmp);
                err_json(fd, 500, "write failed");
                return;
            }
            wo += w;
        }
        remain -= (unsigned long long)rd;
        wd_feed();
    }
    fsync(out);
    close(out);
    if (rename(tmp, fp) != 0) {
        unlink(tmp);
        err_json(fd, 500, "rename failed");
        return;
    }
    http_json(fd, 200, "{\"ok\":true}");
}
static void handle_ocl_upload(int fd, const char *query, const char *body_pre,
                              size_t body_pre_len, unsigned long long clen, int has_cl) {
    char name[160] = "";
    kv_get(query, "name", name, sizeof name);
    for (char *p = name; *p; p++)
        if (!isalnum((unsigned char)*p) && *p != '.' && *p != '_' && *p != '-') {
            err_json(fd, 400, "bad name");
            return;
        }
    if (!strstr(name, ".ocl")) {
        err_json(fd, 400, "name must end with .ocl");
        return;
    }
    if (!has_cl || clen == 0 || clen > 2ULL * 1024 * 1024) {
        err_json(fd, 400, "bad size");
        return;
    }
    char path[PATH_MAX], tmp[PATH_MAX];
    snprintf(path, sizeof path, ROOT "/media/packages/%s", name);
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    int out = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (out < 0) {
        err_json(fd, 500, "open failed");
        return;
    }
    size_t pre = (clen < (unsigned long long)body_pre_len) ? (size_t)clen : body_pre_len;
    size_t off = 0;
    while (off < pre) {
        ssize_t w = write(out, body_pre + off, pre - off);
        if (w <= 0) {
            close(out);
            unlink(tmp);
            err_json(fd, 500, "write failed");
            return;
        }
        off += (size_t)w;
    }
    unsigned long long remain = clen - pre;
    char rbuf[32768];
    while (remain > 0) {
        size_t wn = remain > sizeof rbuf ? sizeof rbuf : (size_t)remain;
        ssize_t rd = read(fd, rbuf, wn);
        if (rd < 0 && errno == EINTR) continue;
        if (rd <= 0) {
            close(out);
            unlink(tmp);
            err_json(fd, 400, "upload interrupted");
            return;
        }
        ssize_t wo = 0;
        while (wo < rd) {
            ssize_t w = write(out, rbuf + wo, (size_t)(rd - wo));
            if (w <= 0) {
                close(out);
                unlink(tmp);
                err_json(fd, 500, "write failed");
                return;
            }
            wo += w;
        }
        remain -= (unsigned long long)rd;
        wd_feed();
    }
    fsync(out);
    close(out);
    if (rename(tmp, path) != 0) {
        unlink(tmp);
        err_json(fd, 500, "rename failed");
        return;
    }
    char q[200];
    snprintf(q, sizeof q, "file=%s", name);
    handle_ocl_install(fd, q);
}
static void handle_font(int fd, const char *query, const char *body_pre,
                        size_t body_pre_len, unsigned long long clen, int has_cl) {
    char kind[16] = "";
    kv_get(query, "kind", kind, sizeof kind);
    const char *fn = NULL;
    if (!strcmp(kind, "cn24")) fn = ROOT "/fonts/cn24.pnf";
    else if (!strcmp(kind, "cjk16")) fn = ROOT "/fonts/cjk16.pnf";
    else {
        err_json(fd, 400, "bad kind");
        return;
    }
    if (!has_cl || clen == 0 || clen > 4ULL * 1024 * 1024) {
        err_json(fd, 400, "bad size");
        return;
    }
    char tmp[PATH_MAX];
    snprintf(tmp, sizeof tmp, "%s.tmp", fn);
    int out = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (out < 0) {
        err_json(fd, 500, "open failed");
        return;
    }
    size_t pre = (clen < (unsigned long long)body_pre_len) ? (size_t)clen : body_pre_len;
    size_t off = 0;
    while (off < pre) {
        ssize_t w = write(out, body_pre + off, pre - off);
        if (w <= 0) {
            close(out);
            unlink(tmp);
            err_json(fd, 500, "write failed");
            return;
        }
        off += (size_t)w;
    }
    unsigned long long remain = clen - pre;
    char rbuf[32768];
    while (remain > 0) {
        size_t want = remain > sizeof rbuf ? sizeof rbuf : (size_t)remain;
        ssize_t n = read(fd, rbuf, want);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) {
            close(out);
            unlink(tmp);
            err_json(fd, 400, "upload interrupted");
            return;
        }
        ssize_t wo = 0;
        while (wo < n) {
            ssize_t w = write(out, rbuf + wo, (size_t)(n - wo));
            if (w <= 0) {
                close(out);
                unlink(tmp);
                err_json(fd, 500, "write failed");
                return;
            }
            wo += w;
        }
        remain -= (unsigned long long)n;
        wd_feed();
    }
    fsync(out);
    close(out);
    if (rename(tmp, fn) != 0) {
        unlink(tmp);
        err_json(fd, 500, "rename failed");
        return;
    }
    font_reload_custom();
    int ok = !strcmp(kind, "cn24") ? (cust_cn != NULL) : (cust_cjk != NULL);
    if (!ok) {
        unlink(fn);
        font_reload_custom();
        err_json(fd, 400, "bad font file");
        return;
    }
    logmsg("font uploaded %s", kind);
    http_json(fd, 200, "{\"ok\":true}");
}
static void handle_upload(int fd, const char *query, const char *body_pre,
                          size_t body_pre_len, unsigned long long clen, int has_cl) {
    char dir[32] = "", name[256] = "";
    kv_get(query, "dir", dir, sizeof dir);
    kv_get(query, "name", name, sizeof name);
    const char *base = dir_base(dir);
    if (!base || !safe_name(name)) {
        err_json(fd, 400, "bad file name");
        return;
    }
    if (!has_cl) {
        err_json(fd, 400, "Content-Length required");
        return;
    }
    if (clen > 1024ULL * 1024ULL * 1024ULL) {
        err_json(fd, 413, "file too large");
        return;
    }
    struct statvfs sv;
    if (statvfs(base, &sv) == 0) {
        unsigned long long avail = (unsigned long long)sv.f_bavail * (unsigned long long)sv.f_frsize;
        if (clen + 16ULL * 1024ULL * 1024ULL > avail) {
            err_json(fd, 413, "not enough space");
            return;
        }
    }
    char final[PATH_MAX], tmp[PATH_MAX];
    snprintf(final, sizeof final, "%s/%s", base, name);
    snprintf(tmp, sizeof tmp, "%s/.%s.part", base, name);
    int out = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (out < 0) {
        err_json(fd, 500, "open temp failed");
        return;
    }
    size_t pre = (clen < (unsigned long long)body_pre_len) ? (size_t)clen : body_pre_len;
    size_t off = 0;
    while (off < pre) {
        ssize_t w = write(out, body_pre + off, pre - off);
        if (w <= 0) {
            close(out);
            unlink(tmp);
            err_json(fd, 500, "write failed");
            return;
        }
        off += (size_t)w;
    }
    unsigned long long remain = clen - pre;
    char rbuf[65536];
    while (remain > 0) {
        size_t want = remain > sizeof rbuf ? sizeof rbuf : (size_t)remain;
        ssize_t n = read(fd, rbuf, want);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) {
            close(out);
            unlink(tmp);
            err_json(fd, 400, "upload interrupted");
            return;
        }
        ssize_t woff = 0;
        while (woff < n) {
            ssize_t w = write(out, rbuf + woff, (size_t)(n - woff));
            if (w <= 0) {
                close(out);
                unlink(tmp);
                err_json(fd, 500, "write failed");
                return;
            }
            woff += w;
        }
        remain -= (unsigned long long)n;
        wd_feed();
    }
    fsync(out);
    close(out);
    if (rename(tmp, final) != 0) {
        unlink(tmp);
        err_json(fd, 500, "rename failed");
        return;
    }
    refresh_counts();
    dirty = 1;
    http_json(fd, 200, "{\"ok\":true}");
}
static void handle_wallpaper(int fd, const char *query, const char *body_pre,
                             size_t body_pre_len, unsigned long long clen, int has_cl) {
    char clear[8] = "";
    kv_get(query, "clear", clear, sizeof clear);
    if (clear[0] == '1') {
        unlink(WALLPAPER_FILE);
        unlink(WALLPAPER_BLUR_FILE);
        if (wallpaper) {
            free(wallpaper);
            wallpaper = NULL;
        }
        if (wallpaper_blur) {
            free(wallpaper_blur);
            wallpaper_blur = NULL;
        }
        dirty = 1;
        http_json(fd, 200, "{\"ok\":true}");
        return;
    }
    if (!has_cl || ui_w <= 0 || ui_h <= 0) {
        err_json(fd, 400, "bad request");
        return;
    }
    unsigned long long want = (unsigned long long)ui_w * (unsigned long long)ui_h * 2ULL;
    if (clen != want) {
        err_json(fd, 400, "wallpaper size mismatch");
        return;
    }
    char tmp[PATH_MAX];
    snprintf(tmp, sizeof tmp, "%s.tmp", WALLPAPER_FILE);
    int out = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (out < 0) {
        err_json(fd, 500, "open tmp failed");
        return;
    }
    size_t pre = (clen < (unsigned long long)body_pre_len) ? (size_t)clen : body_pre_len;
    size_t off = 0;
    while (off < pre) {
        ssize_t w = write(out, body_pre + off, pre - off);
        if (w <= 0) {
            close(out);
            unlink(tmp);
            err_json(fd, 500, "write failed");
            return;
        }
        off += (size_t)w;
    }
    unsigned long long remain = clen - pre;
    char rbuf[65536];
    while (remain > 0) {
        size_t wnt = remain > sizeof rbuf ? sizeof rbuf : (size_t)remain;
        ssize_t n = read(fd, rbuf, wnt);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) {
            close(out);
            unlink(tmp);
            err_json(fd, 400, "wallpaper interrupted");
            return;
        }
        ssize_t wo = 0;
        while (wo < n) {
            ssize_t w = write(out, rbuf + wo, (size_t)(n - wo));
            if (w <= 0) {
                close(out);
                unlink(tmp);
                err_json(fd, 500, "write failed");
                return;
            }
            wo += w;
        }
        remain -= (unsigned long long)n;
        wd_feed();
    }
    fsync(out);
    close(out);
    if (rename(tmp, WALLPAPER_FILE) != 0) {
        unlink(tmp);
        err_json(fd, 500, "rename failed");
        return;
    }
    unlink(WALLPAPER_BLUR_FILE);
    load_wallpaper();
    dirty = 1;
    http_json(fd, 200, "{\"ok\":true}");
}
static void handle_mode(int fd, const char *query) {
    char v[32] = "";
    kv_get(query, "value", v, sizeof v);
    int do_restore = 0;
    if (!strcmp(v, "stock")) {
        FILE *f = fopen(BOOT_STOCK_FLAG, "w");
        if (!f) {
            err_json(fd, 500, "cannot write flag");
            return;
        }
        fputs("1\n", f);
        fclose(f);
        sync();
        logmsg("mode: stock once");
    } else if (!strcmp(v, "restore")) {
        if (unlink(PRE_RUN) != 0 && errno != ENOENT) {
            err_json(fd, 500, "remove pre_run failed");
            return;
        }
        do_restore = 1;
        sync();
        logmsg("mode: restore factory");
    } else if (!strcmp(v, "reboot")) {
        logmsg("mode: reboot");
    } else {
        err_json(fd, 400, "bad value");
        return;
    }
    (void)do_restore;
    http_json(fd, 200, "{\"ok\":true,\"reboot\":true}");
    usleep(300000);
    sync();
    if (reboot(RB_AUTOBOOT) != 0) {
        logmsg("reboot failed: %s", strerror(errno));
        system("reboot");
    }
}
static void handle_client(int fd) {
    struct timeval tv = {30, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
    char buf[16384];
    buf[0] = 0;
    size_t blen = 0;
    char *hend = NULL;
    for (;;) {
        hend = strstr(buf, "\r\n\r\n");
        if (hend) break;
        if (blen + 1 >= sizeof(buf)) break;
        ssize_t n = read(fd, buf + blen, sizeof(buf) - 1 - blen);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        blen += (size_t)n;
        buf[blen] = 0;
    }
    if (!hend) {
        err_json(fd, 400, "bad request");
        return;
    }
    size_t hdrlen = (size_t)(hend - buf) + 4;
    char *body_pre = buf + hdrlen;
    size_t body_pre_len = blen - hdrlen;

    char method[16] = "";
    char target[1024] = "";
    sscanf(buf, "%15s %1023s", method, target);
    if (!method[0] || !target[0]) {
        err_json(fd, 400, "bad request line");
        return;
    }
    unsigned long long clen = 0;
    int has_cl = 0;
    {
        char *p = strstr(buf, "\r\n");
        if (p) p += 2;
        while (p && p < hend) {
            char *nl = strstr(p, "\r\n");
            if (!nl) break;
            *nl = 0;
            if (!strncasecmp(p, "Content-Length:", 15)) {
                clen = strtoull(p + 15, NULL, 10);
                has_cl = 1;
            }
            p = nl + 2;
        }
    }
    char path[1024];
    char *query = "";
    {
        char *q = strchr(target, '?');
        if (q) {
            *q = 0;
            query = q + 1;
        }
        strncpy(path, target, sizeof(path) - 1);
        path[sizeof(path) - 1] = 0;
    }

    if (!strcmp(method, "GET")) {
        if (!strcmp(path, "/") || !strcmp(path, "/index.html")) {
            serve_index(fd);
        } else if (!strcmp(path, "/favicon.ico")) {
            http_reply(fd, 204, "text/plain", "", 0);
        } else if (!strcmp(path, "/api/status")) {
            api_status(fd);
        } else if (!strcmp(path, "/api/files")) {
            char dir[32] = "music";
            kv_get(query, "dir", dir, sizeof dir);
            api_files(fd, dir);
        } else if (!strcmp(path, "/api/store")) {
            char rf[8] = "";
            kv_get(query, "refresh", rf, sizeof rf);
            api_store(fd, rf[0] == '1');
        } else if (!strcmp(path, "/api/schedule")) {
            api_schedule_get(fd);
        } else if (!strcmp(path, "/api/weather")) {
            api_weather(fd);
        } else if (!strcmp(path, "/api/pack/status")) {
            api_pack_status(fd);
        } else if (!strcmp(path, "/api/ocl")) {
            api_ocl_list(fd);
        } else if (!strcmp(path, "/api/ocl/file")) {
            handle_ocl_file(fd, query);
        } else if (!strcmp(path, "/api/apps")) {
            api_apps(fd);
        } else if (!strcmp(path, "/api/app_order")) {
            api_app_order(fd);
        } else if (!strcmp(path, "/media")) {
            char dir[32] = "", name[256] = "", inl[8] = "";
            kv_get(query, "dir", dir, sizeof dir);
            kv_get(query, "name", name, sizeof name);
            kv_get(query, "inline", inl, sizeof inl);
            serve_media(fd, dir, name, inl[0] == '1');
        } else {
            err_json(fd, 404, "not found");
        }
        return;
    }

    if (!strcmp(method, "POST")) {
        if (!strcmp(path, "/api/upload")) {
            handle_upload(fd, query, body_pre, body_pre_len, clen, has_cl);
            return;
        }
        if (!strcmp(path, "/api/wallpaper")) {
            handle_wallpaper(fd, query, body_pre, body_pre_len, clen, has_cl);
            return;
        }
        if (!strcmp(path, "/api/font")) {
            handle_font(fd, query, body_pre, body_pre_len, clen, has_cl);
            return;
        }
        if (!strcmp(path, "/api/font/delete")) {
            unlink(ROOT "/fonts/cn24.pnf");
            unlink(ROOT "/fonts/cjk16.pnf");
            font_reload_custom();
            http_json(fd, 200, "{\"ok\":true}");
            return;
        }
        if (!strcmp(path, "/api/ocl/install")) {
            handle_ocl_install(fd, query);
            return;
        }
        if (!strcmp(path, "/api/ocl/activate")) {
            handle_ocl_activate(fd, query);
            return;
        }
        if (!strcmp(path, "/api/ocl/deactivate")) {
            handle_ocl_deactivate(fd, query);
            return;
        }
        if (!strcmp(path, "/api/ocl/bake")) {
            handle_ocl_bake(fd, query, body_pre, body_pre_len, clen, has_cl);
            return;
        }
        if (!strcmp(path, "/api/ocl/upload")) {
            handle_ocl_upload(fd, query, body_pre, body_pre_len, clen, has_cl);
            return;
        }
        if (has_cl && clen > 65536) {
            err_json(fd, 413, "body too large");
            return;
        }
        size_t need = has_cl ? (size_t)clen : 0;
        char *body = malloc(need + 1);
        if (!body) {
            err_json(fd, 500, "oom");
            return;
        }
        size_t got = body_pre_len;
        if (got > need) got = need;
        memcpy(body, body_pre, got);
        while (got < need) {
            ssize_t n = read(fd, body + got, need - got);
            if (n < 0 && errno == EINTR) continue;
            if (n <= 0) break;
            got += (size_t)n;
            wd_feed();
        }
        body[got] = 0;
        if (got != need) {
            free(body);
            err_json(fd, 400, "body truncated");
            return;
        }
        if (!strcmp(path, "/api/config")) {
            api_config(fd, body);
        } else if (!strcmp(path, "/api/ai/ask")) {
            api_ai_ask(fd, body);
        } else if (!strcmp(path, "/api/delete")) {
            api_delete(fd, query);
        } else if (!strcmp(path, "/api/play")) {
            api_play(fd, query, fd);
        } else if (!strcmp(path, "/api/stop")) {
            stop_play();
            http_json(fd, 200, "{\"ok\":true}");
        } else if (!strcmp(path, "/api/dict/start")) {
            if (launch_dict(fd) == 0) http_json(fd, 200, "{\"ok\":true,\"started\":true}");
            else err_json(fd, 500, "dict app not available");
        } else if (!strcmp(path, "/api/dict/stop")) {
            stop_dict();
            http_json(fd, 200, "{\"ok\":true}");
        } else if (!strcmp(path, "/api/ui/reset")) {
            ui_view = 0;
            confirm_action = 0;
            ui_msg_until = 0;
            ui_msg[0] = 0;
            dirty = 1;
            http_json(fd, 200, "{\"ok\":true}");
        } else if (!strcmp(path, "/api/mode")) {
            handle_mode(fd, query);
        } else if (!strcmp(path, "/api/store/install")) {
            api_store_install(fd, query);
        } else if (!strcmp(path, "/api/store/refresh")) {
            store_fetch_start();
            http_json(fd, 200, "{\"ok\":true}");
        } else if (!strcmp(path, "/api/pomodoro")) {
            api_pomodoro(fd, query, body);
        } else if (!strcmp(path, "/api/schedule")) {
            api_schedule_post(fd, body);
        } else if (!strcmp(path, "/api/weather/refresh")) {
            weather_fetch();
            http_json(fd, 200, "{\"ok\":true}");
        } else if (!strcmp(path, "/api/screenshot")) {
            api_screenshot(fd);
        } else if (!strcmp(path, "/api/flash")) {
            flash_toggle();
            Str s = {0};
            str_add(&s, "{\"ok\":true,\"on\":");
            str_add(&s, flash_on ? "true" : "false");
            str_add(&s, "}");
            http_json(fd, 200, s.p);
            free(s.p);
        } else if (!strcmp(path, "/api/ftp")) {
            char act[16] = "";
            kv_get(query, "action", act, sizeof act);
            if (!strcmp(act, "start")) ftp_start();
            else if (!strcmp(act, "stop")) ftp_stop();
            else if (ftp_on) ftp_stop();
            else ftp_start();
            Str s = {0};
            str_add(&s, "{\"ok\":true,\"on\":");
            str_add(&s, ftp_on ? "true" : "false");
            str_add(&s, ",\"port\":2121}");
            http_json(fd, 200, s.p);
            free(s.p);
        } else if (!strcmp(path, "/api/lock")) {
            char act[16] = "", v[16] = "";
            kv_get(query, "action", act, sizeof act);
            if (!act[0]) kv_get(body, "action", act, sizeof act);
            if (!strcmp(act, "lock")) {
                lock_engage();
            } else if (!strcmp(act, "unlock")) {
                kv_get(query, "pin", v, sizeof v);
                if (!v[0]) kv_get(body, "pin", v, sizeof v);
                if (!pin[0] || !strcmp(v, pin)) lock_release();
                else {
                    err_json(fd, 400, "wrong pin");
                    return;
                }
            }
            Str s = {0};
            str_add(&s, "{\"ok\":true,\"locked\":");
            str_add(&s, locked ? "true" : "false");
            str_add(&s, "}");
            http_json(fd, 200, s.p);
            free(s.p);
        } else if (!strcmp(path, "/api/push")) {
            api_push(fd, body);
        } else if (!strcmp(path, "/api/term")) {
            api_term(fd, body);
        } else if (!strcmp(path, "/api/pack/install")) {
            api_pack_install(fd, query);
        } else if (!strcmp(path, "/api/app/launch")) {
            api_app_launch(fd, query);
        } else if (!strcmp(path, "/api/app/uninstall")) {
            api_app_uninstall(fd, query);
        } else if (!strcmp(path, "/api/app_order")) {
            api_app_order_set(fd, body_pre);
        } else if (!strcmp(path, "/api/wifi/open")) {
            ui_view = 5;
            dirty = 1;
            http_json(fd, 200, "{\"ok\":true}");
        } else if (!strcmp(path, "/api/app/stop")) {
            stop_active_app();
            http_json(fd, 200, "{\"ok\":true}");
        } else if (!strcmp(path, "/api/ne/open")) {
            ne_page_open();
            http_json(fd, 200, "{\"ok\":true}");
        } else if (!strcmp(path, "/api/netease/search")) {
            api_ne_search(fd, body);
        } else if (!strcmp(path, "/api/netease/download")) {
            api_ne_download(fd, body);
        } else {
            err_json(fd, 404, "not found");
        }
        free(body);
        return;
    }

    err_json(fd, 405, "method not allowed");
}

/* ---------- main ---------- */
static void ensure_dirs(void) {
    mkdir(ROOT "/media", 0755);
    mkdir(MEDIA_MUSIC, 0755);
    mkdir(MEDIA_IMAGES, 0755);
    mkdir(DIR_BOOKS, 0755);
    mkdir(DIR_CONFIG, 0755);
    mkdir(ROOT "/logs", 0755);
    mkdir(ROOT "/media/packages", 0755);
    mkdir(ROOT "/ppk", 0755);
    mkdir(ROOT "/fonts", 0755);
    mkdir(ROOT "/ocl", 0755);
}
static int server_init(int port) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    a.sin_port = htons((uint16_t)port);
    if (bind(fd, (struct sockaddr *)&a, sizeof a) != 0) {
        close(fd);
        return -1;
    }
    if (listen(fd, 16) != 0) {
        close(fd);
        return -1;
    }
    fcntl(fd, F_SETFD, FD_CLOEXEC);
    return fd;
}
static void draw_boot_splash(void) {
    draw_background();
    fb_blend_rect(0, 0, ui_w, ui_h, 0xFFFFFF, 35);
    fb_text_center(42, "PENOS LITE", 4, C_TEXT);
    {
        int w = fb_text_mixed_width(PANEL_MODEL);
        fb_text_mixed((ui_w - w) / 2, 92, PANEL_MODEL, 0x6750A4);
    }
    fb_round_rect(200, 128, 160, 6, 3, 0xE7E0EC);
    fb_round_rect(200, 128, 60, 6, 3, 0x6750A4);
    fb_present();
}
int main(void) {
    signal(SIGPIPE, SIG_IGN);
    signal(SIGTERM, on_signal);
    signal(SIGINT, on_signal);
    setenv("PATH", "/sbin:/usr/sbin:/bin:/usr/bin", 1);
    system("/sbin/ifconfig lo up >/dev/null 2>&1");
    tzset();
    ensure_dirs();
    load_settings();
    load_schedule();
    font_reload_custom();
    logmsg("panel starting");
    wd_open();
    apply_brightness(brightness);
    apply_volume(volume);
    fb_init();
    touch_init();
    keys_init();
    input_grab(1);
    load_wallpaper();
    ocl_load_active();
    refresh_counts();
    listen_fd = server_init(port_num);
    if (listen_fd < 0) {
        logmsg("server init failed: %s", strerror(errno));
        wd_close();
        return 1;
    }
    logmsg("http listening on %d", port_num);
    store_load_cached();
    app_list_scan();
    draw_boot_splash();
    for (int si = 0; si < 24; si++) {
        wd_feed();
        usleep(50000);
    }
    ui_render();
    last_ui_sec = time(NULL);
    last_activity_ms = now_ms();
    stock_start();
    while (running) {
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(listen_fd, &rfds);
        if (touch_fd >= 0) FD_SET(touch_fd, &rfds);
        if (key_fd0 >= 0) FD_SET(key_fd0, &rfds);
        if (key_fd3 >= 0) FD_SET(key_fd3, &rfds);
        struct timeval tv;
        tv.tv_sec = 0;
        tv.tv_usec = screen_off ? 300000 : 100000;
        int maxfd = listen_fd;
        if (touch_fd > maxfd) maxfd = touch_fd;
        if (key_fd0 > maxfd) maxfd = key_fd0;
        if (key_fd3 > maxfd) maxfd = key_fd3;
        int r = select(maxfd + 1, &rfds, NULL, NULL, &tv);
        wd_feed();
        reap_children();
        game_tick();
        store_tick();
        pomo_tick();
        sched_tick();
        ocl_tick();
        if (auto_lock && screen_off && !locked && pin[0] && screen_off_counting &&
            now_ms() - screen_off_ms >= 10000) {
            lock_engage();
        }
        if (!screen_off && !ui_suspended && !locked && auto_off_sec > 0 &&
            now_ms() - last_activity_ms >= (long)auto_off_sec * 1000) {
            screen_off_set(1);
        }
        if (term_pid > 0 && now_ms() - term_start_ms > 15000) {
            pid_t tp = term_pid;
            kill(-tp, SIGKILL);
            kill(tp, SIGKILL);
            logmsg("term timeout");
        }
        for (int wi = 0; wi < MAX_WIDGETS; wi++) {
            if (w_pid[wi] > 0 && now_ms() - w_start[wi] > 1500) {
                pid_t wp = w_pid[wi];
                kill(-wp, SIGKILL);
                kill(wp, SIGKILL);
            }
        }
        if (!screen_off && weather_pid < 0 && !weather_loading &&
            time(NULL) - weather_last >= 1800)
            weather_fetch();
        {
            static long temp_ms = 0;
            long tnow = now_ms();
            long period = screen_off ? 30000 : 5000;
            if (temp_ms == 0 || tnow - temp_ms > period || tnow < temp_ms ||
                (temp_ms > 0 && tnow < temp_ms)) {
                temp_ms = tnow;
                if (!screen_off) {
                    int tv = read_cpu_temp();
                    if (tv != cpu_temp_c) {
                        cpu_temp_c = tv;
                        dirty = 1;
                    }
                }
                read_battery();
                if (!charging && battery_pct >= 0 && battery_pct < 15) {
                    if (!low_batt_warned) {
                        low_batt_warned = 1;
                        if (screen_off) screen_off_set(0);
                        show_msg("电量低 请充电", 3);
                        dirty = 1;
                    }
                } else if (charging || battery_pct >= 18) {
                    low_batt_warned = 0;
                }
            }
        }
        if (r > 0 && FD_ISSET(listen_fd, &rfds)) {
            int cfd = accept(listen_fd, NULL, NULL);
            if (cfd >= 0) {
                handle_client(cfd);
                close(cfd);
            }
        }
        if (r > 0 && touch_fd >= 0 && FD_ISSET(touch_fd, &rfds)) {
            handle_touch_input();
        }
        if (r > 0 && key_fd0 >= 0 && FD_ISSET(key_fd0, &rfds)) {
            handle_key_input(key_fd0, 0);
        }
        if (r > 0 && key_fd3 >= 0 && FD_ISSET(key_fd3, &rfds)) {
            handle_key_input(key_fd3, 3);
        }
        if (ui_suspended && suspend_touch_down &&
            now_ms() - suspend_touch_ms >= 2500) {
            logmsg("foreground force stop: long press");
            suspend_touch_down = 0;
            stop_active_app();
        }
        time_t now = time(NULL);
        if (ui_msg_until && now >= ui_msg_until) {
            ui_msg_until = 0;
            ui_msg[0] = 0;
            dirty = 1;
        }
        if (now - last_count_time >= 10) refresh_counts();
        if (!ui_suspended && !screen_off && (dirty || now != last_ui_sec || ui_view == 12)) {
            ui_render();
            dirty = 0;
            last_ui_sec = now;
        }
    }
    stop_play();
    stop_dict();
    stop_stock();
    stop_ai();
    wd_close();
    if (listen_fd >= 0) close(listen_fd);
    if (touch_fd >= 0) close(touch_fd);
    if (key_fd0 >= 0) close(key_fd0);
    if (key_fd3 >= 0) close(key_fd3);
    if (fb_base) munmap(fb_base, fb_size);
    if (fb_fd >= 0) close(fb_fd);
    logmsg("panel exiting");
    return 0;
}
