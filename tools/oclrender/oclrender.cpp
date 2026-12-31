// oclrender: PenOS Lite OCL HTML/CSS/JS renderer (litehtml + QuickJS)
// usage: oclrender <face_dir> <entry.html> <out.rgb565>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <stdint.h>
#include <time.h>
#include <sys/stat.h>
#include <string>
#include <vector>
#include <algorithm>

#include "html.h"
#include "document.h"
#include "context.h"
#include "master_css.h"
#include "../quickjs-2024-01-13/quickjs.h"

// fonts (16px alpha tables)
#include "../../../penos-lite/src/latin16.h"
#include "../../../penos-lite/src/cjkfont.h"

static const int W = 560, H = 170;
static uint16_t *g_fb = nullptr;
static std::string g_html_global;

static inline uint16_t rgb565(int r, int g, int b) {
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}
static inline void putpx(int x, int y, uint32_t color, int alpha) {
    if (x < 0 || y < 0 || x >= W || y >= H) return;
    int r = (color >> 16) & 255, g = (color >> 8) & 255, b = color & 255;
    if (alpha >= 255) {
        g_fb[y * W + x] = rgb565(r, g, b);
        return;
    }
    if (alpha <= 0) return;
    uint16_t d = g_fb[y * W + x];
    int dr = ((d >> 11) & 31) * 255 / 31, dg = ((d >> 5) & 63) * 255 / 63, db = (d & 31) * 255 / 31;
    int nr = (dr * (255 - alpha) + r * alpha) / 255;
    int ng = (dg * (255 - alpha) + g * alpha) / 255;
    int nb = (db * (255 - alpha) + b * alpha) / 255;
    g_fb[y * W + x] = rgb565(nr, ng, nb);
}
struct Clip { int x, y, w, h; };
static std::vector<Clip> g_clips;
static bool in_clip(int x, int y) {
    for (auto &c : g_clips)
        if (x < c.x || y < c.y || x >= c.x + c.w || y >= c.y + c.h) return false;
    return true;
}
static void putpx_clip(int x, int y, uint32_t color, int alpha) {
    if (!in_clip(x, y)) return;
    putpx(x, y, color, alpha);
}
static void fill_rect(int x, int y, int w, int h, uint32_t color, int alpha) {
    if (w <= 0 || h <= 0) return;
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) putpx_clip(i, j, color, alpha);
}
static inline int alpha4_at(const uint8_t *row, int x) {
    uint8_t b = row[x >> 1];
    return (x & 1) ? (b & 15) : (b >> 4);
}
static const CjkGlyph *find_cjk_g(uint32_t cp) {
    int lo = 0, hi = CJK_FONT_COUNT - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (CJK_FONT[mid].cp == cp) return &CJK_FONT[mid];
        if (CJK_FONT[mid].cp < cp) lo = mid + 1;
        else hi = mid - 1;
    }
    return nullptr;
}
static int utf8_next(const char **ps, uint32_t *out) {
    const unsigned char *p = (const unsigned char *)*ps;
    if (!*p) return 0;
    uint32_t cp;
    if (p[0] < 0x80) { cp = p[0]; *ps += 1; }
    else if ((p[0] & 0xE0) == 0xC0 && p[1]) { cp = ((p[0] & 0x1F) << 6) | (p[1] & 0x3F); *ps += 2; }
    else if ((p[0] & 0xF0) == 0xE0 && p[1] && p[2]) { cp = ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F); *ps += 3; }
    else if ((p[0] & 0xF8) == 0xF0 && p[1] && p[2] && p[3]) { cp = ((p[0] & 7) << 18) | ((p[1] & 0x3F) << 12) | ((p[2] & 0x3F) << 6) | (p[3] & 0x3F); *ps += 4; }
    else { cp = '?'; *ps += 1; }
    *out = cp;
    return 1;
}
// draw a 16px-cell alpha glyph scaled to size (px)
static int glyph_advance(uint32_t cp, int size) {
    int cell = (cp < 0x80) ? LATIN_FONT_W : (CJK_FONT_W + 1);
    return (cell * size + 7) / 16;
}
static void draw_glyph_scaled(int x, int y, uint32_t cp, int size, uint32_t color) {
    const uint8_t *px = nullptr;
    int sw = 10, sh = 16, rows_stride = 5;
    if (cp < 0x80) {
        if (cp < 0x20 || cp > 0x7E) return;
        px = (const uint8_t *)LATIN_FONT[cp - 0x20].w;
    } else {
        const CjkGlyph *g = find_cjk_g(cp);
        if (!g) return;
        px = (const uint8_t *)g->w;
        sw = 16;
        rows_stride = 8;
    }
    int tw = (sw * size + 15) / 16;
    int th = size;
    if (tw < 1) tw = 1;
    for (int ty = 0; ty < th; ty++) {
        int sy = ty * sh / th;
        const uint8_t *row = px + sy * rows_stride;
        for (int tx = 0; tx < tw; tx++) {
            int sx = tx * sw / tw;
            int a = alpha4_at(row, sx);
            if (a) putpx_clip(x + tx, y + ty, color, a * 17);
        }
    }
}
struct Font { int size; };
class Renderer : public litehtml::document_container {
public:
    std::string base;
    std::string default_font = "Noto Sans SC";
    litehtml::uint_ptr create_font(const litehtml::tchar_t *, int size, int weight,
                                   litehtml::font_style, unsigned int, litehtml::font_metrics *fm) override {
        Font *f = new Font();
        f->size = size > 0 ? size : 16;
        if (fm) {
            fm->height = f->size;
            fm->ascent = f->size;
            fm->descent = 0;
            fm->x_height = f->size / 2;
            fm->draw_spaces = true;
        }
        (void)weight;
        return (litehtml::uint_ptr)f;
    }
    void delete_font(litehtml::uint_ptr hFont) override { delete (Font *)hFont; }
    int text_width(const litehtml::tchar_t *text, litehtml::uint_ptr hFont) override {
        Font *f = (Font *)hFont;
        int size = f ? f->size : 16;
        const char *p = text;
        uint32_t cp;
        int w = 0;
        while (utf8_next(&p, &cp)) w += glyph_advance(cp, size);
        return w;
    }
    void draw_text(litehtml::uint_ptr, const litehtml::tchar_t *text, litehtml::uint_ptr hFont,
                   litehtml::web_color color, const litehtml::position &pos) override {
        Font *f = (Font *)hFont;
        int size = f ? f->size : 16;
        uint32_t col = ((uint32_t)color.red << 16) | ((uint32_t)color.green << 8) | color.blue;
        int alpha = color.alpha;
        const char *p = text;
        uint32_t cp;
        int x = pos.x;
        int y = pos.y;
        while (utf8_next(&p, &cp)) {
            if (cp >= 0x20) {
                draw_glyph_scaled(x, y, cp, size, col);
                if (alpha < 255) { /* ignore alpha difference for glyphs */ }
            }
            x += glyph_advance(cp, size);
        }
    }
    int pt_to_px(int pt) override { return pt * 96 / 72; }
    int get_default_font_size() const override { return 16; }
    const litehtml::tchar_t *get_default_font_name() const override { return default_font.c_str(); }
    void draw_list_marker(litehtml::uint_ptr, const litehtml::list_marker &) override {}
    void load_image(const litehtml::tchar_t *, const litehtml::tchar_t *, bool) override {}
    void get_image_size(const litehtml::tchar_t *, const litehtml::tchar_t *, litehtml::size &sz) override { sz.width = 0; sz.height = 0; }
    void draw_background(litehtml::uint_ptr, const litehtml::background_paint &bg) override {
        const litehtml::position &p = bg.clip_box.width > 0 ? bg.clip_box : bg.border_box;
        if (bg.color.alpha == 0) return;
        uint32_t col = ((uint32_t)bg.color.red << 16) | ((uint32_t)bg.color.green << 8) | bg.color.blue;
        fill_rect(p.x, p.y, p.width, p.height, col, bg.color.alpha);
    }
    void draw_borders(litehtml::uint_ptr, const litehtml::borders &, const litehtml::position &, bool) override {}
    void set_caption(const litehtml::tchar_t *) override {}
    void set_base_url(const litehtml::tchar_t *base_url) override { base = base_url ? base_url : ""; }
    void link(const std::shared_ptr<litehtml::document> &, const litehtml::element::ptr &) override {}
    void on_anchor_click(const litehtml::tchar_t *, const litehtml::element::ptr &) override {}
    void set_cursor(const litehtml::tchar_t *) override {}
    void transform_text(litehtml::tstring &, litehtml::text_transform) override {}
    void import_css(litehtml::tstring &text, const litehtml::tstring &url, litehtml::tstring &baseurl) override {
        std::string u(url);
        if (u.size() > 7 && (u.rfind("http://", 0) == 0 || u.rfind("https://", 0) == 0)) return;
        std::string path = u[0] == '/' ? u.substr(1) : (base + u);
        FILE *f = fopen(path.c_str(), "rb");
        if (!f) return;
        fseek(f, 0, SEEK_END);
        long sz = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (sz > 0 && sz < 262144) {
            std::string css((size_t)sz, 0);
            size_t n = fread(&css[0], 1, (size_t)sz, f);
            css.resize(n);
            text = css;
            size_t sl = path.find_last_of('/');
            if (sl != std::string::npos) baseurl = path.substr(0, sl + 1);
        }
        fclose(f);
    }
    void set_clip(const litehtml::position &pos, const litehtml::border_radiuses &, bool valid_x, bool valid_y) override {
        Clip c{pos.x, pos.y, pos.width, pos.height};
        if (!valid_x) { c.x = 0; c.w = W; }
        if (!valid_y) { c.y = 0; c.h = H; }
        g_clips.push_back(c);
    }
    void del_clip() override { if (!g_clips.empty()) g_clips.pop_back(); }
    void get_client_rect(litehtml::position &client) const override { client = litehtml::position(0, 0, W, H); }
    std::shared_ptr<litehtml::element> create_element(const litehtml::tchar_t *, const litehtml::string_map &,
                                                      const std::shared_ptr<litehtml::document> &) override { return nullptr; }
    void get_media_features(litehtml::media_features &media) const override {
        media.type = litehtml::media_type_screen;
        media.width = W;
        media.height = H;
        media.device_width = W;
        media.device_height = H;
        media.color = 8;
        media.resolution = 160;
    }
    void get_language(litehtml::tstring &language, litehtml::tstring &culture) const override {
        language = "zh";
        culture = "CN";
    }
};

// ---------- tiny HTML patch helpers (DOM textContent / innerHTML / style) ----------
static bool read_file_str(const std::string &path, std::string &out, size_t maxn = 1024 * 1024) {
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz < 0 || (size_t)sz > maxn) { fclose(f); return false; }
    out.resize((size_t)sz);
    size_t n = fread(&out[0], 1, (size_t)sz, f);
    fclose(f);
    out.resize(n);
    return true;
}
static std::string extract_by_id(const std::string &html, const std::string &id, bool inner, bool style) {
    std::string pat = "id=\"" + id + "\"";
    size_t p = html.find(pat);
    if (p == std::string::npos) {
        pat = "id='" + id + "'";
        p = html.find(pat);
    }
    if (p == std::string::npos) return "";
    size_t lt = html.rfind('<', p);
    if (lt == std::string::npos) return "";
    size_t gt = html.find('>', p);
    if (gt == std::string::npos) return "";
    if (style) {
        std::string tag = html.substr(lt, gt - lt + 1);
        size_t sp = tag.find("style=\"");
        if (sp == std::string::npos) return "";
        size_t e = tag.find('"', sp + 7);
        if (e == std::string::npos) return "";
        return tag.substr(sp + 7, e - sp - 7);
    }
    if (!inner) return "";
    std::string tag;
    for (size_t i = lt + 1; i < gt && i < lt + 32; i++) {
        char c = html[i];
        if (isalnum((unsigned char)c) || c == '-' || c == ':' || c == '_') tag += c;
        else break;
    }
    if (tag.empty()) return "";
    size_t close = html.find("</" + tag, gt);
    if (close == std::string::npos) return "";
    return html.substr(gt + 1, close - gt - 1);
}
static std::string patch_by_id(std::string html, const std::string &id, const std::string &new_inner,
                               const std::string &new_style, bool do_inner, bool do_style) {
    std::string pat = "id=\"" + id + "\"";
    size_t p = html.find(pat);
    if (p == std::string::npos) {
        pat = "id='" + id + "'";
        p = html.find(pat);
    }
    if (p == std::string::npos) return html;
    size_t lt = html.rfind('<', p);
    size_t gt = html.find('>', p);
    if (lt == std::string::npos || gt == std::string::npos) return html;
    // style attribute on opening tag
    std::string open = html.substr(lt, gt - lt + 1);
    if (do_style) {
        size_t sp = open.find("style=\"");
        if (sp != std::string::npos) {
            size_t e = open.find('"', sp + 7);
            if (e != std::string::npos) open.erase(sp + 7, e - sp - 7).insert(sp + 7, new_style);
        } else {
            size_t slash = open.rfind('/');
            size_t pos = (slash != std::string::npos) ? slash : open.size() - 1;
            open.insert(pos, " style=\"" + new_style + "\"");
        }
        html.replace(lt, gt - lt + 1, open);
        gt = lt + open.size() - 1;
    }
    if (!do_inner) return html;
    std::string tag;
    for (size_t i = lt + 1; i < gt && i < lt + 32; i++) {
        char c = html[i];
        if (isalnum((unsigned char)c) || c == '-' || c == ':' || c == '_') tag += c;
        else break;
    }
    if (tag.empty()) return html;
    size_t close = html.find("</" + tag, gt);
    if (close == std::string::npos) return html;
    html.replace(gt + 1, close - gt - 1, new_inner);
    return html;
}
static std::string extract_scripts(std::string &html) {
    std::string out;
    size_t pos = 0;
    for (;;) {
        size_t s = html.find("<script", pos);
        if (s == std::string::npos) break;
        size_t gt = html.find('>', s);
        if (gt == std::string::npos) break;
        size_t e = html.find("</script", gt);
        if (e == std::string::npos) break;
        out += html.substr(gt + 1, e - gt - 1) + "\n;\n";
        pos = e + 8;
    }
    return out;
}

// ---------- QuickJS bridge ----------
struct JsEl { std::string id; JSValue obj; std::string init_text, init_html, init_style; };
static std::vector<JsEl> g_els;
static JSValue g_doc_obj;

static JSValue js_get_by_id(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    const char *ids = JS_ToCString(ctx, argv[0]);
    if (!ids) return JS_UNDEFINED;
    std::string id(ids);
    JS_FreeCString(ctx, ids);
    for (auto &e : g_els)
        if (e.id == id) return JS_DupValue(ctx, e.obj);
    JSValue obj = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, obj, "id", JS_NewString(ctx, id.c_str()));
    std::string t = extract_by_id(g_html_global, id, true, false);
    std::string h = t;
    std::string st = extract_by_id(g_html_global, id, false, true);
    JS_SetPropertyStr(ctx, obj, "textContent", JS_NewString(ctx, t.c_str()));
    JS_SetPropertyStr(ctx, obj, "innerHTML", JS_NewString(ctx, h.c_str()));
    JSValue style = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, style, "cssText", JS_NewString(ctx, st.c_str()));
    JS_SetPropertyStr(ctx, obj, "style", style);
    JS_SetPropertyStr(ctx, obj, "className", JS_NewString(ctx, ""));
    g_els.push_back(JsEl{id, JS_DupValue(ctx, obj), t, h, st});
    return obj;
}
static JSValue js_get_style_text(JSContext *ctx, JSValueConst el) {
    // build css text from style.cssText + common props
    JSValue style = JS_GetPropertyStr(ctx, el, "style");
    if (JS_IsUndefined(style) || JS_IsNull(style)) return JS_UNDEFINED;
    JSValue ct = JS_GetPropertyStr(ctx, style, "cssText");
    std::string css;
    if (JS_IsString(ct)) {
        const char *s = JS_ToCString(ctx, ct);
        if (s) { css = s; JS_FreeCString(ctx, s); }
    }
    JS_FreeValue(ctx, ct);
    static const char *props[] = {"color", "backgroundColor", "fontSize", "textAlign",
                                  "fontWeight", "display", "opacity", "letterSpacing", nullptr};
    static const char *cssn[] = {"color", "background-color", "font-size", "text-align",
                                 "font-weight", "display", "opacity", "letter-spacing", nullptr};
    for (int i = 0; props[i]; i++) {
        JSValue v = JS_GetPropertyStr(ctx, style, props[i]);
        if (JS_IsString(v)) {
            const char *s = JS_ToCString(ctx, v);
            if (s && *s) {
                if (!css.empty() && css.back() != ';') css += ";";
                css += cssn[i];
                css += ":";
                css += s;
                css += ";";
            }
            if (s) JS_FreeCString(ctx, s);
        }
        JS_FreeValue(ctx, v);
    }
    JS_FreeValue(ctx, style);
    return JS_NewString(ctx, css.c_str());
}
static JSValue js_console_log(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    for (int i = 0; i < argc; i++) {
        const char *s = JS_ToCString(ctx, argv[i]);
        if (s) { fprintf(stderr, "[js] %s\n", s); JS_FreeCString(ctx, s); }
    }
    return JS_UNDEFINED;
}
static JSValue js_penos_clock(JSContext *ctx, JSValueConst, int, JSValueConst *) {
    time_t t = time(nullptr);
    struct tm tm;
    localtime_r(&t, &tm);
    static const char *wd[7] = {"周日", "周一", "周二", "周三", "周四", "周五", "周六"};
    JSValue o = JS_NewObject(ctx);
    char b[16];
    snprintf(b, sizeof b, "%02d", tm.tm_hour); JS_SetPropertyStr(ctx, o, "hour", JS_NewString(ctx, b));
    snprintf(b, sizeof b, "%02d", tm.tm_min); JS_SetPropertyStr(ctx, o, "min", JS_NewString(ctx, b));
    snprintf(b, sizeof b, "%02d", tm.tm_sec); JS_SetPropertyStr(ctx, o, "sec", JS_NewString(ctx, b));
    snprintf(b, sizeof b, "%04d-%02d-%02d", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
    JS_SetPropertyStr(ctx, o, "date", JS_NewString(ctx, b));
    JS_SetPropertyStr(ctx, o, "weekday", JS_NewString(ctx, wd[tm.tm_wday]));
    return o;
}
static const char *env_or(const char *k, const char *d) {
    const char *v = getenv(k);
    return (v && *v) ? v : d;
}
static JSValue js_penos_status(JSContext *ctx, JSValueConst, int, JSValueConst *) {
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "battery", JS_NewString(ctx, env_or("PENOS_BATTERY", "--")));
    JS_SetPropertyStr(ctx, o, "charging", JS_NewString(ctx, env_or("PENOS_CHARGING", "")));
    JS_SetPropertyStr(ctx, o, "temp", JS_NewString(ctx, env_or("PENOS_TEMP", "--")));
    JS_SetPropertyStr(ctx, o, "weather", JS_NewString(ctx, env_or("PENOS_WEATHER", "")));
    JS_SetPropertyStr(ctx, o, "custom", JS_NewString(ctx, env_or("PENOS_CUSTOM", "")));
    return o;
}
static JSValue js_penos_config(JSContext *ctx, JSValueConst, int argc, JSValueConst *argv) {
    const char *k = argc > 0 ? JS_ToCString(ctx, argv[0]) : nullptr;
    if (!k) return JS_UNDEFINED;
    std::string key(k);
    JS_FreeCString(ctx, k);
    if (key == "clock_color") return JS_NewString(ctx, env_or("PENOS_CLOCK_COLOR", "#1d1b20"));
    if (key == "home_custom") return JS_NewString(ctx, env_or("PENOS_CUSTOM", ""));
    return JS_NewString(ctx, "");
}
static JSValue js_penos_noop(JSContext *, JSValueConst, int, JSValueConst *) { return JS_UNDEFINED; }

int main(int argc, char **argv) {
    if (argc < 4) {
        fprintf(stderr, "usage: %s <face_dir> <entry.html> <out.rgb565>\n", argv[0]);
        return 2;
    }
    std::string dir = argv[1];
    if (!dir.empty() && dir.back() != '/') dir += "/";
    std::string entry = argv[2];
    std::string out = argv[3];
    std::string html;
    if (!read_file_str(dir + entry, html)) {
        fprintf(stderr, "cannot read %s%s\n", dir.c_str(), entry.c_str());
        return 1;
    }
    g_html_global = html;
    std::string scripts = extract_scripts(html);
    if (!scripts.empty()) {
        JSRuntime *rt = JS_NewRuntime();
        JSContext *ctx = JS_NewContext(rt);
        JSValue global = JS_GetGlobalObject(ctx);
        JS_SetPropertyStr(ctx, global, "window", JS_DupValue(ctx, global));
        JS_SetPropertyStr(ctx, global, "innerWidth", JS_NewInt32(ctx, W));
        JS_SetPropertyStr(ctx, global, "innerHeight", JS_NewInt32(ctx, H));
        JSValue doc = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, doc, "getElementById", JS_NewCFunction(ctx, js_get_by_id, "getElementById", 1));
        JS_SetPropertyStr(ctx, global, "document", JS_DupValue(ctx, doc));
        JSValue penos = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, penos, "getClock", JS_NewCFunction(ctx, js_penos_clock, "getClock", 0));
        JS_SetPropertyStr(ctx, penos, "getStatus", JS_NewCFunction(ctx, js_penos_status, "getStatus", 0));
        JS_SetPropertyStr(ctx, penos, "getWeather", JS_NewCFunction(ctx, js_penos_status, "getWeather", 0));
        JS_SetPropertyStr(ctx, penos, "getConfig", JS_NewCFunction(ctx, js_penos_config, "getConfig", 1));
        JS_SetPropertyStr(ctx, penos, "setConfig", JS_NewCFunction(ctx, js_penos_noop, "setConfig", 2));
        JS_SetPropertyStr(ctx, penos, "openApp", JS_NewCFunction(ctx, js_penos_noop, "openApp", 1));
        JS_SetPropertyStr(ctx, penos, "redraw", JS_NewCFunction(ctx, js_penos_noop, "redraw", 0));
        JS_SetPropertyStr(ctx, global, "penos", JS_DupValue(ctx, penos));
        JSValue console = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, console, "log", JS_NewCFunction(ctx, js_console_log, "log", 1));
        JS_SetPropertyStr(ctx, global, "console", JS_DupValue(ctx, console));
        JS_SetPropertyStr(ctx, global, "setTimeout", JS_NewCFunction(ctx, js_penos_noop, "setTimeout", 2));
        JS_SetPropertyStr(ctx, global, "setInterval", JS_NewCFunction(ctx, js_penos_noop, "setInterval", 2));
        JSValue r = JS_Eval(ctx, scripts.c_str(), scripts.size(), "ocl.js", JS_EVAL_TYPE_GLOBAL);
        if (JS_IsException(r)) {
            JSValue ex = JS_GetException(ctx);
            const char *s = JS_ToCString(ctx, ex);
            fprintf(stderr, "js exception: %s\n", s ? s : "?");
            if (s) JS_FreeCString(ctx, s);
            JS_FreeValue(ctx, ex);
        }
        JS_FreeValue(ctx, r);
        // apply DOM patches
        for (auto &e : g_els) {
            JSValue tv = JS_GetPropertyStr(ctx, e.obj, "textContent");
            JSValue hv = JS_GetPropertyStr(ctx, e.obj, "innerHTML");
            JSValue sv = js_get_style_text(ctx, e.obj);
            std::string t, h, st;
            if (JS_IsString(tv)) { const char *s = JS_ToCString(ctx, tv); if (s) { t = s; JS_FreeCString(ctx, s); } }
            if (JS_IsString(hv)) { const char *s = JS_ToCString(ctx, hv); if (s) { h = s; JS_FreeCString(ctx, s); } }
            if (JS_IsString(sv)) { const char *s = JS_ToCString(ctx, sv); if (s) { st = s; JS_FreeCString(ctx, s); } }
            bool do_inner = false;
            std::string use_html;
            if (!h.empty() && h != e.init_html) { use_html = h; do_inner = true; }
            else if (!t.empty() && t != e.init_text) { use_html = t; do_inner = true; }
            bool do_style = !st.empty() && st != e.init_style;
            if (do_inner || do_style)
                html = patch_by_id(html, e.id, use_html, st, do_inner, do_style);
            JS_FreeValue(ctx, tv); JS_FreeValue(ctx, hv); JS_FreeValue(ctx, sv);
        }
        for (auto &e : g_els) JS_FreeValue(ctx, e.obj);
        g_els.clear();
        JS_FreeValue(ctx, doc); JS_FreeValue(ctx, console); JS_FreeValue(ctx, penos); JS_FreeValue(ctx, global);
        JS_FreeContext(ctx); JS_FreeRuntime(rt);
    }
    g_fb = (uint16_t *)malloc((size_t)W * H * 2);
    if (!g_fb) return 1;
    for (int i = 0; i < W * H; i++) g_fb[i] = rgb565(255, 255, 255);
    litehtml::context ctx;
    ctx.load_master_stylesheet(master_css);
    Renderer *rend = new Renderer();
    rend->base = dir;
    litehtml::document::ptr doc = litehtml::document::createFromUTF8(html.c_str(), rend, &ctx);
    if (!doc) {
        fprintf(stderr, "litehtml parse failed\n");
        return 1;
    }
    doc->render(W);
    g_clips.clear();
    g_clips.push_back(Clip{0, 0, W, H});
    litehtml::position clip(0, 0, W, H);
    doc->draw(0, 0, 0, &clip);
    FILE *of = fopen(out.c_str(), "wb");
    if (!of) {
        fprintf(stderr, "cannot write %s\n", out.c_str());
        return 1;
    }
    fwrite(g_fb, 1, (size_t)W * H * 2, of);
    fclose(of);
    fprintf(stderr, "oclrender ok %s\n", out.c_str());
    return 0;
}
