// Oberfläche des N8-WalkiTalki (LVGL 9).
//
// Aufbau wie im N8-Client: Kopfzeile mit Logo, Seiten-Knöpfen und Ein/Aus, darunter die Statusleiste,
// dann das Funkgerät (LED-Leiste, Raum, Display mit Sprecher, Laufzeit und Pegel) und die PTT-Taste.
// Das Layout richtet sich nach der Displaygröße (hochkant, quer, sehr flach). Gezeichnet wird nur, was
// sich ändert – so bleiben Pegel und Laufzeit auch über SPI flüssig.

#include "n8_ui.h"
#include "n8_scope.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>

#include "n8_fonts.h"

/* ------------------------------------------------------------------ Zustand */

typedef struct {
    bool big;               /* kürzere Seite ≥ 300 px */
    int pad, gap, radius;
    int header_h, nav, strip_h;
    int ptt_d;
    int seg_n, seg_h;
    const lv_font_t *f_small, *f_body, *f_bold, *f_bold_l, *f_mono_s, *f_room, *f_call, *f_time, *f_seg;
    const lv_font_t *f_icon_s, *f_icon, *f_icon_ptt;
    const lv_image_dsc_t *logo;
} metrics_t;

#define MAX_SEG 24
#define MAX_CHAT 40
#define HW_TEXT_MAX 900

static struct {
    n8_ui_config_t cfg;
    n8_ui_callbacks_t cb;
    n8_look_t look;
    metrics_t m;
    n8_layout_t layout;
    n8_page_t page;
    bool chat_enabled;
    lv_group_t *group;

    /* Kopfzeile */
    lv_obj_t *header, *nav_btn[N8_PAGE_COUNT], *badge, *badge_lbl, *power;
    lv_obj_t *wifi_bar[4], *wifi_x;  /* WLAN-Signal in der Kopfzeile */
    /* Statusleiste */
    lv_obj_t *strip, *st_dot_net, *st_net, *st_dot_room, *st_room, *st_count;
    /* Seiten */
    lv_obj_t *pages[N8_PAGE_COUNT];
    /* Funkgerät */
    lv_obj_t *radio, *led[4], *led_lbl[4], *clock;
    lv_obj_t *room, *count, *bat_icon, *bat;
    lv_obj_t *lcd, *arrow, *call, *timer, *info, *seg[MAX_SEG];
    lv_obj_t *ptt, *ptt_icon, *ptt_lbl, *chip, *chip_icon, *chip_lbl;
    lv_obj_t *scope;       /* Oszilloskop hinter der PTT-Taste */
    lv_obj_t *dtmf_btn, *dtmf_pad;  /* Umschalter und DTMF-Tastenfeld */
    lv_obj_t *ptt_hint;    /* „PTT: Leertaste“ auf dem Oszilloskop, wenn eine Taste belegt ist */
    bool dtmf_on;
    /* Chat */
    lv_obj_t *chat_list, *chat_ta, *chat_title;
    int chat_count;
    /* Stationen */
    lv_obj_t *st_list, *st_title;

    /* Einstellungen: WLAN und FRN-Konto */
    n8_account_t acc;
    lv_obj_t *net_info, *ssid_ta, *kb, *toast, *upd_info, *sig_info;
    char net_text[96];
    char upd_text[96];
    lv_obj_t *sd_info, *sd_fmt_btn;  /* Einstellungen → SD-Karte */
    char sd_text[200];
    uint32_t sd_fmt_armed;           /* Formatieren erst beim zweiten Antippen */
    int set_cat;                     /* geöffnete Seite der Einstellungen (N8_SET_…) */
    lv_obj_t *set_rows[N8_SET_COUNT];  /* Zeilen der Übersicht (für die Suche) */
    lv_obj_t *set_note[N8_SET_COUNT];  /* Hinweise darin (zeigen den Stand) */
    lv_obj_t *set_group[2][2];       /* Überschrift und Karte je Gruppe */
    uint32_t sec_closed[N8_SET_COUNT]; /* zugeklappte Abschnitte je Seite */
    lv_obj_t *val_lbl[8], *val_help[8];  /* Wert und Erklärung an den Reglern */
    char *hw_text;                   /* Hardware-Infos (Heap: beim CYD ist der Platz für feste Variablen knapp) */
    lv_obj_t *hw_val[48];
    int hw_n;
    char wifi_list[12][33];
    int wifi_count;
    char rooms[32][32];
    int room_count;
    lv_obj_t *room_popup;

    n8_model_t cur;
    bool have_cur;
    int lit;               /* leuchtende Pegelsegmente */
    bool ptt_tx;           /* PTT-Taste zeigt „Sendet“ */
    int ptt_glow;
} ui;

/* ------------------------------------------------------------------ Hilfen */

static lv_obj_t *box(lv_obj_t *parent) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(o, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    return o;
}

static lv_obj_t *row(lv_obj_t *parent, int gap) {
    lv_obj_t *o = box(parent);
    lv_obj_set_size(o, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(o, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(o, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(o, gap, 0);
    return o;
}

/* Senkrecht scrollbarer Bereich. Er muss anklickbar sein, sonst findet LVGL beim Wischen kein Ziel
 * (nicht anklickbare Objekte fallen beim Treffertest durch) und es scrollt nichts. */
static void scroller(lv_obj_t *o, lv_scrollbar_mode_t bar) {
    lv_obj_add_flag(o, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLL_MOMENTUM);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICK_FOCUSABLE);
    lv_obj_set_scroll_dir(o, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(o, bar);
}

static lv_obj_t *label(lv_obj_t *parent, const lv_font_t *f, lv_color_t c, const char *txt) {
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, c, 0);
    lv_label_set_text(l, txt);
    return l;
}

static void set_text(lv_obj_t *l, const char *txt) {
    if (!l) return;
    const char *old = lv_label_get_text(l);
    if (old && strcmp(old, txt) == 0) return;  /* nichts neu zeichnen */
    lv_label_set_text(l, txt);
}

static void set_color(lv_obj_t *o, lv_color_t c) {
    if (!o) return;
    lv_color_t old = lv_obj_get_style_text_color(o, 0);
    if (lv_color_eq(old, c)) return;
    lv_obj_set_style_text_color(o, c, 0);
}

static void glass(lv_obj_t *o, int radius) {
    const n8_look_t *l = &ui.look;
    lv_obj_set_style_radius(o, radius, 0);
    lv_obj_set_style_bg_color(o, l->glass, 0);
    lv_obj_set_style_bg_opa(o, ui.cfg.monochrome ? LV_OPA_TRANSP : l->glass_opa, 0);
    lv_obj_set_style_border_color(o, ui.cfg.monochrome ? lv_color_black() : l->glass_border, 0);
    lv_obj_set_style_border_opa(o, ui.cfg.monochrome ? LV_OPA_COVER : l->glass_border_opa, 0);
    lv_obj_set_style_border_width(o, 1, 0);
}

static void focus_style(lv_obj_t *o) {
    lv_obj_set_style_outline_color(o, ui.look.accent, LV_STATE_FOCUS_KEY);
    lv_obj_set_style_outline_width(o, 2, LV_STATE_FOCUS_KEY);
    lv_obj_set_style_outline_pad(o, 1, LV_STATE_FOCUS_KEY);
}

static void grad(lv_obj_t *o, uint32_t top, uint32_t bottom) {
    lv_obj_set_style_bg_color(o, n8_rgb(top), 0);
    if (ui.cfg.monochrome) {
        lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
        return;
    }
    lv_obj_set_style_bg_grad_color(o, n8_rgb(bottom), 0);
    lv_obj_set_style_bg_grad_dir(o, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(o, n8_alpha(top) ? n8_alpha(top) : LV_OPA_COVER, 0);
}

static lv_color_t alpha_on(lv_color_t c, lv_color_t base, lv_opa_t a) { return lv_color_mix(c, base, a); }

/* ------------------------------------------------------------------ Maße */

static void metrics(void) {
    int w = ui.cfg.width, h = ui.cfg.height;
    int mn = w < h ? w : h;
    metrics_t *m = &ui.m;
    memset(m, 0, sizeof(*m));
    ui.layout = h < 200 ? N8_LAYOUT_STRIP : (h > w ? N8_LAYOUT_PORTRAIT : N8_LAYOUT_LANDSCAPE);
    m->big = mn >= 300;
    m->pad = m->big ? 8 : 4;
    m->gap = m->big ? 6 : 4;
    m->radius = m->big ? 16 : 12;
    m->header_h = ui.layout == N8_LAYOUT_STRIP ? 28 : (m->big ? 44 : 36);
    m->nav = m->header_h - (m->big ? 10 : 8);
    m->strip_h = ui.layout == N8_LAYOUT_STRIP ? 0 : (m->big ? 20 : 16);
    m->seg_n = m->big ? 20 : 16;
    m->seg_h = m->big ? 9 : 7;
    m->f_small = &n8_sans_12;
    m->f_body = m->big ? &n8_sans_14 : &n8_sans_12;
    m->f_bold = m->big ? &n8_sans_bold_14 : &n8_sans_bold_12;
    m->f_bold_l = m->big ? &n8_sans_bold_20 : &n8_sans_bold_16;
    m->f_mono_s = m->big ? &n8_mono_14 : &n8_mono_12;
    m->f_room = m->big ? &n8_mono_14 : &n8_mono_12;
    m->f_call = m->big ? &n8_mono_28 : (w < 200 ? &n8_mono_14 : &n8_mono_20);
    m->f_time = m->big ? &n8_mono_20 : &n8_mono_14;
    m->f_seg = m->big ? &n8_seg_28 : &n8_seg_20;
    m->f_icon_s = &n8_icons_14;
    m->f_icon = m->big ? &n8_icons_24 : &n8_icons_18;
    m->f_icon_ptt = m->big ? &n8_icons_40 : &n8_icons_24;
    m->logo = m->big ? &n8_logo_36 : &n8_logo_26;
}

/* ------------------------------------------------------------------ Kopfzeile */

static void show_page(n8_page_t p);
static void room_open_cb(lv_event_t *e);
static void rebuild(void);
static void chat_replay(void);

static void nav_cb(lv_event_t *e) {
    show_page((n8_page_t)(intptr_t)lv_event_get_user_data(e));
}

static void power_cb(lv_event_t *e) {
    (void)e;
    if (ui.cb.power) ui.cb.power();
}

static lv_obj_t *round_btn(lv_obj_t *parent, int d, const char *icon, const lv_font_t *f) {
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, d, d);
    lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_opa(b, LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_color(b, ui.look.accent, LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(b, 60, LV_STATE_PRESSED);
    focus_style(b);
    lv_obj_t *l = label(b, f, ui.look.text, icon);
    lv_obj_center(l);
    lv_group_add_obj(ui.group, b);
    return b;
}

/* WLAN-Signal: vier ansteigende Balken; ohne Verbindung grau mit rotem Strich */
static lv_obj_t *build_wifi(lv_obj_t *parent) {
    const metrics_t *m = &ui.m;
    int bw = m->big ? 5 : 4, step = m->big ? 4 : 3, h0 = m->big ? 6 : 5;
    lv_obj_t *w = box(parent);
    lv_obj_set_size(w, 4 * bw + 3 * 2, h0 + 3 * step);
    for (int i = 0; i < 4; i++) {
        lv_obj_t *b = ui.wifi_bar[i] = box(w);
        lv_obj_set_size(b, bw, h0 + i * step);
        lv_obj_align(b, LV_ALIGN_BOTTOM_LEFT, i * (bw + 2), 0);
        lv_obj_set_style_radius(b, 1, 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(b, ui.look.text_dim, 0);
    }
    /* Strich quer über die Balken, wenn kein WLAN da ist */
    lv_obj_t *x = ui.wifi_x = box(w);
    lv_obj_set_size(x, 4 * bw + 3 * 2 + 2, 2);
    lv_obj_center(x);
    lv_obj_set_style_transform_rotation(x, -350, 0);
    lv_obj_set_style_transform_pivot_x(x, lv_pct(50), 0);
    lv_obj_set_style_transform_pivot_y(x, lv_pct(50), 0);
    lv_obj_set_style_bg_opa(x, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(x, lv_color_hex(N8_RED), 0);
    return w;
}

static void set_sig_text(bool up, int rssi) {
    if (!ui.sig_info) return;
    char b[48];
    if (!up) snprintf(b, sizeof b, "WLAN-Signal: keine Verbindung");
    else {
        const char *q = rssi > -60 ? "sehr gut" : rssi > -70 ? "gut" : rssi > -80 ? "mäßig" : "schwach";
        snprintf(b, sizeof b, "WLAN-Signal: %d dBm (%s)", rssi, q);
    }
    lv_label_set_text(ui.sig_info, b);
}

static void set_wifi(bool up, int bars) {
    if (!ui.wifi_bar[0]) return;
    if (!up) bars = 0;
    lv_color_t on = ui.cfg.monochrome ? lv_color_black()
                                      : lv_color_hex(bars >= 3 ? N8_GREEN : (bars == 2 ? N8_AMBER : N8_RED));
    for (int i = 0; i < 4; i++)
        lv_obj_set_style_bg_color(ui.wifi_bar[i], i < bars ? on : ui.look.text_dim, 0);
    if (up) lv_obj_add_flag(ui.wifi_x, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_remove_flag(ui.wifi_x, LV_OBJ_FLAG_HIDDEN);
}

static void build_header(lv_obj_t *scr) {
    const metrics_t *m = &ui.m;
    const n8_look_t *l = &ui.look;
    lv_obj_t *h = ui.header = box(scr);
    lv_obj_set_size(h, ui.cfg.width - 2 * m->pad, m->header_h);
    lv_obj_set_pos(h, m->pad, m->pad);
    glass(h, m->header_h / 2);
    lv_obj_set_style_bg_color(h, l->header, 0);
    lv_obj_set_style_bg_opa(h, ui.cfg.monochrome ? LV_OPA_TRANSP : l->header_opa, 0);
    lv_obj_set_style_pad_hor(h, 4, 0);
    lv_obj_set_flex_flow(h, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(h, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    /* Logo */
    lv_obj_t *logo = lv_image_create(h);
    lv_image_set_src(logo, m->logo);
    if (ui.layout == N8_LAYOUT_STRIP) lv_image_set_scale(logo, 256 * 22 / 26);

    /* Seiten */
    lv_obj_t *nav = box(h);
    lv_obj_set_size(nav, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    /* Seitenknöpfe genau in der Mitte, unabhängig von der Breite von Logo und Ein/Aus */
    lv_obj_add_flag(nav, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_align(nav, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_flex_flow(nav, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(nav, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(nav, m->big ? 8 : 4, 0);
    static const char *icons[N8_PAGE_COUNT] = {N8_ICON_TOWER, N8_ICON_CHAT, N8_ICON_USERS, N8_ICON_GEAR};
    const lv_font_t *fi = m->big ? &n8_icons_18 : &n8_icons_14;
    for (int i = 0; i < N8_PAGE_COUNT; i++) {
        lv_obj_t *b = ui.nav_btn[i] = round_btn(nav, m->nav, icons[i], fi);
        lv_obj_add_event_cb(b, nav_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        if (i == N8_PAGE_CHAT && !ui.chat_enabled) lv_obj_add_flag(b, LV_OBJ_FLAG_HIDDEN);
    }
    /* Zähler ungelesener Nachrichten am Chat-Knopf */
    ui.badge = box(nav);
    lv_obj_add_flag(ui.badge, LV_OBJ_FLAG_IGNORE_LAYOUT | LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_size(ui.badge, 14, 14);
    lv_obj_set_style_radius(ui.badge, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(ui.badge, lv_color_hex(N8_RED), 0);
    lv_obj_set_style_bg_opa(ui.badge, LV_OPA_COVER, 0);
    ui.badge_lbl = label(ui.badge, &n8_sans_bold_12, lv_color_white(), "");
    lv_obj_center(ui.badge_lbl);

    /* Rechts: WLAN-Signal und Ein/Aus */
    lv_obj_t *rc = box(h);
    lv_obj_set_flex_flow(rc, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(rc, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(rc, m->big ? 8 : 5, 0);
    lv_obj_t *wf = build_wifi(rc);
    lv_obj_t *p = ui.power = round_btn(rc, m->nav, N8_ICON_POWER, fi);
    /* feste Breite: die automatische Breite ließ das WLAN-Symbol außen vor */
    lv_obj_set_size(rc, lv_obj_get_style_width(wf, 0) + (m->big ? 8 : 5) + m->nav, m->nav);
    if (ui.cfg.width < 200) {
        /* sehr schmal (T-Embed CC1101 hochkant): kein Platz für das WLAN-Symbol neben den Knöpfen;
         * das Signal steht in den Einstellungen und in der Statusleiste */
        lv_obj_add_flag(wf, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_size(rc, m->nav, m->nav);
    }
    lv_obj_set_style_bg_color(p, lv_color_hex(N8_RED), 0);
    lv_obj_set_style_bg_opa(p, 60, 0);
    lv_obj_set_style_border_color(p, lv_color_hex(N8_RED), 0);
    lv_obj_set_style_border_opa(p, 110, 0);
    lv_obj_set_style_text_color(lv_obj_get_child(p, 0), lv_color_hex(0xFFB4AE), 0);
    lv_obj_add_event_cb(p, power_cb, LV_EVENT_CLICKED, NULL);
}

static void update_nav(void) {
    for (int i = 0; i < N8_PAGE_COUNT; i++) {
        lv_obj_t *b = ui.nav_btn[i];
        bool on = (int)ui.page == i;
        lv_obj_set_style_bg_color(b, ui.look.accent, 0);
        lv_obj_set_style_bg_opa(b, on ? 46 : LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_color(b, ui.look.accent, 0);
        lv_obj_set_style_border_opa(b, on ? 102 : LV_OPA_TRANSP, 0);
        lv_obj_set_style_text_color(lv_obj_get_child(b, 0), on ? ui.look.accent : ui.look.text, 0);
    }
}

static void update_badge(uint16_t unread) {
    if (!ui.badge) return;
    if (!unread || !ui.chat_enabled || ui.page == N8_PAGE_CHAT) {
        lv_obj_add_flag(ui.badge, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    char b[6];
    snprintf(b, sizeof b, "%u", unread > 9 ? 9 : unread);
    set_text(ui.badge_lbl, b);
    lv_obj_remove_flag(ui.badge, LV_OBJ_FLAG_HIDDEN);
    lv_obj_t *chat = ui.nav_btn[N8_PAGE_CHAT];
    lv_obj_update_layout(chat);
    lv_obj_set_pos(ui.badge, lv_obj_get_x(chat) + ui.m.nav - 10, lv_obj_get_y(chat) - 2);
}

/* ------------------------------------------------------------------ Statusleiste */

static lv_obj_t *dot(lv_obj_t *parent, int d) {
    lv_obj_t *o = box(parent);
    lv_obj_set_size(o, d, d);
    lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(o, lv_color_hex(N8_GREY), 0);
    return o;
}

static void build_strip(lv_obj_t *scr) {
    const metrics_t *m = &ui.m;
    const n8_look_t *l = &ui.look;
    if (!m->strip_h) return;
    lv_obj_t *s = ui.strip = box(scr);
    lv_obj_set_size(s, ui.cfg.width - 2 * m->pad - 2 * m->radius, m->strip_h);
    lv_obj_set_pos(s, m->pad + m->radius, m->pad + m->header_h);
    lv_obj_set_style_bg_color(s, l->strip, 0);
    lv_obj_set_style_bg_opa(s, ui.cfg.monochrome ? LV_OPA_TRANSP : l->strip_opa, 0);
    lv_obj_set_style_radius(s, 0, 0);
    lv_obj_set_style_pad_hor(s, 6, 0);
    lv_obj_set_flex_flow(s, LV_FLEX_FLOW_ROW);
    /* mittig, solange alles passt; auf schmalen Displays linksbündig (sonst wird vorne abgeschnitten) */
    lv_obj_set_flex_align(s, ui.cfg.width >= 300 ? LV_FLEX_ALIGN_CENTER : LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(s, 4, 0);

    ui.st_dot_net = dot(s, 6);
    label(s, &n8_sans_bold_12, l->text, "FRN");
    ui.st_net = label(s, &n8_sans_bold_12, l->accent, "Getrennt");
    lv_obj_set_style_margin_right(ui.st_net, 6, 0);
    ui.st_dot_room = dot(s, 6);
    lv_obj_set_style_bg_color(ui.st_dot_room, lv_color_hex(N8_BLUE), 0);
    label(s, &n8_sans_12, l->text_dim, "Raum");
    ui.st_room = label(s, &n8_sans_bold_12, l->accent, "–");
    lv_label_set_long_mode(ui.st_room, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_max_width(ui.st_room, ui.cfg.width / 3, 0);
    lv_obj_set_style_margin_right(ui.st_room, 6, 0);
    if (ui.cfg.width >= 400) {
        label(s, &n8_sans_12, l->text_dim, "Stationen");
        ui.st_count = label(s, &n8_sans_bold_12, l->accent, "0");
    }
}

/* ------------------------------------------------------------------ Funkgerät */

static void mode_cb(lv_event_t *e) {
    (void)e;
    n8_model_t next = ui.cur;
    next.mode = (n8_mode_t)((ui.cur.mode + 1) % 3);
    if (ui.cb.mode) ui.cb.mode(next.mode);
    n8_ui_update(&next);
}

static void ptt_cb(lv_event_t *e) {
    lv_event_code_t c = lv_event_get_code(e);
    if (ui.cur.mode != N8_MODE_QRV) return;
    if (c == LV_EVENT_PRESSED) {
        if (ui.cb.ptt) ui.cb.ptt(true);
    } else if (c == LV_EVENT_RELEASED || c == LV_EVENT_PRESS_LOST) {
        if (ui.cb.ptt) ui.cb.ptt(false);
    }
}

static lv_obj_t *build_chip(lv_obj_t *parent) {
    const metrics_t *m = &ui.m;
    lv_obj_t *c = ui.chip = lv_button_create(parent);
    lv_obj_remove_style_all(c);
    lv_obj_set_size(c, LV_SIZE_CONTENT, m->big ? 30 : 24);
    lv_obj_set_style_radius(c, 10, 0);
    lv_obj_set_style_border_width(c, 1, 0);
    lv_obj_set_style_bg_opa(c, 40, 0);
    lv_obj_set_style_pad_hor(c, m->big ? 10 : 7, 0);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(c, 5, 0);
    focus_style(c);
    ui.chip_icon = label(c, &n8_icons_14, lv_color_hex(N8_GREEN), N8_ICON_RADIO);
    ui.chip_lbl = label(c, m->f_mono_s, lv_color_hex(N8_GREEN), "QRV");
    label(c, &n8_icons_14, lv_color_hex(N8_GREEN), N8_ICON_CARET_DOWN);
    lv_obj_add_event_cb(c, mode_cb, LV_EVENT_CLICKED, NULL);
    lv_group_add_obj(ui.group, c);
    return c;
}

static void build_ptt(lv_obj_t *parent, int d) {
    lv_obj_t *b = ui.ptt = lv_button_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, d, d);
    lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, 0);
    /* leicht durchscheinend, damit die Kurve des Oszilloskops dahinter zu ahnen ist */
    lv_obj_set_style_bg_opa(b, ui.cfg.monochrome ? LV_OPA_COVER : 225, 0);
    lv_obj_set_style_border_width(b, 2, 0);
    lv_obj_set_style_border_color(b, lv_color_white(), 0);
    lv_obj_set_style_border_opa(b, 70, 0);
    if (!ui.cfg.monochrome) {
        lv_obj_set_style_shadow_width(b, d / 7, 0);
        lv_obj_set_style_shadow_opa(b, 110, 0);
    }
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(b, d > 110 ? 4 : 1, 0);
    focus_style(b);
    ui.ptt_icon = label(b, d > 110 ? &n8_icons_40 : (d > 70 ? &n8_icons_24 : &n8_icons_18), lv_color_white(), N8_ICON_MIC);
    ui.ptt_lbl = label(b, d > 110 ? &n8_sans_bold_20 : (d > 70 ? &n8_sans_bold_14 : &n8_sans_bold_12), lv_color_white(), "PTT");
    lv_obj_set_style_text_letter_space(ui.ptt_lbl, 2, 0);
    lv_obj_add_event_cb(b, ptt_cb, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(b, ptt_cb, LV_EVENT_RELEASED, NULL);
    lv_obj_add_event_cb(b, ptt_cb, LV_EVENT_PRESS_LOST, NULL);
    lv_group_add_obj(ui.group, b);
}

static void style_ptt(bool tx, n8_mode_t mode) {
    if (!ui.ptt) return;
    uint32_t top, bottom;
    const char *txt;
    if (mode == N8_MODE_QRL) {
        top = 0x8A8F9C; bottom = 0x4B505C; txt = "HÖREN";
    } else if (mode == N8_MODE_QRT) {
        top = 0x6B4A4E; bottom = 0x3A2629; txt = "STUMM";
    } else if (tx) {
        top = 0xFF5FDF; bottom = 0xB0189A; txt = "SENDET";
    } else {
        uint32_t a = ui.look.preset->accent & 0xFFFFFF;
        top = a; bottom = 0x2A6FD8; txt = "PTT";
        if (ui.look.light) bottom = 0x1F5FD6;
    }
    lv_obj_set_style_bg_color(ui.ptt, lv_color_hex(top), 0);
    lv_obj_set_style_bg_grad_color(ui.ptt, lv_color_hex(bottom), 0);
    lv_obj_set_style_bg_grad_dir(ui.ptt, ui.cfg.monochrome ? LV_GRAD_DIR_NONE : LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_shadow_color(ui.ptt, lv_color_hex(tx ? N8_TX : top), 0);
    lv_label_set_text(ui.ptt_icon, mode == N8_MODE_QRL ? N8_ICON_EAR : (mode == N8_MODE_QRT ? N8_ICON_MUTE : N8_ICON_MIC));
    set_text(ui.ptt_lbl, txt);
    if (ui.cfg.monochrome) {
        lv_obj_set_style_bg_color(ui.ptt, tx ? lv_color_black() : lv_color_white(), 0);
        lv_obj_set_style_border_color(ui.ptt, lv_color_black(), 0);
        lv_obj_set_style_border_opa(ui.ptt, LV_OPA_COVER, 0);
        lv_obj_set_style_text_color(ui.ptt_icon, tx ? lv_color_white() : lv_color_black(), 0);
        lv_obj_set_style_text_color(ui.ptt_lbl, tx ? lv_color_white() : lv_color_black(), 0);
    }
}

static void style_chip(n8_mode_t mode) {
    if (!ui.chip) return;
    static const char *names[] = {"QRV", "QRL", "QRT"};
    static const uint32_t cols[] = {N8_GREEN, N8_AMBER, N8_RED};
    lv_color_t c = ui.cfg.monochrome ? lv_color_black() : lv_color_hex(cols[mode]);
    lv_obj_set_style_bg_color(ui.chip, c, 0);
    lv_obj_set_style_border_color(ui.chip, c, 0);
    lv_obj_set_style_border_opa(ui.chip, 140, 0);
    uint32_t n = lv_obj_get_child_count(ui.chip);
    for (uint32_t i = 0; i < n; i++) lv_obj_set_style_text_color(lv_obj_get_child(ui.chip, i), c, 0);
    set_text(ui.chip_lbl, names[mode]);
}

static void build_led(lv_obj_t *parent, int i, const char *name) {
    const n8_skin_t *s = ui.look.skin;
    lv_obj_t *r = box(parent);
    lv_obj_set_size(r, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(r, ui.m.big ? 4 : 3, 0);
    ui.led[i] = dot(r, ui.m.big ? 10 : 8);
    lv_obj_set_style_bg_color(ui.led[i], lv_color_hex(s->light_body ? 0xC3CBD5 : 0x262B38), 0);
    lv_obj_set_style_border_width(ui.led[i], 1, 0);
    lv_obj_set_style_border_color(ui.led[i], lv_color_black(), 0);
    lv_obj_set_style_border_opa(ui.led[i], 60, 0);
    ui.led_lbl[i] = label(r, ui.m.f_mono_s, n8_rgb(s->light_body ? 0xFF17202B : 0xFFFFFFFF), name);
}

static void set_led(int i, bool on, uint32_t color) {
    const n8_skin_t *s = ui.look.skin;
    lv_color_t off = ui.cfg.monochrome ? lv_color_white() : lv_color_hex(s->light_body ? 0xC3CBD5 : 0x262B38);
    if (on && ui.cfg.monochrome) color = 0x000000;
    lv_color_t c = on ? lv_color_hex(color) : off;
    if (!lv_color_eq(lv_obj_get_style_bg_color(ui.led[i], 0), c)) {
        lv_obj_set_style_bg_color(ui.led[i], c, 0);
        if (!ui.cfg.monochrome) {
            lv_obj_set_style_shadow_color(ui.led[i], c, 0);
            lv_obj_set_style_shadow_width(ui.led[i], on ? 8 : 0, 0);
            lv_obj_set_style_shadow_opa(ui.led[i], on ? 150 : 0, 0);
        }
    }
    lv_color_t body_bg = n8_rgb(s->body_bottom);
    lv_color_t strong = n8_rgb(s->light_body ? 0xFF17202B : 0xFFF5F7FB);
    set_color(ui.led_lbl[i], on ? strong : alpha_on(strong, body_bg, ui.cfg.monochrome ? 120 : 100));
}

/* Gehäuse im Stil des gewählten Funkgeräts (für das Funkgerät und das Oszilloskop daneben) */
static lv_obj_t *body_panel(lv_obj_t *parent) {
    const metrics_t *m = &ui.m;
    const n8_skin_t *s = ui.look.skin;
    lv_obj_t *r = box(parent);
    lv_obj_set_style_radius(r, m->big ? (s->radius > 18 ? 18 : s->radius) : 12, 0);
    grad(r, s->body_top, s->body_bottom);
    lv_obj_set_style_border_width(r, 1, 0);
    lv_obj_set_style_border_color(r, n8_rgb(s->body_border), 0);
    lv_obj_set_style_border_opa(r, n8_alpha(s->body_border), 0);
    if (ui.cfg.monochrome) {
        lv_obj_set_style_bg_color(r, lv_color_white(), 0);
        lv_obj_set_style_border_color(r, lv_color_black(), 0);
        lv_obj_set_style_border_opa(r, LV_OPA_COVER, 0);
    }
    lv_obj_set_style_pad_all(r, m->big ? 10 : 6, 0);
    lv_obj_set_style_pad_row(r, m->big ? 8 : 5, 0);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_COLUMN);
    return r;
}

/* Bildschirm wie das Display des Funkgeräts */
static void lcd_style(lv_obj_t *lcd) {
    const metrics_t *m = &ui.m;
    const n8_skin_t *s = ui.look.skin;
    lv_obj_set_style_radius(lcd, m->big ? 10 : 8, 0);
    grad(lcd, s->lcd_top, s->lcd_bottom);
    lv_obj_set_style_border_width(lcd, 1, 0);
    lv_obj_set_style_border_color(lcd, n8_rgb(s->lcd_border), 0);
    lv_obj_set_style_border_opa(lcd, n8_alpha(s->lcd_border), 0);
    if (ui.cfg.monochrome) {
        lv_obj_set_style_bg_color(lcd, lv_color_white(), 0);
        lv_obj_set_style_border_color(lcd, lv_color_black(), 0);
        lv_obj_set_style_border_opa(lcd, LV_OPA_COVER, 0);
    }
}

static void build_radio(lv_obj_t *parent) {
    const metrics_t *m = &ui.m;
    const n8_skin_t *s = ui.look.skin;
    lv_color_t strong = n8_rgb(s->light_body ? 0xFF17202B : 0xFFFFFFFF);
    lv_color_t lcd_tint = strcmp(s->id, "n8") == 0 ? ui.look.accent : n8_rgb(s->light_lcd ? s->badge_top : s->accent);

    lv_obj_t *r = ui.radio = body_panel(parent);

    /* LED-Leiste und Uhr */
    lv_obj_t *r1 = row(r, m->big ? 12 : 5);
    build_led(r1, 0, "RX");
    build_led(r1, 1, "TX");
    build_led(r1, 2, "NET");
    build_led(r1, 3, "BT");
    lv_obj_t *sp = box(r1);
    lv_obj_set_height(sp, 1);
    lv_obj_set_flex_grow(sp, 1);
    ui.clock = label(r1, m->f_time, strong, "--:--");

    /* Raum, Stationen, Akku */
    lv_obj_t *r2 = row(r, 4);
    lv_obj_add_flag(r2, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(r2, room_open_cb, LV_EVENT_CLICKED, NULL);
    ui.room = label(r2, m->f_room, lcd_tint, "–");
    lv_obj_set_style_text_letter_space(ui.room, m->big ? 1 : 0, 0);
    lv_label_set_long_mode(ui.room, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_max_width(ui.room, lv_pct(m->big ? 55 : 50), 0);
    label(r2, &n8_icons_14, lcd_tint, N8_ICON_CARET_DOWN);
    lv_obj_t *sp2 = box(r2);
    lv_obj_set_height(sp2, 1);
    lv_obj_set_flex_grow(sp2, 1);
    ui.count = label(r2, m->f_mono_s, alpha_on(strong, n8_rgb(s->body_bottom), 190), "");
    lv_obj_set_style_margin_right(ui.count, m->big ? 6 : 2, 0);
    ui.bat_icon = label(r2, &n8_icons_14, alpha_on(strong, n8_rgb(s->body_bottom), 190), "");
    ui.bat = label(r2, m->f_mono_s, alpha_on(strong, n8_rgb(s->body_bottom), 190), "");
    if (!ui.cfg.has_battery) {
        lv_obj_add_flag(ui.bat_icon, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(ui.bat, LV_OBJ_FLAG_HIDDEN);
    }

    /* Display */
    lv_obj_t *lcd = ui.lcd = box(r);
    lv_obj_set_size(lcd, lv_pct(100), LV_SIZE_CONTENT);
    lcd_style(lcd);
    lv_obj_set_style_pad_hor(lcd, m->big ? 10 : 6, 0);
    lv_obj_set_style_pad_ver(lcd, m->big ? 8 : 5, 0);
    lv_obj_set_style_pad_row(lcd, m->big ? 4 : 2, 0);
    lv_obj_set_flex_flow(lcd, LV_FLEX_FLOW_COLUMN);

    lv_obj_t *l1 = row(lcd, m->big ? 6 : 4);
    ui.arrow = label(l1, m->f_icon, n8_rgb(s->text), "");
    ui.call = label(l1, m->f_call, n8_rgb(s->bright), "");
    lv_obj_set_style_text_letter_space(ui.call, 1, 0);
    lv_label_set_long_mode(ui.call, LV_LABEL_LONG_DOT);
    lv_obj_set_flex_grow(ui.call, 1);
    ui.timer = label(l1, s->segment ? m->f_seg : m->f_call, n8_rgb(s->bright), "");

    ui.info = label(lcd, m->f_body, alpha_on(n8_rgb(s->text), n8_rgb(s->lcd_bottom), 180), "");
    lv_obj_set_width(ui.info, lv_pct(100));
    lv_label_set_long_mode(ui.info, LV_LABEL_LONG_DOT);

    lv_obj_t *meter = row(lcd, 2);
    lv_obj_set_style_pad_top(meter, 2, 0);
    for (int i = 0; i < m->seg_n; i++) {
        lv_obj_t *sg = ui.seg[i] = box(meter);
        lv_obj_set_height(sg, m->seg_h);
        lv_obj_set_flex_grow(sg, 1);
        lv_obj_set_style_radius(sg, 2, 0);
        lv_obj_set_style_bg_opa(sg, LV_OPA_COVER, 0);
        int pct = i * 100 / m->seg_n;
        uint32_t col = pct < 70 ? N8_GREEN : (pct < 88 ? N8_AMBER : N8_RED);
        /* unbeleuchtet: Farbe schwach auf dem Displaygrund */
        lv_obj_set_style_bg_color(sg, ui.cfg.monochrome ? lv_color_hex(0xDDDDDD)
                                                     : lv_color_mix(lv_color_hex(col), n8_rgb(s->lcd_bottom), s->light_lcd ? 50 : 34), 0);
        lv_obj_set_user_data(sg, (void *)(uintptr_t)col);
    }
    ui.lit = 0;
}

static void set_level(int lit) {
    if (lit == ui.lit) return;
    const n8_skin_t *s = ui.look.skin;
    int lo = lit < ui.lit ? lit : ui.lit, hi = lit < ui.lit ? ui.lit : lit;
    for (int i = lo; i < hi && i < ui.m.seg_n; i++) {
        uint32_t col = (uint32_t)(uintptr_t)lv_obj_get_user_data(ui.seg[i]);
        bool on = i < lit;
        lv_color_t c = on ? lv_color_hex(col) : lv_color_mix(lv_color_hex(col), n8_rgb(s->lcd_bottom), s->light_lcd ? 50 : 34);
        if (ui.cfg.monochrome) c = on ? lv_color_black() : lv_color_hex(0xDDDDDD);
        lv_obj_set_style_bg_color(ui.seg[i], c, 0);
    }
    ui.lit = lit;
}

/* ------------------------------------------------------------------ DTMF */

static void style_dtmf_btn(void) {
    if (!ui.dtmf_btn) return;
    lv_color_t c = ui.cfg.monochrome ? lv_color_black() : ui.look.accent;
    lv_obj_set_style_border_color(ui.dtmf_btn, c, 0);
    lv_obj_set_style_border_opa(ui.dtmf_btn, ui.dtmf_on ? LV_OPA_COVER : 110, 0);
    lv_obj_set_style_bg_color(ui.dtmf_btn, c, 0);
    lv_obj_set_style_bg_opa(ui.dtmf_btn, ui.dtmf_on ? (ui.cfg.monochrome ? LV_OPA_COVER : 140) : 30, 0);
    lv_obj_set_style_text_color(lv_obj_get_child(ui.dtmf_btn, 0),
                                ui.dtmf_on && ui.cfg.monochrome ? lv_color_white() : ui.look.text, 0);
}

static void show_dtmf(void) {
    style_dtmf_btn();
    if (!ui.dtmf_pad) return;
    lv_obj_t *other = ui.ptt ? ui.ptt : ui.ptt_hint;
    if (ui.dtmf_on) {
        if (other) lv_obj_add_flag(other, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(ui.dtmf_pad, LV_OBJ_FLAG_HIDDEN);
    } else {
        if (other) lv_obj_remove_flag(other, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(ui.dtmf_pad, LV_OBJ_FLAG_HIDDEN);
    }
}

void n8_ui_set_dtmf(bool on) {
    ui.dtmf_on = on;
    show_dtmf();
}

static void dtmf_toggle_cb(lv_event_t *e) {
    (void)e;
    n8_ui_set_dtmf(!ui.dtmf_on);
}

static void dtmf_send(char k) {
    if (ui.cur.mode != N8_MODE_QRV) {
        n8_ui_toast("DTMF nur in Betriebsart QRV", true);
        return;
    }
    if (ui.cb.dtmf) ui.cb.dtmf(k);
}

static void dtmf_pad_cb(lv_event_t *e) {
    lv_obj_t *bm = lv_event_get_target(e);
    if (lv_event_get_code(e) == LV_EVENT_KEY) {
        /* Tastatur am Gerät: Ziffern, *, # und A–D direkt senden */
        uint32_t k = lv_event_get_key(e);
        if ((k >= '0' && k <= '9') || k == '*' || k == '#' || (k >= 'A' && k <= 'D') || (k >= 'a' && k <= 'd'))
            dtmf_send((char)(k >= 'a' ? k - 32 : k));
        return;
    }
    uint32_t id = lv_buttonmatrix_get_selected_button(bm);
    const char *t = lv_buttonmatrix_get_button_text(bm, id);
    if (t && t[0]) dtmf_send(t[0]);
}

static void build_dtmf_pad(lv_obj_t *parent) {
    static const char *map[] = {"1", "2", "3", "A", "\n", "4", "5", "6", "B", "\n",
                                "7", "8", "9", "C", "\n", "*", "0", "#", "D", ""};
    const metrics_t *m = &ui.m;
    lv_color_t acc = ui.cfg.monochrome ? lv_color_black() : ui.look.accent;
    lv_obj_t *bm = ui.dtmf_pad = lv_buttonmatrix_create(parent);
    lv_buttonmatrix_set_map(bm, map);
    lv_obj_add_flag(bm, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_size(bm, lv_pct(100), lv_pct(100));
    lv_obj_center(bm);
    lv_obj_set_style_bg_opa(bm, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(bm, 0, 0);
    lv_obj_set_style_pad_all(bm, m->big ? 6 : 3, 0);
    lv_obj_set_style_pad_gap(bm, m->big ? 6 : 3, 0);
    /* Tasten halb durchsichtig: das Oszilloskop bleibt dahinter sichtbar */
    lv_obj_set_style_radius(bm, m->big ? 10 : 6, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(bm, ui.cfg.monochrome ? lv_color_white() : n8_rgb(ui.look.skin->body_bottom), LV_PART_ITEMS);
    lv_obj_set_style_bg_opa(bm, ui.cfg.monochrome ? LV_OPA_COVER : 150, LV_PART_ITEMS);
    lv_obj_set_style_border_width(bm, 1, LV_PART_ITEMS);
    lv_obj_set_style_border_color(bm, acc, LV_PART_ITEMS);
    lv_obj_set_style_border_opa(bm, 150, LV_PART_ITEMS);
    lv_obj_set_style_shadow_width(bm, 0, LV_PART_ITEMS);
    lv_obj_set_style_text_font(bm, m->big ? &n8_sans_bold_20 : &n8_sans_bold_14, LV_PART_ITEMS);
    lv_obj_set_style_text_color(bm, ui.cfg.monochrome ? lv_color_black()
                                                    : n8_rgb(ui.look.skin->light_body ? 0xFF17202B : 0xFFFFFFFF),
                                LV_PART_ITEMS);
    lv_obj_set_style_bg_color(bm, lv_color_hex(N8_TX), LV_PART_ITEMS | LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(bm, LV_OPA_COVER, LV_PART_ITEMS | LV_STATE_PRESSED);
    lv_obj_set_style_outline_width(bm, 2, LV_PART_ITEMS | LV_STATE_FOCUS_KEY);
    lv_obj_set_style_outline_color(bm, acc, LV_PART_ITEMS | LV_STATE_FOCUS_KEY);
    lv_obj_add_event_cb(bm, dtmf_pad_cb, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(bm, dtmf_pad_cb, LV_EVENT_KEY, NULL);
    lv_group_add_obj(ui.group, bm);
}

/* Rechte bzw. untere Hälfte: Gehäuse wie das Funkgerät, oben die Betriebsart, darunter ein
 * Oszilloskop-Bildschirm mit der PTT-Taste in der Mitte. Gibt das Gehäuse zurück. */
static lv_obj_t *build_ptt_panel(lv_obj_t *page, bool chip_right) {
    const n8_skin_t *s = ui.look.skin;
    lv_obj_t *p = body_panel(page);
    lv_obj_set_flex_align(p, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t *top = row(p, 4);
    lv_obj_set_flex_align(top, chip_right ? LV_FLEX_ALIGN_END : LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    build_chip(top);
    /* Umschalter auf das DTMF-Tastenfeld */
    const metrics_t *m = &ui.m;
    lv_obj_t *db = ui.dtmf_btn = round_btn(top, m->big ? 30 : 24, "#", m->f_bold);
    lv_obj_set_style_radius(db, 10, 0);
    lv_obj_set_style_border_width(db, 1, 0);
    lv_obj_add_event_cb(db, dtmf_toggle_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *scr = box(p);
    lcd_style(scr);
    lv_obj_set_width(scr, lv_pct(100));
    lv_obj_set_flex_grow(scr, 1);
    lv_obj_set_style_clip_corner(scr, true, 0);

    n8_scope_style_t st;
    lv_color_t base = n8_rgb(s->lcd_bottom);
    st.grid = ui.cfg.monochrome ? lv_color_black() : (s->light_lcd ? n8_rgb(s->text) : ui.look.accent);
    st.idle = ui.cfg.monochrome ? lv_color_black() : alpha_on(ui.look.accent, base, 200);
    st.rx = ui.cfg.monochrome ? lv_color_black() : lv_color_hex(s->light_lcd ? 0x0B6FD6 : N8_RX);
    st.tx = ui.cfg.monochrome ? lv_color_black() : lv_color_hex(N8_TX);
    st.animate = !ui.cfg.monochrome;
    ui.scope = n8_scope_create(scr, &st);
    lv_obj_set_size(ui.scope, lv_pct(100), lv_pct(100));
    lv_obj_set_style_pad_all(ui.scope, 3, 0);
    return p;
}

/* PTT-Taste mittig auf den Oszilloskop-Bildschirm setzen, Größe nach der fertigen Fläche */
static void place_ptt(lv_obj_t *page, lv_obj_t *panel) {
    lv_obj_update_layout(page);
    lv_obj_t *scr = lv_obj_get_child(panel, 1);
    int sw = lv_obj_get_content_width(scr), sh = lv_obj_get_content_height(scr);
    /* links und rechts bleibt Platz, damit die Kurve neben der Taste zu sehen ist */
    int d = sw * 70 / 100;
    if (d > sh * 86 / 100) d = sh * 86 / 100;
    if (d > 180) d = 180;
    if (d < 44) d = 44;
    if (ui.cfg.ptt_key[0]) {
        /* PTT liegt auf einer Taste: keine Bildschirm-PTT, das Oszilloskop zeigt den Ton allein.
         * Unten ein Hinweis, welche Taste sendet. */
        lv_obj_t *h = ui.ptt_hint = box(scr);
        lv_obj_add_flag(h, LV_OBJ_FLAG_IGNORE_LAYOUT);
        lv_obj_set_size(h, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_align(h, LV_ALIGN_BOTTOM_MID, 0, -4);
        lv_obj_set_style_radius(h, 8, 0);
        lv_obj_set_style_pad_hor(h, 8, 0);
        lv_obj_set_style_pad_ver(h, 2, 0);
        lv_obj_set_style_bg_color(h, ui.cfg.monochrome ? lv_color_white() : lv_color_black(), 0);
        lv_obj_set_style_bg_opa(h, ui.cfg.monochrome ? LV_OPA_COVER : 120, 0);
        lv_obj_set_style_border_width(h, ui.cfg.monochrome ? 1 : 0, 0);
        lv_obj_set_flex_flow(h, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(h, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(h, 4, 0);
        if (sw >= 150) label(h, &n8_icons_14, ui.cfg.monochrome ? lv_color_black() : lv_color_white(), N8_ICON_KEYBOARD);
        char t[48];
        /* schmale Fläche: nur der Name der Taste */
        snprintf(t, sizeof t, sw < 150 ? "%s" : "PTT: %s", ui.cfg.ptt_key);
        lv_obj_t *tl = label(h, sw < 150 ? &n8_sans_bold_12 : ui.m.f_bold,
                             ui.cfg.monochrome ? lv_color_black() : lv_color_white(), t);
        (void)tl;
        lv_obj_set_style_pad_hor(h, sw < 150 ? 5 : 8, 0);
    } else {
        build_ptt(scr, d);
        lv_obj_add_flag(ui.ptt, LV_OBJ_FLAG_IGNORE_LAYOUT);
        lv_obj_center(ui.ptt);
    }
    build_dtmf_pad(scr);
    show_dtmf();
}

static void build_radio_page(lv_obj_t *page) {
    const metrics_t *m = &ui.m;
    int pw = lv_obj_get_width(page);
    bool show_ptt = !(ui.layout == N8_LAYOUT_STRIP && ui.cfg.has_ptt_key);
    ui.scope = NULL;

    if (ui.layout == N8_LAYOUT_PORTRAIT) {
        lv_obj_set_flex_flow(page, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_row(page, m->gap, 0);
        build_radio(page);
        lv_obj_set_width(ui.radio, lv_pct(100));
        lv_obj_set_height(ui.radio, LV_SIZE_CONTENT);
        lv_obj_t *p = build_ptt_panel(page, true);
        lv_obj_set_width(p, lv_pct(100));
        lv_obj_set_flex_grow(p, 1);
        place_ptt(page, p);
    } else {
        lv_obj_set_flex_flow(page, LV_FLEX_FLOW_ROW);
        lv_obj_set_style_pad_column(page, m->gap, 0);
        build_radio(page);
        int rw = show_ptt ? pw * (pw >= 400 ? 62 : 63) / 100 : pw;
        lv_obj_set_width(ui.radio, rw);
        lv_obj_set_height(ui.radio, lv_pct(100));
        /* Display füllt die Höhe, Inhalt gleichmäßig verteilt – beide Hälften gleich hoch */
        lv_obj_set_flex_grow(ui.lcd, 1);
        lv_obj_set_flex_align(ui.lcd, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        if (show_ptt) {
            lv_obj_t *p = build_ptt_panel(page, false);
            lv_obj_set_height(p, lv_pct(100));
            lv_obj_set_flex_grow(p, 1);
            place_ptt(page, p);
        } else {
            ui.chip = NULL;  /* PTT über die Taste am Gerät: Betriebsart über die Einstellungen */
        }
    }
}

/* ------------------------------------------------------------------ Chat */

static void chat_send_cb(lv_event_t *e) {
    (void)e;
    const char *t = lv_textarea_get_text(ui.chat_ta);
    if (!t || !*t) return;
    if (ui.cb.send_text) ui.cb.send_text(t);
    lv_textarea_set_text(ui.chat_ta, "");
}

static void build_chat_page(lv_obj_t *page) {
    const metrics_t *m = &ui.m;
    const n8_look_t *l = &ui.look;
    glass(page, m->radius);
    lv_obj_set_style_pad_all(page, m->big ? 8 : 5, 0);
    lv_obj_set_style_pad_row(page, m->gap, 0);
    lv_obj_set_flex_flow(page, LV_FLEX_FLOW_COLUMN);

    lv_obj_t *hd = row(page, 6);
    label(hd, &n8_icons_14, l->text_dim, N8_ICON_CHAT);
    label(hd, m->f_bold, l->text_dim, "CHAT");
    ui.chat_title = label(hd, m->f_bold, l->accent, "");

    lv_obj_t *list = ui.chat_list = box(page);
    scroller(list, LV_SCROLLBAR_MODE_ACTIVE);
    lv_obj_set_width(list, lv_pct(100));
    lv_obj_set_flex_grow(list, 1);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(list, m->gap, 0);
    ui.chat_count = 0;

    lv_obj_t *in = row(page, 6);
    lv_obj_t *ta = ui.chat_ta = lv_textarea_create(in);
    lv_textarea_set_one_line(ta, true);
    lv_textarea_set_placeholder_text(ta, "Nachricht an den Raum …");
    lv_obj_set_flex_grow(ta, 1);
    lv_obj_set_style_text_font(ta, m->f_body, 0);
    lv_obj_set_style_text_color(ta, l->text, 0);
    lv_obj_set_style_bg_color(ta, l->input, 0);
    lv_obj_set_style_bg_opa(ta, l->input_opa, 0);
    lv_obj_set_style_border_color(ta, l->glass_border, 0);
    lv_obj_set_style_border_opa(ta, l->glass_border_opa, 0);
    lv_obj_set_style_border_color(ta, l->accent, LV_STATE_FOCUSED);
    lv_obj_set_style_border_opa(ta, 140, LV_STATE_FOCUSED);
    lv_obj_set_style_radius(ta, 16, 0);
    lv_obj_set_style_pad_ver(ta, m->big ? 7 : 4, 0);
    lv_obj_set_style_pad_hor(ta, 10, 0);
    lv_obj_set_style_text_color(ta, l->text_faint, LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_add_event_cb(ta, chat_send_cb, LV_EVENT_READY, NULL);
    lv_group_add_obj(ui.group, ta);

    lv_obj_t *send = round_btn(in, m->big ? 34 : 28, N8_ICON_SEND, &n8_icons_14);
    lv_obj_set_style_bg_color(send, l->accent, 0);
    lv_obj_set_style_bg_opa(send, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(lv_obj_get_child(send, 0), lv_color_hex(0x0B1224), 0);
    lv_obj_add_event_cb(send, chat_send_cb, LV_EVENT_CLICKED, NULL);
}

typedef struct {
    char from[40], time[8], text[160];
    bool own, system;
} chat_line_t;
static chat_line_t s_chat[MAX_CHAT];
static int s_chat_n, s_chat_head;
static bool s_replay;

static void chat_add_obj(const char *from, const char *time, const char *text, bool own, bool system);

void n8_ui_chat_add(const char *from, const char *time, const char *text, bool own, bool system) {
    if (!s_replay) {
        chat_line_t *c = &s_chat[(s_chat_head + s_chat_n) % MAX_CHAT];
        if (s_chat_n == MAX_CHAT) s_chat_head = (s_chat_head + 1) % MAX_CHAT;
        else s_chat_n++;
        snprintf(c->from, sizeof c->from, "%s", from ? from : "");
        snprintf(c->time, sizeof c->time, "%s", time ? time : "");
        snprintf(c->text, sizeof c->text, "%s", text ? text : "");
        c->own = own;
        c->system = system;
    }
    chat_add_obj(from, time, text, own, system);
}

static void chat_replay(void) {
    s_replay = true;
    for (int i = 0; i < s_chat_n; i++) {
        chat_line_t *c = &s_chat[(s_chat_head + i) % MAX_CHAT];
        chat_add_obj(c->from, c->time, c->text, c->own, c->system);
    }
    s_replay = false;
}

static void chat_add_obj(const char *from, const char *time, const char *text, bool own, bool system) {
    if (!ui.chat_list) return;
    const metrics_t *m = &ui.m;
    const n8_look_t *l = &ui.look;
    if (ui.chat_count >= MAX_CHAT) {
        lv_obj_delete(lv_obj_get_child(ui.chat_list, 0));
        ui.chat_count--;
    }
    /* Zeile über die volle Breite, damit eigene Nachrichten rechts stehen */
    lv_obj_t *line = row(ui.chat_list, 0);
    if (own) lv_obj_set_flex_align(line, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_t *b = box(line);
    lv_obj_set_size(b, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_max_width(b, lv_pct(system ? 100 : 88), 0);
    glass(b, 12);
    lv_obj_set_style_pad_hor(b, 8, 0);
    lv_obj_set_style_pad_ver(b, 5, 0);
    lv_obj_set_style_pad_row(b, 2, 0);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_COLUMN);
    if (own) {
        lv_obj_set_style_bg_color(b, l->accent, 0);
        lv_obj_set_style_bg_opa(b, 46, 0);
    } else if (system) {
        lv_obj_set_style_border_color(b, l->accent, 0);
        lv_obj_set_style_border_opa(b, 102, 0);
        lv_obj_set_style_bg_color(b, l->accent, 0);
        lv_obj_set_style_bg_opa(b, 26, 0);
        lv_obj_set_width(b, lv_pct(100));
    }
    if (!system) {
        lv_obj_t *hd = row(b, 6);
        lv_obj_set_width(hd, LV_SIZE_CONTENT);
        label(hd, &n8_sans_bold_12, own ? l->text : l->accent, own ? "Ich" : from);
        label(hd, &n8_mono_12, l->text_dim, time ? time : "");
    }
    lv_obj_t *t = label(b, m->f_body, l->text, text);
    lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
    lv_obj_update_layout(ui.chat_list);
    int maxw = lv_obj_get_width(ui.chat_list) * (system ? 100 : 88) / 100 - 18;
    if (lv_obj_get_width(t) > maxw) lv_obj_set_width(t, maxw);
    if (system) {
        lv_obj_set_width(t, lv_pct(100));
        lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
    }
    ui.chat_count++;
    lv_obj_scroll_to_view(line, LV_ANIM_OFF);
}

/* ------------------------------------------------------------------ Stationen */

static void build_stations_page(lv_obj_t *page) {
    const metrics_t *m = &ui.m;
    const n8_look_t *l = &ui.look;
    glass(page, m->radius);
    lv_obj_set_style_pad_all(page, m->big ? 8 : 5, 0);
    lv_obj_set_style_pad_row(page, m->gap, 0);
    lv_obj_set_flex_flow(page, LV_FLEX_FLOW_COLUMN);
    lv_obj_t *hd = row(page, 6);
    label(hd, &n8_icons_14, l->text_dim, N8_ICON_USERS);
    label(hd, m->f_bold, l->text_dim, "STATIONEN");
    ui.st_title = label(hd, m->f_bold, l->accent, "");
    lv_obj_t *list = ui.st_list = box(page);
    scroller(list, LV_SCROLLBAR_MODE_ACTIVE);
    lv_obj_set_width(list, lv_pct(100));
    lv_obj_set_flex_grow(list, 1);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(list, 4, 0);
}

static n8_station_t s_stations[N8_MAX_STATIONS];
static int s_station_count;

void n8_ui_set_stations(const n8_station_t *list, int count) {
    if (count > N8_MAX_STATIONS) count = N8_MAX_STATIONS;
    if (list != s_stations) memcpy(s_stations, list, sizeof(n8_station_t) * count);
    s_station_count = count;
    if (!ui.st_list) return;
    const metrics_t *m = &ui.m;
    const n8_look_t *l = &ui.look;
    /* Fokus (Trackball/Drehknopf) über den Neuaufbau retten */
    int focus_idx = -1;
    lv_obj_t *fo = ui.group ? lv_group_get_focused(ui.group) : NULL;
    if (fo && lv_obj_get_parent(fo) == ui.st_list) focus_idx = (int)lv_obj_get_index(fo);
    lv_obj_clean(ui.st_list);
    char b[64];
    snprintf(b, sizeof b, "%d", count);
    set_text(ui.st_title, b);
    int av = m->big ? 32 : 26;
    for (int i = 0; i < count; i++) {
        const n8_station_t *s = &list[i];
        lv_obj_t *r = row(ui.st_list, 8);
        glass(r, 10);
        /* Mit Trackball/Drehknopf durch die Liste gehen; der Fokus scrollt die Zeile ins Bild */
        focus_style(r);
        lv_obj_set_style_outline_pad(r, -2, LV_STATE_FOCUS_KEY);
        lv_group_add_obj(ui.group, r);
        if (i == focus_idx || (focus_idx >= count && i == count - 1)) lv_group_focus_obj(r);
        lv_obj_set_style_pad_all(r, m->big ? 6 : 4, 0);
        if (s->talking) {
            lv_obj_set_style_border_color(r, lv_color_hex(N8_RX), 0);
            lv_obj_set_style_border_opa(r, 160, 0);
        }
        lv_obj_t *a = box(r);
        lv_obj_set_size(a, av, av);
        lv_obj_set_style_radius(a, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(a, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(a, lv_color_hex(0x5AB0FF), 0);
        lv_obj_set_style_bg_grad_color(a, lv_color_hex(0x1F5FD6), 0);
        lv_obj_set_style_bg_grad_dir(a, LV_GRAD_DIR_VER, 0);
        char ini[3] = {s->callsign[0], s->callsign[1] ? s->callsign[1] : 0, 0};
        lv_obj_center(label(a, &n8_sans_bold_12, lv_color_white(), ini));
        lv_obj_t *col = box(r);
        lv_obj_set_flex_grow(col, 1);
        lv_obj_set_height(col, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
        label(col, m->f_mono_s, l->text, s->callsign);
        snprintf(b, sizeof b, "%s%s%s", s->name, (s->name[0] && s->city[0]) ? " · " : "", s->city);
        lv_obj_t *sub = label(col, &n8_sans_12, l->text_dim, b);
        lv_label_set_long_mode(sub, LV_LABEL_LONG_DOT);
        lv_obj_set_width(sub, lv_pct(100));
        const char *icon = s->talking ? N8_ICON_SPEAKER : (s->muted ? N8_ICON_MUTE : N8_ICON_CIRCLE);
        uint32_t ic = s->talking ? N8_RX : (s->muted ? N8_RED : (s->away ? N8_AMBER : N8_GREEN));
        label(r, &n8_icons_14, lv_color_hex(ic), icon);
    }
}

/* ------------------------------------------------------------------ Einstellungen */

static void rebuild(void);

static void settings_apply(intptr_t which, int v);
static void rebuild_async(void *p) {
    (void)p;
    rebuild();
    show_page(N8_PAGE_SETTINGS);
}

/* Wert neben dem Regler, z. B. „80 %“ oder „+30 dB“, und die Erklärung darunter */
static void slider_text(intptr_t which, int v) {
    char val[32], det[96];
    det[0] = 0;
    if (which == 5 && ui.cb.mic_gain_text) {
        ui.cb.mic_gain_text((uint8_t)v, val, sizeof val, det, sizeof det);
    } else {
        snprintf(val, sizeof val, "%d %%", v);
    }
    if (which >= 0 && which < 8) {
        set_text(ui.val_lbl[which], val);
        if (det[0]) set_text(ui.val_help[which], det);
    }
}

static void settings_cb(lv_event_t *e) {
    lv_obj_t *t = lv_event_get_target(e);
    intptr_t which = (intptr_t)lv_event_get_user_data(e);
    int v = lv_obj_check_type(t, &lv_slider_class) ? lv_slider_get_value(t) : (int)lv_dropdown_get_selected(t);
    settings_apply(which, v);
}

static void settings_apply(intptr_t which, int v) {
    switch (which) {
        case 0: ui.cfg.preset = v; break;
        case 1: ui.cfg.skin = v; break;
        case 2: ui.cfg.chat_mode = (n8_chat_mode_t)v; break;
        case 3: ui.cfg.brightness = (uint8_t)v; break;
        case 4: ui.cfg.volume = (uint8_t)v; break;
        case 5: ui.cfg.mic_gain = (uint8_t)v; break;
        case 6: ui.cfg.auto_update = v == 0; break;
        case 8:
            if (((v ^ ui.cfg.rotation) & 1) != 0) {
                uint16_t t = ui.cfg.width;
                ui.cfg.width = ui.cfg.height;
                ui.cfg.height = t;
            }
            ui.cfg.rotation = (uint8_t)(v & 3);
            break;
        case 7:
            ui.cfg.ptt_mode_toggle = v == 1;
            ui.cfg.ptt_toggle = ui.cfg.ptt_toggle_forced || ui.cfg.ptt_mode_toggle;
            break;
    }
    if (which >= 3 && which <= 5) slider_text(which, v);
    if (ui.cb.settings_changed) ui.cb.settings_changed(&ui.cfg);
    if (which < 3 || which == 7 || which == 8) {
        /* Farben, Funkgerät, Chat und PTT-Anzeige wirken auf alle Seiten: neu aufbauen – erst nach dem
         * Ereignis, weil dabei auch das gerade bediente Element gelöscht wird */
        lv_async_call(rebuild_async, NULL);
    }
}

/* Regler wie N8Slider im N8-Client: Name links, Wert rechts in Akzentfarbe, Regler darunter über die
 * ganze Breite, optional eine Erklärung */
static lv_obj_t *slider(lv_obj_t *parent, const char *name, int min, int value, intptr_t which, const char *help) {
    const metrics_t *m = &ui.m;
    const n8_look_t *l = &ui.look;
    lv_obj_t *col = box(parent);
    lv_obj_set_width(col, lv_pct(100));
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(col, m->big ? 6 : 4, 0);
    lv_obj_t *hd = row(col, 6);
    lv_obj_t *n = label(hd, m->f_bold, l->text, name);
    lv_obj_set_flex_grow(n, 1);
    ui.val_lbl[which] = label(hd, m->f_mono_s, l->accent, "");
    lv_obj_t *s = lv_slider_create(col);
    lv_slider_set_range(s, min, 100);
    lv_slider_set_value(s, value, LV_ANIM_OFF);
    lv_obj_set_width(s, lv_pct(100));
    lv_obj_set_height(s, 6);
    lv_obj_set_style_margin_hor(s, 6, 0);
    lv_obj_set_style_bg_color(s, l->glass_border, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s, 80, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s, l->accent, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(s, lv_color_white(), LV_PART_KNOB);
    lv_obj_set_style_pad_all(s, 4, LV_PART_KNOB);
    lv_obj_set_ext_click_area(s, 8);
    focus_style(s);
    lv_obj_add_event_cb(s, settings_cb, LV_EVENT_VALUE_CHANGED, (void *)which);
    lv_group_add_obj(ui.group, s);
    ui.val_help[which] = NULL;
    if (help) {
        lv_obj_t *h = label(col, &n8_sans_12, l->text_dim, help);
        lv_label_set_long_mode(h, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(h, lv_pct(100));
        ui.val_help[which] = h;
    }
    slider_text(which, value);
    return s;
}

/* Umschalter mit zwei oder drei Feldern (wie „Halten zum Senden | Umschalten“ im N8-Client) */
static void seg_cb(lv_event_t *e) {
    lv_obj_t *b = lv_event_get_target(e);
    intptr_t d = (intptr_t)lv_event_get_user_data(e);
    lv_obj_t *bar = lv_obj_get_parent(b);
    for (uint32_t i = 0; i < lv_obj_get_child_count(bar); i++) {
        lv_obj_t *c = lv_obj_get_child(bar, (int32_t)i);
        if (c == b) lv_obj_add_state(c, LV_STATE_CHECKED);
        else lv_obj_remove_state(c, LV_STATE_CHECKED);
    }
    settings_apply(d / 16, (int)(d % 16));
}

static lv_obj_t *segmented(lv_obj_t *parent, const char *const *opts, int n, int sel, intptr_t which) {
    const metrics_t *m = &ui.m;
    const n8_look_t *l = &ui.look;
    lv_obj_t *bar = row(parent, 2);
    lv_obj_set_style_pad_all(bar, 3, 0);
    lv_obj_set_style_radius(bar, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(bar, l->input, 0);
    lv_obj_set_style_bg_opa(bar, l->input_opa, 0);
    lv_obj_set_style_border_color(bar, l->glass_border, 0);
    lv_obj_set_style_border_opa(bar, l->glass_border_opa, 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    for (int i = 0; i < n; i++) {
        lv_obj_t *b = lv_button_create(bar);
        lv_obj_remove_style_all(b);
        lv_obj_set_flex_grow(b, 1);
        lv_obj_set_height(b, m->big ? 30 : 24);
        lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(b, l->accent, LV_STATE_CHECKED);
        lv_obj_set_style_bg_opa(b, 60, LV_STATE_CHECKED);
        lv_obj_set_style_border_color(b, l->accent, LV_STATE_CHECKED);
        lv_obj_set_style_border_opa(b, 150, LV_STATE_CHECKED);
        lv_obj_set_style_border_width(b, 1, LV_STATE_CHECKED);
        lv_obj_set_style_bg_opa(b, 40, LV_STATE_PRESSED);
        lv_obj_set_style_bg_color(b, l->accent, LV_STATE_PRESSED);
        focus_style(b);
        lv_obj_t *t = label(b, m->f_bold, l->text, opts[i]);
        lv_obj_center(t);
        if (i == sel) lv_obj_add_state(b, LV_STATE_CHECKED);
        lv_obj_add_event_cb(b, seg_cb, LV_EVENT_CLICKED, (void *)(which * 16 + i));
        lv_group_add_obj(ui.group, b);
    }
    return bar;
}

static lv_obj_t *setting_row(lv_obj_t *page, const char *icon, const char *name) {
    const metrics_t *m = &ui.m;
    const n8_look_t *l = &ui.look;
    lv_obj_t *r = row(page, 8);
    lv_obj_set_style_pad_ver(r, 2, 0);
    lv_obj_t *ic = label(r, &n8_icons_14, l->accent, icon);
    lv_obj_set_width(ic, 18);
    lv_obj_t *n = label(r, m->f_bold, l->text, name);
    lv_obj_set_flex_grow(n, 1);
    return r;
}

static lv_obj_t *dropdown(lv_obj_t *parent, const char *opts, int sel, intptr_t which) {
    const metrics_t *m = &ui.m;
    const n8_look_t *l = &ui.look;
    lv_obj_t *d = lv_dropdown_create(parent);
    lv_dropdown_set_options(d, opts);
    lv_dropdown_set_selected(d, sel);
    lv_obj_set_width(d, m->big ? 170 : (ui.cfg.width < 300 ? 112 : 130));
    lv_obj_set_style_text_font(d, m->f_body, 0);
    lv_obj_set_style_text_color(d, l->text, 0);
    lv_obj_set_style_bg_color(d, l->input, 0);
    lv_obj_set_style_bg_opa(d, l->input_opa, 0);
    lv_obj_set_style_border_color(d, l->glass_border, 0);
    lv_obj_set_style_border_opa(d, l->glass_border_opa, 0);
    lv_obj_set_style_radius(d, 10, 0);
    lv_obj_set_style_pad_ver(d, m->big ? 6 : 3, 0);
    lv_obj_set_style_pad_hor(d, 8, 0);
    lv_dropdown_set_symbol(d, N8_ICON_CARET_DOWN);
    lv_obj_set_style_text_font(d, &n8_icons_14, LV_PART_INDICATOR);
    lv_obj_t *list = lv_dropdown_get_list(d);
    lv_obj_set_style_bg_color(list, l->popup, 0);
    lv_obj_set_style_text_color(list, l->text, 0);
    lv_obj_set_style_text_font(list, m->f_body, 0);
    lv_obj_set_style_border_color(list, l->glass_border, 0);
    lv_obj_set_style_bg_color(list, l->accent, LV_PART_SELECTED | LV_STATE_CHECKED);
    lv_obj_add_event_cb(d, settings_cb, LV_EVENT_VALUE_CHANGED, (void *)which);
    lv_group_add_obj(ui.group, d);
    return d;
}

/* ---- Bildschirmtastatur (nur ohne Hardware-Tastatur) ----
 * Mit Touch erscheint sie beim Antippen eines Feldes. Mit Drehknopf (T-Embed) erscheint sie, wenn man auf
 * einem Feld drückt; dann wählt Drehen die Taste und Drücken tippt sie, der Haken beendet. */

static lv_obj_t *kb_page;
static int kb_page_h;
static lv_obj_t *kb_enc_ta;  /* Feld, das gerade per Drehknopf beschrieben wird */

static void kb_hide(void) {
    if (ui.kb) lv_obj_add_flag(ui.kb, LV_OBJ_FLAG_HIDDEN);
    if (kb_page) {
        lv_obj_set_height(kb_page, kb_page_h);
        kb_page = NULL;
    }
}

static void kb_event(lv_event_t *e) {
    lv_event_code_t c = lv_event_get_code(e);
    if (c != LV_EVENT_READY && c != LV_EVENT_CANCEL) return;
    kb_hide();
    if (kb_enc_ta) {  /* Fokus zurück aufs Feld */
        lv_obj_t *ta = kb_enc_ta;
        kb_enc_ta = NULL;
        lv_group_remove_obj(ui.kb);
        lv_group_focus_obj(ta);
        lv_group_set_editing(ui.group, false);
    }
}

static void ta_focus_cb(lv_event_t *e) {
    lv_obj_t *ta = lv_event_get_target(e);
    lv_event_code_t c = lv_event_get_code(e);
    bool encoder = !ui.cfg.has_touch;
    if (c == LV_EVENT_DEFOCUSED) {
        if (!kb_enc_ta) kb_hide();  /* beim Drehknopf wandert der Fokus absichtlich auf die Tastatur */
        return;
    }
    if (ui.cfg.has_keyboard) return;
    /* Drehknopf: erst wenn man auf dem Feld drückt (LVGL schaltet dann in den Bearbeiten-Modus) */
    if (encoder && (kb_enc_ta || !lv_group_get_editing(ui.group))) return;
    if (!ui.kb) {
        ui.kb = lv_keyboard_create(lv_layer_top());
        int pct = ui.layout == N8_LAYOUT_PORTRAIT ? 40 : (ui.layout == N8_LAYOUT_STRIP ? 62 : 50);
        lv_obj_set_size(ui.kb, ui.cfg.width, ui.cfg.height * pct / 100);
        lv_obj_align(ui.kb, LV_ALIGN_BOTTOM_MID, 0, 0);
        /* Montserrat enthält die Symbole der Tastatur (Umschalten, Löschen, …) */
        lv_obj_set_style_text_font(ui.kb, &lv_font_montserrat_14, LV_PART_ITEMS);
        lv_obj_set_style_bg_color(ui.kb, ui.look.popup, 0);
        lv_obj_set_style_bg_opa(ui.kb, LV_OPA_COVER, 0);
        lv_obj_add_event_cb(ui.kb, kb_event, LV_EVENT_ALL, NULL);
    }
    lv_keyboard_set_textarea(ui.kb, ta);
    lv_obj_remove_flag(ui.kb, LV_OBJ_FLAG_HIDDEN);
    /* Seite oberhalb der Tastatur verkleinern, damit das Feld sichtbar bleibt */
    lv_obj_update_layout(ui.kb);
    lv_obj_t *page = ui.pages[ui.page];
    if (page && !kb_page) {
        kb_page = page;
        kb_page_h = lv_obj_get_height(page);
        int avail = ui.cfg.height - lv_obj_get_height(ui.kb) - lv_obj_get_y(page) - 2;
        if (avail > 20 && avail < kb_page_h) lv_obj_set_height(page, avail);
    }
    lv_obj_update_layout(page);
    lv_obj_scroll_to_view_recursive(ta, LV_ANIM_OFF);
    if (encoder) {
        kb_enc_ta = ta;
        lv_group_add_obj(ui.group, ui.kb);
        lv_group_focus_obj(ui.kb);
        lv_group_set_editing(ui.group, true);
    }
}

static lv_obj_t *textfield(lv_obj_t *parent, const char *placeholder, bool password, bool one_line) {
    const metrics_t *m = &ui.m;
    const n8_look_t *l = &ui.look;
    lv_obj_t *ta = lv_textarea_create(parent);
    lv_textarea_set_one_line(ta, one_line);
    lv_textarea_set_password_mode(ta, password);
    lv_textarea_set_placeholder_text(ta, placeholder);
    lv_obj_set_style_text_font(ta, m->f_body, 0);
    lv_obj_set_style_text_color(ta, l->text, 0);
    lv_obj_set_style_bg_color(ta, l->input, 0);
    lv_obj_set_style_bg_opa(ta, l->input_opa, 0);
    lv_obj_set_style_border_color(ta, l->glass_border, 0);
    lv_obj_set_style_border_opa(ta, l->glass_border_opa, 0);
    lv_obj_set_style_border_color(ta, l->accent, LV_STATE_FOCUSED);
    lv_obj_set_style_border_opa(ta, 140, LV_STATE_FOCUSED);
    lv_obj_set_style_radius(ta, 10, 0);
    lv_obj_set_style_pad_ver(ta, m->big ? 6 : 3, 0);
    lv_obj_set_style_pad_hor(ta, 8, 0);
    lv_obj_set_style_text_color(ta, l->text_faint, LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_add_event_cb(ta, ta_focus_cb, LV_EVENT_FOCUSED, NULL);
    lv_obj_add_event_cb(ta, ta_focus_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(ta, ta_focus_cb, LV_EVENT_DEFOCUSED, NULL);
    lv_group_add_obj(ui.group, ta);
    return ta;
}

/* Kontofelder: Zeiger in ui.acc, Größe */
typedef struct {
    const char *label, *placeholder;
    size_t off, size;
    bool password, number;
} field_t;

#define F(name, ph, member, pw) {name, ph, offsetof(n8_account_t, member), sizeof(((n8_account_t *)0)->member), pw, false}
static const field_t wifi_fields[] = {
    F("WLAN-Name (SSID)", "Mein WLAN", wifi_ssid, false),
    F("WLAN-Passwort", "", wifi_pass, true),
};
static const field_t frn_fields[] = {
    F("Server", "frn.example.org", server, false),
    {"Port", "10024", 0, 0, false, true},
    F("E-Mail", "name@example.org", email, false),
    F("FRN-Passwort", "", password, true),
    F("Rufzeichen", "DO1ABC", callsign, false),
    F("Name", "Vorname", name, false),
    F("Ort", "Minden - JO42", city, false),
    F("Land", "Germany", country, false),
    F("Band / Beschreibung", "PC Only", band, false),
    F("Raum", "Test", room, false),
};
#undef F

static void field_cb(lv_event_t *e) {
    lv_obj_t *ta = lv_event_get_target(e);
    const field_t *f = (const field_t *)lv_event_get_user_data(e);
    const char *t = lv_textarea_get_text(ta);
    if (f->number) {
        ui.acc.port = (uint16_t)atoi(t);
        return;
    }
    char *dst = (char *)&ui.acc + f->off;
    snprintf(dst, f->size, "%s", t);
}

static void form(lv_obj_t *page, const field_t *fields, int n) {
    const metrics_t *m = &ui.m;
    const n8_look_t *l = &ui.look;
    bool two = ui.cfg.width >= 400;  /* breite Displays: Beschriftung links, Feld rechts */
    for (int i = 0; i < n; i++) {
        const field_t *f = &fields[i];
        lv_obj_t *r = box(page);
        lv_obj_set_width(r, lv_pct(100));
        lv_obj_set_flex_flow(r, two ? LV_FLEX_FLOW_ROW : LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, two ? LV_FLEX_ALIGN_CENTER : LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        lv_obj_set_style_pad_row(r, 2, 0);
        lv_obj_set_style_pad_column(r, 8, 0);
        lv_obj_t *lb = label(r, &n8_sans_12, l->text_dim, f->label);
        if (two) lv_obj_set_width(lb, 150);
        lv_obj_t *ta = textfield(r, f->placeholder, f->password, true);
        if (two) lv_obj_set_flex_grow(ta, 1);
        else lv_obj_set_width(ta, lv_pct(100));
        if (f->number) {
            char b[8];
            snprintf(b, sizeof b, "%u", ui.acc.port ? ui.acc.port : 10024);
            lv_textarea_set_text(ta, b);
            lv_textarea_set_accepted_chars(ta, "0123456789");
        } else {
            lv_textarea_set_text(ta, (const char *)&ui.acc + f->off);
        }
        lv_obj_add_event_cb(ta, field_cb, LV_EVENT_VALUE_CHANGED, (void *)f);
        if (f == &wifi_fields[0]) ui.ssid_ta = ta;
        (void)m;
    }
}

static lv_obj_t *button(lv_obj_t *parent, const char *icon, const char *text, bool primary) {
    const metrics_t *m = &ui.m;
    const n8_look_t *l = &ui.look;
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, LV_SIZE_CONTENT, m->big ? 34 : 28);
    lv_obj_set_style_radius(b, 14, 0);
    lv_obj_set_style_pad_hor(b, 12, 0);
    lv_obj_set_style_bg_color(b, l->accent, 0);
    lv_obj_set_style_bg_opa(b, primary ? LV_OPA_COVER : 40, 0);
    lv_obj_set_style_bg_opa(b, primary ? 200 : 90, LV_STATE_PRESSED);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, l->accent, 0);
    lv_obj_set_style_border_opa(b, 120, 0);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(b, 6, 0);
    focus_style(b);
    lv_color_t fg = primary ? lv_color_hex(0x0B1224) : l->accent;
    if (icon) label(b, &n8_icons_14, fg, icon);
    label(b, m->f_bold, fg, text);
    lv_group_add_obj(ui.group, b);
    return b;
}

static void save_cb(lv_event_t *e) {
    (void)e;
    kb_hide();
    if (!ui.acc.port) ui.acc.port = 10024;
    if (ui.cb.account_changed) ui.cb.account_changed(&ui.acc);
    n8_ui_toast("Gespeichert – verbinde …", false);
}

static void scan_cb(lv_event_t *e) {
    (void)e;
    if (ui.cb.wifi_scan) ui.cb.wifi_scan();
    if (ui.net_info) lv_label_set_text(ui.net_info, "Suche WLANs …");
}

static void wifi_pick_cb(lv_event_t *e) {
    lv_obj_t *dd = lv_event_get_target(e);
    int i = (int)lv_dropdown_get_selected(dd);
    if (i < 0 || i >= ui.wifi_count) return;
    snprintf(ui.acc.wifi_ssid, sizeof ui.acc.wifi_ssid, "%s", ui.wifi_list[i]);
    if (ui.ssid_ta) lv_textarea_set_text(ui.ssid_ta, ui.acc.wifi_ssid);
}

static void audio_test_cb(lv_event_t *e) {
    (void)e;
    if (ui.cb.audio_test) ui.cb.audio_test();
    else n8_ui_toast("Ton-Test gibt es nur am Gerät", false);
}

static void update_cb(lv_event_t *e) {
    (void)e;
    if (ui.cb.update_check) ui.cb.update_check();
    else n8_ui_toast("Update gibt es nur am Gerät", false);
}

static void fill_settings(lv_obj_t *page);
static void refresh_notes(void);

/* Reihe von Knöpfen, die auf schmalen Displays umbricht */
static lv_obj_t *button_row(lv_obj_t *page) {
    lv_obj_t *r = row(page, 6);
    lv_obj_set_width(r, lv_pct(100));
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_row(r, 6, 0);
    return r;
}

static void frn_conn_cb(lv_event_t *e) {
    bool on = lv_event_get_user_data(e) != NULL;
    if (ui.cb.frn_connect) ui.cb.frn_connect(on);
    else n8_ui_toast(on ? "Verbinden gibt es nur am Gerät" : "Trennen gibt es nur am Gerät", false);
}

static void sd_cb(lv_event_t *e) {
    int a = (int)(intptr_t)lv_event_get_user_data(e);
    if (a == N8_SD_FORMAT) {
        /* Sicherheitsabfrage: erst das zweite Antippen innerhalb von 5 s formatiert */
        if (!ui.sd_fmt_armed || lv_tick_elaps(ui.sd_fmt_armed) > 5000) {
            ui.sd_fmt_armed = lv_tick_get() | 1;
            if (ui.sd_fmt_btn) set_text(lv_obj_get_child(ui.sd_fmt_btn, -1), "Wirklich löschen?");
            n8_ui_toast("Formatieren löscht alles auf der Karte – zum Bestätigen noch einmal antippen", true);
            return;
        }
        ui.sd_fmt_armed = 0;
        if (ui.sd_fmt_btn) set_text(lv_obj_get_child(ui.sd_fmt_btn, -1), "Formatieren");
    }
    if (ui.cb.sd_action) ui.cb.sd_action((n8_sd_action_t)a);
    else n8_ui_toast("SD-Karte gibt es nur am Gerät", false);
}

void n8_ui_set_sd_info(const char *text) {
    snprintf(ui.sd_text, sizeof ui.sd_text, "%s", text ? text : "");
    if (ui.sd_info) lv_label_set_text(ui.sd_info, ui.sd_text);
    refresh_notes();
}

static void ptt_learn_cb(lv_event_t *e) {
    (void)e;
    if (ui.cb.ptt_learn) ui.cb.ptt_learn();
    else n8_ui_toast("Tasten anlernen gibt es nur am Gerät", false);
}

static void ptt_clear_cb(lv_event_t *e) {
    (void)e;
    if (ui.cb.ptt_clear) ui.cb.ptt_clear();
}

void n8_ui_set_ptt_key(const char *name, bool forced) {
    snprintf(ui.cfg.ptt_key, sizeof ui.cfg.ptt_key, "%s", name ? name : "");
    ui.cfg.ptt_toggle_forced = forced;
    ui.cfg.ptt_toggle = forced || ui.cfg.ptt_mode_toggle;
    if (!ui.pages[N8_PAGE_SETTINGS]) return;
    n8_page_t p = ui.page;
    rebuild();
    show_page(p);
}

bool n8_ui_typing(void) {
    lv_obj_t *f = ui.group ? lv_group_get_focused(ui.group) : NULL;
    return f && lv_obj_check_type(f, &lv_textarea_class);
}

/* ---- Aufbau wie die Einstellungen des N8-Client auf dem Smartphone ----
 * Übersicht: Suchfeld, Gruppe FUNKBETRIEB und SYSTEM als Karten mit farbigen Symbolkacheln, Name, Hinweis
 * und Pfeil. Seite: Kopf mit Zurück, Kachel, Hinweis und Titel; darunter aufklappbare Abschnitte. */

/* Farbige Symbolkachel (_IconTile im N8-Client): Verlauf α 0,32 → 0,14, Rand α 0,55 */
static lv_obj_t *icon_tile(lv_obj_t *parent, const char *icon, uint32_t rgb, int size) {
    lv_color_t c = lv_color_hex(rgb);
    lv_obj_t *t = box(parent);
    lv_obj_set_size(t, size, size);
    lv_obj_set_style_radius(t, size * 3 / 10, 0);
    lv_obj_set_style_border_width(t, 1, 0);
    if (ui.cfg.monochrome) {
        lv_obj_set_style_border_color(t, lv_color_black(), 0);
        c = lv_color_black();
    } else {
        lv_obj_set_style_bg_color(t, c, 0);
        lv_obj_set_style_bg_grad_color(t, c, 0);
        lv_obj_set_style_bg_grad_dir(t, LV_GRAD_DIR_VER, 0);
        lv_obj_set_style_bg_main_opa(t, 82, 0);
        lv_obj_set_style_bg_grad_opa(t, 36, 0);
        lv_obj_set_style_bg_opa(t, LV_OPA_COVER, 0);
        lv_obj_set_style_border_color(t, c, 0);
        lv_obj_set_style_border_opa(t, 140, 0);
        c = lv_color_mix(lv_color_white(), c, 70);
    }
    lv_obj_t *i = label(t, size >= 30 ? &n8_icons_18 : &n8_icons_14, c, icon);
    lv_obj_center(i);
    return t;
}

/* Gruppenfarben wie settingsTree im N8-Client */
#define C_USER   0x3D9BFF
#define C_NET    0x40C8E0
#define C_AUDIO  0x30D158
#define C_PTT    0xFF2DD1
#define C_LOOK   0xBF5AF2
#define C_SYSTEM 0xFF9F0A

typedef void (*set_fn_t)(lv_obj_t *page);
static void pg_account(lv_obj_t *page);
static void pg_net(lv_obj_t *page);
static void pg_audio(lv_obj_t *page);
static void pg_ptt(lv_obj_t *page);
static void pg_look(lv_obj_t *page);
static void pg_update(lv_obj_t *page);
static void pg_data(lv_obj_t *page);
static void pg_hardware(lv_obj_t *page);
static void pg_about(lv_obj_t *page);

static const struct {
    const char *title, *note, *icon, *keys;
    uint32_t color;
    int group;  /* 0 = Funkbetrieb, 1 = System */
    set_fn_t fn;
} set_pages[N8_SET_COUNT] = {
    {"Konto & Server", "FRN-Konto, Server, Verbinden", N8_ICON_USER, "rufzeichen passwort e-mail raum frn", C_USER, 0, pg_account},
    {"Netz & WLAN", "WLAN, Verbindung, Signal", N8_ICON_WIFI, "wlan wifi ssid internet", C_NET, 0, pg_net},
    {"Audio", "Lautstärke, Mikrofon, Test", N8_ICON_SPEAKER, "ton lautsprecher mikrofon test verstärkung", C_AUDIO, 0, pg_audio},
    {"PTT & Tasten", "Sendetaste, Halten oder Umschalten", N8_ICON_KEYBOARD, "sendetaste taste umschalten halten", C_PTT, 0, pg_ptt},
    {"Darstellung", "Stilvorlagen, Funk-Ansicht, Chat, Display", N8_ICON_PALETTE, "farbe design farbprofil funkgerät chat helligkeit display drehen ausrichtung hochkant quer", C_LOOK, 0, pg_look},
    {"Update & Version", "Version, automatische Updates", N8_ICON_ROTATE, "update version firmware", C_SYSTEM, 1, pg_update},
    {"Daten & SD-Karte", "Sichern, Wiederherstellen, Datenbank", N8_ICON_SDCARD, "sd karte sichern backup datenbank formatieren", C_SYSTEM, 1, pg_data},
    {"Hardware", "Gerät, Prozessor, Speicher, Mikrofon", N8_ICON_CHIP, "hardware chip speicher psram akku mac", C_SYSTEM, 1, pg_hardware},
    {"Über", "Version, Lizenzen, Impressum, Datenschutz", N8_ICON_INFO, "über lizenz projekt impressum datenschutz", C_SYSTEM, 1, pg_about},
};

/* Hinweis unter dem Namen in der Übersicht – wie im N8-Client teils mit dem aktuellen Stand */
static void page_note(int i, char *b, size_t n) {
    switch (i) {
        case N8_SET_ACCOUNT:
            if (ui.acc.callsign[0]) {
                snprintf(b, n, "%s%s%s", ui.acc.callsign, ui.acc.name[0] ? " · " : "", ui.acc.name);
                return;
            }
            break;
        case N8_SET_NET:
            if (ui.acc.wifi_ssid[0]) {
                snprintf(b, n, "%s · %s", ui.acc.wifi_ssid, ui.cur.wifi ? "verbunden" : "nicht verbunden");
                return;
            }
            break;
        case N8_SET_AUDIO: {
            char mic[32], det[8];
            if (ui.cb.mic_gain_text) ui.cb.mic_gain_text(ui.cfg.mic_gain, mic, sizeof mic, det, sizeof det);
            else snprintf(mic, sizeof mic, "%u %%", ui.cfg.mic_gain);
            snprintf(b, n, "Lautstärke %u %% · Mikrofon %s · Test", ui.cfg.volume, mic);
            return;
        }
        case N8_SET_PTT:
            if (ui.cfg.ptt_key[0]) {
                snprintf(b, n, "%s · %s", ui.cfg.ptt_key, ui.cfg.ptt_toggle ? "Umschalten" : "Halten");
                return;
            }
            snprintf(b, n, "PTT auf dem Display · Taste anlernen");
            return;
        case N8_SET_LOOK:
            snprintf(b, n, "%s · %s", n8_presets[ui.cfg.preset].name, n8_skins[ui.cfg.skin].name);
            return;
        case N8_SET_UPDATE:
            snprintf(b, n, "Version %s · automatisch %s", ui.cfg.version ? ui.cfg.version : "?",
                     ui.cfg.auto_update ? "an" : "aus");
            return;
        case N8_SET_DATA:
            if (ui.sd_text[0]) {
                const char *nl = strchr(ui.sd_text, '\n');
                size_t k = nl ? (size_t)(nl - ui.sd_text) : strlen(ui.sd_text);
                if (k >= n) k = n - 1;
                memcpy(b, ui.sd_text, k);
                b[k] = 0;
                return;
            }
            break;
        case N8_SET_HARDWARE:
            snprintf(b, n, "%s · %u×%u", ui.cfg.device_name ? ui.cfg.device_name : "Gerät", ui.cfg.width,
                     ui.cfg.height);
            return;
    }
    snprintf(b, n, "%s", set_pages[i].note);
}

/* Hinweise der Übersicht auf den aktuellen Stand bringen (WLAN, SD-Karte …) */
static void refresh_notes(void) {
    char b[96];
    for (int i = 0; i < N8_SET_COUNT; i++) {
        if (!ui.set_note[i]) continue;
        page_note(i, b, sizeof b);
        set_text(ui.set_note[i], b);
    }
}

/* Karte (Glas auf Glas) */
static lv_obj_t *card(lv_obj_t *parent) {
    const metrics_t *m = &ui.m;
    lv_obj_t *c = box(parent);
    lv_obj_set_width(c, lv_pct(100));
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    glass(c, m->radius - 2);
    return c;
}

static void open_page_cb(lv_event_t *e) {
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    n8_ui_settings_category(i);
}

/* Zeile der Übersicht: Kachel, Name, Hinweis, Pfeil */
static lv_obj_t *home_row(lv_obj_t *cardo, int i, bool divider) {
    const metrics_t *m = &ui.m;
    const n8_look_t *l = &ui.look;
    lv_obj_t *r = lv_button_create(cardo);
    lv_obj_remove_style_all(r);
    lv_obj_set_size(r, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_style_min_height(r, m->big ? 52 : 40, 0);
    lv_obj_set_style_pad_hor(r, m->big ? 10 : 8, 0);
    lv_obj_set_style_pad_ver(r, m->big ? 6 : 4, 0);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(r, m->big ? 10 : 8, 0);
    lv_obj_set_style_bg_color(r, l->accent, LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(r, 40, LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(r, l->accent, LV_STATE_FOCUS_KEY);
    lv_obj_set_style_bg_opa(r, 30, LV_STATE_FOCUS_KEY);
    if (divider) {
        lv_obj_set_style_border_side(r, LV_BORDER_SIDE_TOP, 0);
        lv_obj_set_style_border_width(r, 1, 0);
        lv_obj_set_style_border_color(r, l->glass_border, 0);
        lv_obj_set_style_border_opa(r, l->glass_border_opa, 0);
    }
    icon_tile(r, set_pages[i].icon, set_pages[i].color, m->big ? 34 : 26);
    lv_obj_t *col = box(r);
    lv_obj_set_width(col, 1);  /* Breite kommt aus flex_grow, damit Text mit 100 % passt */
    lv_obj_set_flex_grow(col, 1);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    label(col, m->f_bold, l->text, set_pages[i].title);
    char note[96];
    page_note(i, note, sizeof note);
    lv_obj_t *nl = label(col, &n8_sans_12, l->text_dim, note);
    lv_label_set_long_mode(nl, LV_LABEL_LONG_DOT);
    lv_obj_set_size(nl, lv_pct(100), lv_font_get_line_height(&n8_sans_12));
    ui.set_note[i] = nl;
    label(r, &n8_icons_14, l->text_dim, N8_ICON_CHEV_RIGHT);
    lv_obj_add_event_cb(r, open_page_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    lv_group_add_obj(ui.group, r);
    ui.set_rows[i] = r;
    return r;
}

/* Kleinbuchstaben (ASCII) für die Suche */
static bool find_ci(const char *hay, const char *needle) {
    if (!needle[0]) return true;
    size_t nl = strlen(needle);
    for (const char *h = hay; *h; h++) {
        size_t k = 0;
        while (k < nl && h[k] && tolower((unsigned char)h[k]) == tolower((unsigned char)needle[k])) k++;
        if (k == nl) return true;
    }
    return false;
}

static void search_cb(lv_event_t *e) {
    const char *q = lv_textarea_get_text(lv_event_get_target(e));
    int shown[2] = {0, 0};
    for (int i = 0; i < N8_SET_COUNT; i++) {
        if (!ui.set_rows[i]) continue;
        bool hit = find_ci(set_pages[i].title, q) || find_ci(set_pages[i].note, q) || find_ci(set_pages[i].keys, q);
        if (hit) {
            lv_obj_remove_flag(ui.set_rows[i], LV_OBJ_FLAG_HIDDEN);
            shown[set_pages[i].group]++;
        } else {
            lv_obj_add_flag(ui.set_rows[i], LV_OBJ_FLAG_HIDDEN);
        }
    }
    for (int g = 0; g < 2; g++) {
        if (!ui.set_group[g][0]) continue;
        for (int k = 0; k < 2; k++) {
            if (shown[g]) lv_obj_remove_flag(ui.set_group[g][k], LV_OBJ_FLAG_HIDDEN);
            else lv_obj_add_flag(ui.set_group[g][k], LV_OBJ_FLAG_HIDDEN);
        }
    }
}

static void group_header(lv_obj_t *page, int g, const char *icon, uint32_t rgb, const char *title) {
    lv_obj_t *hd = row(page, 6);
    lv_obj_set_style_pad_top(hd, ui.m.big ? 6 : 4, 0);
    lv_obj_set_style_pad_left(hd, 4, 0);
    label(hd, &n8_icons_14, ui.cfg.monochrome ? lv_color_black() : lv_color_hex(rgb), icon);
    lv_obj_t *t = label(hd, &n8_sans_bold_12, ui.look.text_dim, title);
    lv_obj_set_style_text_letter_space(t, 1, 0);
    ui.set_group[g][0] = hd;
}

static void build_home(lv_obj_t *page) {
    memset(ui.set_rows, 0, sizeof ui.set_rows);
    memset(ui.set_group, 0, sizeof ui.set_group);
    /* Suchfeld – nur wenn man auch tippen kann (Tastatur oder Touch mit Bildschirmtastatur) */
    if (ui.cfg.has_keyboard || ui.cfg.has_touch) {
        lv_obj_t *ta = textfield(page, "Einstellung suchen …", false, true);
        lv_obj_set_width(ta, lv_pct(100));
        lv_obj_add_event_cb(ta, search_cb, LV_EVENT_VALUE_CHANGED, NULL);
    }
    static const char *const titles[2] = {"FUNKBETRIEB", "SYSTEM"};
    static const char *const icons[2] = {N8_ICON_TOWER, N8_ICON_GEAR};
    static const uint32_t colors[2] = {N8_RX, C_SYSTEM};
    for (int g = 0; g < 2; g++) {
        group_header(page, g, icons[g], colors[g], titles[g]);
        lv_obj_t *c = card(page);
        ui.set_group[g][1] = c;
        bool first = true;
        for (int i = 0; i < N8_SET_COUNT; i++) {
            if (set_pages[i].group != g) continue;
            home_row(c, i, !first);
            first = false;
        }
    }
}

static void back_cb(lv_event_t *e) {
    (void)e;
    int from = ui.set_cat;
    n8_ui_settings_category(N8_SET_HOME);
    if (from >= 0 && from < N8_SET_COUNT && ui.set_rows[from]) {
        lv_group_focus_obj(ui.set_rows[from]);
        lv_obj_scroll_to_view_recursive(ui.set_rows[from], LV_ANIM_OFF);
    }
}

/* Kopf einer Seite: Zurück, Kachel, Hinweis klein, Titel groß */
static lv_obj_t *page_header(lv_obj_t *page, int i, bool back) {
    const metrics_t *m = &ui.m;
    const n8_look_t *l = &ui.look;
    lv_obj_t *c = card(page);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(c, m->big ? 8 : 5, 0);
    lv_obj_set_style_pad_column(c, m->big ? 10 : 8, 0);
    lv_obj_t *b = NULL;
    if (back) {
        b = lv_button_create(c);
        lv_obj_remove_style_all(b);
        lv_obj_set_size(b, m->big ? 34 : 28, m->big ? 34 : 28);
        lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(b, l->accent, LV_STATE_PRESSED);
        lv_obj_set_style_bg_opa(b, 60, LV_STATE_PRESSED);
        focus_style(b);
        lv_obj_t *a = label(b, m->big ? &n8_icons_18 : &n8_icons_14, l->text, N8_ICON_BACK);
        lv_obj_center(a);
        lv_obj_add_event_cb(b, back_cb, LV_EVENT_CLICKED, NULL);
        lv_group_add_obj(ui.group, b);
    }
    icon_tile(c, set_pages[i].icon, set_pages[i].color, m->big ? 34 : 26);
    lv_obj_t *col = box(c);
    lv_obj_set_width(col, 1);  /* Breite kommt aus flex_grow, damit Text mit 100 % passt */
    lv_obj_set_flex_grow(col, 1);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_t *nl = label(col, &n8_sans_12, l->text_dim, set_pages[i].note);
    lv_label_set_long_mode(nl, LV_LABEL_LONG_DOT);
    lv_obj_set_size(nl, lv_pct(100), lv_font_get_line_height(&n8_sans_12));
    label(col, m->f_bold_l, l->text, set_pages[i].title);
    return b;
}

/* Aufklappbarer Abschnitt (SettingsSection): Kachel in Akzentfarbe, Titel, Untertitel, Pfeil.
 * Gibt den Inhaltsbereich zurück. Zugeklappte Abschnitte merkt sich die Seite bis zum Neustart. */
static int sec_index;

static void sec_style(lv_obj_t *c, bool open) {
    const n8_look_t *l = &ui.look;
    if (ui.cfg.monochrome) return;
    lv_obj_set_style_border_color(c, open ? l->accent : l->glass_border, 0);
    lv_obj_set_style_border_opa(c, open ? 130 : l->glass_border_opa, 0);
}

static void sec_cb(lv_event_t *e) {
    lv_obj_t *hd = lv_event_get_target(e);
    int k = (int)(intptr_t)lv_event_get_user_data(e);
    lv_obj_t *c = lv_obj_get_parent(hd);
    lv_obj_t *body = lv_obj_get_child(c, 1);
    int p = ui.set_cat >= 0 && ui.set_cat < N8_SET_COUNT ? ui.set_cat : 0;
    ui.sec_closed[p] ^= 1u << k;
    bool open = !(ui.sec_closed[p] & (1u << k));
    if (open) lv_obj_remove_flag(body, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(body, LV_OBJ_FLAG_HIDDEN);
    set_text(lv_obj_get_child(hd, -1), open ? N8_ICON_CHEV_UP : N8_ICON_CHEV_DOWN);
    sec_style(c, open);
}

static lv_obj_t *sec(lv_obj_t *page, const char *icon, const char *title, const char *sub) {
    const metrics_t *m = &ui.m;
    const n8_look_t *l = &ui.look;
    int k = sec_index++;
    int p = ui.set_cat >= 0 && ui.set_cat < N8_SET_COUNT ? ui.set_cat : 0;
    bool open = ui.set_cat == N8_SET_ALL || !(ui.sec_closed[p] & (1u << k));
    lv_obj_t *c = card(page);
    lv_obj_set_style_pad_all(c, m->big ? 8 : 6, 0);
    lv_obj_set_style_pad_row(c, m->big ? 8 : 6, 0);
    sec_style(c, open);
    lv_obj_t *hd = lv_button_create(c);
    lv_obj_remove_style_all(hd);
    lv_obj_set_size(hd, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(hd, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(hd, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(hd, m->big ? 10 : 8, 0);
    lv_obj_set_style_radius(hd, 8, 0);
    focus_style(hd);
    icon_tile(hd, icon, ui.cfg.monochrome ? 0 : lv_color_to_u32(l->accent) & 0xFFFFFF, m->big ? 30 : 24);
    lv_obj_t *col = box(hd);
    lv_obj_set_width(col, 1);  /* Breite kommt aus flex_grow, damit Text mit 100 % passt */
    lv_obj_set_flex_grow(col, 1);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    label(col, m->f_bold, l->text, title);
    if (sub) {
        lv_obj_t *s = label(col, &n8_sans_12, l->text_dim, sub);
        lv_label_set_long_mode(s, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(s, lv_pct(100));
    }
    label(hd, &n8_icons_14, l->text_dim, open ? N8_ICON_CHEV_UP : N8_ICON_CHEV_DOWN);
    lv_obj_add_event_cb(hd, sec_cb, LV_EVENT_CLICKED, (void *)(intptr_t)k);
    lv_group_add_obj(ui.group, hd);
    lv_obj_t *body = box(c);
    lv_obj_set_width(body, lv_pct(100));
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(body, m->big ? 6 : 4, 0);
    if (!open) lv_obj_add_flag(body, LV_OBJ_FLAG_HIDDEN);
    return body;
}

/* Text, der in der Breite umbricht */
static lv_obj_t *para(lv_obj_t *parent, const char *txt, bool dim) {
    lv_obj_t *t = label(parent, &n8_sans_12, dim ? ui.look.text_dim : ui.look.text, txt);
    lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(t, lv_pct(100));
    return t;
}

/* Kleine Überschrift über einem Bedienelement (wie „Verhalten der Sendetaste“) */
static void caption(lv_obj_t *parent, const char *txt) { para(parent, txt, true); }

/* Name links, Wert rechts (Hardware, Über) */
static lv_obj_t *kv(lv_obj_t *parent, const char *k, const char *v) {
    const n8_look_t *l = &ui.look;
    lv_obj_t *r = row(parent, 8);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_t *kl = label(r, &n8_sans_12, l->text_dim, k);
    lv_obj_set_width(kl, lv_pct(38));
    lv_label_set_long_mode(kl, LV_LABEL_LONG_WRAP);
    lv_obj_t *vl = label(r, &n8_sans_12, l->text, v);
    lv_obj_set_flex_grow(vl, 1);
    lv_label_set_long_mode(vl, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(vl, LV_TEXT_ALIGN_RIGHT, 0);
    return vl;
}

/* ---- Seiten ---- */

static void pg_account(lv_obj_t *page) {
    lv_obj_t *b = sec(page, N8_ICON_TOWER, "FRN-Konto", "Server, Zugang, Rufzeichen und Raum");
    form(b, frn_fields, (int)(sizeof frn_fields / sizeof frn_fields[0]));
    lv_obj_t *sr = button_row(b);
    lv_obj_add_event_cb(button(sr, N8_ICON_CHECK, "Speichern und verbinden", true), save_cb, LV_EVENT_CLICKED, NULL);
    b = sec(page, N8_ICON_POWER, "Verbindung", "Zum FRN-Server von Hand verbinden oder trennen");
    lv_obj_t *cr = button_row(b);
    lv_obj_add_event_cb(button(cr, N8_ICON_POWER, "Verbinden", false), frn_conn_cb, LV_EVENT_CLICKED, (void *)1);
    lv_obj_add_event_cb(button(cr, N8_ICON_XMARK, "Trennen", false), frn_conn_cb, LV_EVENT_CLICKED, (void *)0);
}

static void pg_net(lv_obj_t *page) {
    lv_obj_t *b = sec(page, N8_ICON_WIFI, "Verbindung", "WLAN, Server und Signal");
    ui.net_info = para(b, ui.net_text[0] ? ui.net_text : "–", false);
    ui.sig_info = label(b, &n8_sans_12, ui.look.text_dim, "");
    set_sig_text(ui.cur.wifi, ui.cur.wifi_rssi);

    b = sec(page, N8_ICON_WIFI, "WLAN", "Netz suchen, Name und Passwort");
    form(b, wifi_fields, 2);
    lv_obj_t *wr = button_row(b);
    lv_obj_add_event_cb(button(wr, N8_ICON_SEARCH, "Suchen", false), scan_cb, LV_EVENT_CLICKED, NULL);
    if (ui.wifi_count) {
        char list[12 * 34] = "";
        for (int i = 0; i < ui.wifi_count; i++) {
            strcat(list, ui.wifi_list[i]);
            if (i < ui.wifi_count - 1) strcat(list, "\n");
        }
        lv_obj_t *dd = dropdown(wr, list, 0, -1);
        lv_dropdown_set_text(dd, "Gefunden …");
        lv_obj_set_flex_grow(dd, 1);
        lv_obj_remove_event_cb(dd, settings_cb);
        lv_obj_add_event_cb(dd, wifi_pick_cb, LV_EVENT_VALUE_CHANGED, NULL);
    }
}

static void pg_audio(lv_obj_t *page) {
    lv_obj_t *b = sec(page, N8_ICON_MIC, "Schnelltest", "Piep, aufnehmen und abspielen");
    lv_obj_t *tr = button_row(b);
    lv_obj_add_event_cb(button(tr, N8_ICON_MIC, "Ton testen", true), audio_test_cb, LV_EVENT_CLICKED, NULL);
    para(b,
         "Erst kommt ein Piep, dann 3 Sekunden sprechen – danach hört ihr euch selbst. Mit SD-Karte landen "
         "die Aufnahmen als WAV auf der Karte, und das Gerät prüft, ob die Bits vom Mikrofon sauber ankommen.",
         true);
    b = sec(page, N8_ICON_SPEAKER, "Wiedergabe", "Lautstärke des Lautsprechers");
    slider(b, "Lautstärke Empfang", 0, ui.cfg.volume, 4, NULL);
    b = sec(page, N8_ICON_MIC, "Mikrofon", "Verstärkung beim Senden");
    slider(b, "Mikrofon-Verstärkung", 0, ui.cfg.mic_gain, 5, "");
}

static void pg_ptt(lv_obj_t *page) {
    const n8_look_t *l = &ui.look;
    lv_obj_t *b = sec(page, N8_ICON_KEYBOARD, "Sendetaste", "Taste anlernen, Halten oder Umschalten");
    char pk[96];
    if (ui.cfg.ptt_key[0])
        snprintf(pk, sizeof pk, "Belegt: %s (%s)", ui.cfg.ptt_key,
                 ui.cfg.ptt_toggle ? "drücken = Senden an/aus" : "halten = Senden");
    else
        snprintf(pk, sizeof pk, "Keine Taste belegt – PTT auf dem Display");
    lv_obj_t *pl = para(b, pk, false);
    if (!ui.cfg.ptt_key[0]) lv_obj_set_style_text_color(pl, l->text_dim, 0);
    lv_obj_t *pr = button_row(b);
    lv_obj_add_event_cb(button(pr, N8_ICON_KEYBOARD, "Anlernen", false), ptt_learn_cb, LV_EVENT_CLICKED, NULL);
    if (ui.cfg.ptt_key[0])
        lv_obj_add_event_cb(button(pr, N8_ICON_TRASH, "Löschen", false), ptt_clear_cb, LV_EVENT_CLICKED, NULL);
    /* Modus für Hardware-Tasten (GPIO, Seiten-/BOOT-Taste, Tastatur mit Loslassen-Meldung) */
    if ((ui.cfg.ptt_key[0] && !ui.cfg.ptt_toggle_forced) || ui.cfg.has_ptt_key) {
        caption(b, "Verhalten der Sendetaste");
        static const char *const o[] = {"Halten", "Umschalten"};
        segmented(b, o, 2, ui.cfg.ptt_mode_toggle ? 1 : 0, 7);
        para(b,
             ui.cfg.ptt_mode_toggle ? "Umschalten: einmal drücken = Senden an, nochmal = aus"
                                    : "Halten: Senden, solange die Taste gedrückt ist",
             true);
    }
    if (ui.cfg.ptt_toggle_forced)
        para(b, "Die T-Deck-Tastatur meldet kein Loslassen – mit ihr geht nur Umschalten.", true);
}

static void pg_look(lv_obj_t *page) {
    lv_obj_t *b = sec(page, N8_ICON_PALETTE, "Stilvorlagen", "Farbprofil und Funkgerät-Design");
    char opts[256];
    opts[0] = 0;
    for (int i = 0; i < N8_PRESET_COUNT; i++) {
        strcat(opts, n8_presets[i].name);
        if (i < N8_PRESET_COUNT - 1) strcat(opts, "\n");
    }
    dropdown(setting_row(b, N8_ICON_PALETTE, "Farbprofil"), opts, ui.cfg.preset, 0);
    opts[0] = 0;
    for (int i = 0; i < N8_SKIN_COUNT; i++) {
        strcat(opts, n8_skins[i].name);
        if (i < N8_SKIN_COUNT - 1) strcat(opts, "\n");
    }
    dropdown(setting_row(b, N8_ICON_WALKIE, "Funkgerät"), opts, ui.cfg.skin, 1);
    b = sec(page, N8_ICON_CHAT, "Chat", "Wann die Chat-Seite erscheint");
    static const char *const co[] = {"Automatisch", "Immer", "Aus"};
    segmented(b, co, 3, ui.cfg.chat_mode, 2);
    para(b, "Automatisch: nur mit Tastatur", true);
    b = sec(page, N8_ICON_SUN, "Display", "Helligkeit und Ausrichtung");
    slider(b, "Helligkeit", 5, ui.cfg.brightness, 3, NULL);
    label(b, ui.m.f_bold, ui.look.text, "Ausrichtung");
    static const char *const ro[] = {"0°", "90°", "180°", "270°"};
    segmented(b, ro, 4, ui.cfg.rotation & 3, 8);
    para(b, "Dreht das Bild im Uhrzeigersinn; Touch dreht mit, die Oberfläche ordnet sich neu an.", true);
}

static void pg_update(lv_obj_t *page) {
    const metrics_t *m = &ui.m;
    lv_obj_t *b = sec(page, N8_ICON_ROTATE, "Version", "Installierte Firmware und Suche nach Updates");
    char vb[48];
    snprintf(vb, sizeof vb, "Version %s", ui.cfg.version ? ui.cfg.version : "?");
    label(b, m->f_bold, ui.look.text, vb);
    ui.upd_info = para(b, ui.upd_text[0] ? ui.upd_text : "Noch nicht geprüft", true);
    lv_obj_t *ur = button_row(b);
    lv_obj_add_event_cb(button(ur, N8_ICON_ROTATE, "Jetzt prüfen", false), update_cb, LV_EVENT_CLICKED, NULL);
    b = sec(page, N8_ICON_CHECK, "Automatische Updates", "Neue Versionen von GitHub selbst holen");
    static const char *const o[] = {"An", "Aus"};
    segmented(b, o, 2, ui.cfg.auto_update ? 0 : 1, 6);
}

static void pg_data(lv_obj_t *page) {
    lv_obj_t *b = sec(page, N8_ICON_SDCARD, "SD-Karte", "Karte, Platz und Datenbank");
    ui.sd_info = para(b, ui.sd_text[0] ? ui.sd_text : "–", false);
    lv_obj_t *r2 = button_row(b);
    lv_obj_add_event_cb(button(r2, N8_ICON_ROTATE, "Neu einlesen", false), sd_cb, LV_EVENT_CLICKED, (void *)N8_SD_REFRESH);
    ui.sd_fmt_btn = button(r2, N8_ICON_TRASH, "Formatieren", false);
    lv_obj_add_event_cb(ui.sd_fmt_btn, sd_cb, LV_EVENT_CLICKED, (void *)N8_SD_FORMAT);
    ui.sd_fmt_armed = 0;
    b = sec(page, N8_ICON_CHECK, "Sichern", "Einstellungen auf der Karte sichern und zurückholen");
    lv_obj_t *r1 = button_row(b);
    lv_obj_add_event_cb(button(r1, N8_ICON_CHECK, "Sichern", false), sd_cb, LV_EVENT_CLICKED, (void *)N8_SD_BACKUP);
    lv_obj_add_event_cb(button(r1, N8_ICON_BACK, "Wiederherstellen", false), sd_cb, LV_EVENT_CLICKED, (void *)N8_SD_RESTORE);
    para(b,
         "Sichern legt WLAN, FRN-Konto und alle Einstellungen als Textdatei auf der Karte ab (auch die "
         "Passwörter). Mit Karte zeichnet das Gerät Stationen und Durchgänge in einer Datenbank auf.",
         true);
}

static const char *hw_icon(const char *title) {
    if (strstr(title, "Mikrofon") || strstr(title, "Ton")) return N8_ICON_MIC;
    if (strstr(title, "Akku")) return N8_ICON_BAT_FULL;
    if (strstr(title, "Netz") || strstr(title, "WLAN")) return N8_ICON_WIFI;
    if (strstr(title, "Speicher") || strstr(title, "Prozessor")) return N8_ICON_CHIP;
    if (strstr(title, "SD")) return N8_ICON_SDCARD;
    return N8_ICON_GEAR;
}

static void pg_hardware(lv_obj_t *page) {
    ui.hw_n = 0;
    const char *p = ui.hw_text ? ui.hw_text : "";
    lv_obj_t *b = NULL;
    if (!*p) {
        b = sec(page, N8_ICON_CHIP, "Gerät", NULL);
        char info[96];
        snprintf(info, sizeof info, "%u×%u", ui.cfg.width, ui.cfg.height);
        kv(b, "Gerät", ui.cfg.device_name ? ui.cfg.device_name : "–");
        kv(b, "Display", info);
        kv(b, "Tastatur", ui.cfg.has_keyboard ? "ja" : "nein");
        return;
    }
    while (*p) {
        const char *e = strchr(p, '\n');
        size_t n = e ? (size_t)(e - p) : strlen(p);
        char line[160];
        if (n >= sizeof line) n = sizeof line - 1;
        memcpy(line, p, n);
        line[n] = 0;
        p += n + (e ? 1 : 0);
        if (line[0] == '#') {
            b = sec(page, hw_icon(line + 1), line + 1, NULL);
            continue;
        }
        char *tab = strchr(line, '\t');
        if (!tab || !b) continue;
        *tab = 0;
        lv_obj_t *v = kv(b, line, tab + 1);
        if (ui.hw_n < (int)(sizeof ui.hw_val / sizeof ui.hw_val[0])) ui.hw_val[ui.hw_n++] = v;
    }
}

static void pg_about(lv_obj_t *page) {
    char vb[48];
    snprintf(vb, sizeof vb, "%s", ui.cfg.version ? ui.cfg.version : "?");
    lv_obj_t *b = sec(page, N8_ICON_WALKIE, "N8-WalkiTalki", "FRN-Funkgerät für ESP32");
    kv(b, "Version", vb);
    kv(b, "Projekt", "github.com/dhartmann1979/N8-WalkiTalki");
    kv(b, "Aussehen", "wie der N8-Client");
    kv(b, "Lizenz", "GNU GPL v3");
    b = sec(page, N8_ICON_INFO, "Lizenzen", "Fremde Bestandteile");
    kv(b, "LVGL 9.2", "MIT");
    kv(b, "IBM Plex Sans, JetBrains Mono, DSEG7", "SIL OFL 1.1");
    kv(b, "Font Awesome Free 6", "CC BY 4.0 / SIL OFL 1.1");
    kv(b, "libgsm 1.0.16", "TU Berlin (frei)");
    /* ⚖️ Impressum & Datenschutz (N8 Legal – gleiche Angaben wie in allen N8schicht-Systemen) */
    b = sec(page, N8_ICON_INFO, "Impressum", "Angaben nach § 5 DDG und § 18 Abs. 2 MStV");
    kv(b, "Anbieter", "Dennis Prohl · Die N8schicht");
    kv(b, "E-Mail", "info(at)auf-der-nachtschicht.de");
    kv(b, "Verantwortlich", "Dennis Prohl");
    para(b, "Privates, nicht-kommerzielles Projekt. Für die FRN-Server, mit denen sich das Gerät verbindet, ist deren "
            "Betreiber verantwortlich – N8-Systeme zeigen dessen Angaben unter /impressum und /datenschutz.", true);
    b = sec(page, N8_ICON_INFO, "Datenschutz", "Was das Gerät speichert und sendet");
    para(b, "WLAN-Zugang, FRN-Konto und Einstellungen bleiben auf dem Gerät (und in der Sicherung auf deiner SD-Karte). "
            "Keine Werbung, kein Tracking, keine Nutzungsdaten an den Entwickler.", false);
    para(b, "Verbindungen: zum FRN-Server, den du einträgst (er erhält IP-Adresse und Anmeldung: Rufzeichen, Name, Ort, "
            "Gerät; Rufzeichen und Sprechzeiten sind im Funkbetrieb öffentlich), zu Zeitservern (pool.ntp.org, "
            "time.google.com) und für Updates zu GitHub (GitHub Inc., USA; nur HTTPS mit geprüftem Zertifikat). "
            "Das FRN-Protokoll ist unverschlüsselt. Sprache wird nicht gespeichert.", true);
    para(b, "Rechte nach Art. 15–21 und 77 DSGVO: Auskunft über info(at)auf-der-nachtschicht.de. Löschen: "
            "Einstellungen zurücksetzen oder die Sicherung auf der Karte entfernen.", true);
}

/* ---- Rahmen ---- */

static void fill_settings(lv_obj_t *page) {
    lv_obj_clean(page);
    ui.net_info = ui.sig_info = ui.upd_info = ui.sd_info = ui.sd_fmt_btn = NULL;
    ui.ssid_ta = NULL;
    memset(ui.val_lbl, 0, sizeof ui.val_lbl);
    memset(ui.val_help, 0, sizeof ui.val_help);
    memset(ui.set_rows, 0, sizeof ui.set_rows);
    memset(ui.set_note, 0, sizeof ui.set_note);
    memset(ui.set_group, 0, sizeof ui.set_group);
    ui.hw_n = 0;
    sec_index = 0;
    int c = ui.set_cat;
    if (c == N8_SET_ALL) {
        build_home(page);
        for (int i = 0; i < N8_SET_COUNT; i++) {
            page_header(page, i, false);
            sec_index = 0;
            set_pages[i].fn(page);
        }
        return;
    }
    if (c < 0 || c >= N8_SET_COUNT) {
        build_home(page);
        return;
    }
    lv_obj_t *back = page_header(page, c, true);
    set_pages[c].fn(page);
    if (back && ui.page == N8_PAGE_SETTINGS) lv_group_focus_obj(back);
}

void n8_ui_settings_category(int cat) {
    ui.set_cat = cat;
    if (!ui.pages[N8_PAGE_SETTINGS]) return;
    fill_settings(ui.pages[N8_PAGE_SETTINGS]);
    lv_obj_scroll_to_y(ui.pages[N8_PAGE_SETTINGS], 0, LV_ANIM_OFF);
}

int n8_ui_settings_current(void) { return ui.set_cat; }

void n8_ui_set_hw_info(const char *text) {
    if (!text) text = "";
    if (!ui.hw_text) {
        ui.hw_text = (char *)lv_malloc(HW_TEXT_MAX);
        if (!ui.hw_text) return;
        ui.hw_text[0] = 0;
    }
    if (strcmp(ui.hw_text, text) == 0) return;
    /* gleicher Aufbau (Abschnitte und Namen) → nur die Werte erneuern, sonst Seite neu */
    bool same = ui.set_cat == N8_SET_HARDWARE && ui.hw_n > 0;
    const char *a = ui.hw_text, *b = text;
    int vals = 0;
    while (same && (*a || *b)) {
        const char *ea = strchr(a, '\n'), *eb = strchr(b, '\n');
        size_t na = ea ? (size_t)(ea - a) : strlen(a), nb = eb ? (size_t)(eb - b) : strlen(b);
        const char *ta = memchr(a, '\t', na), *tb = memchr(b, '\t', nb);
        size_t ka = ta ? (size_t)(ta - a) : na, kb = tb ? (size_t)(tb - b) : nb;
        if (ka != kb || memcmp(a, b, ka) != 0 || !ta != !tb) same = false;
        if (tb) vals++;
        a += na + (ea ? 1 : 0);
        b += nb + (eb ? 1 : 0);
    }
    snprintf(ui.hw_text, HW_TEXT_MAX, "%s", text);
    if (same && vals == ui.hw_n) {
        const char *p = ui.hw_text;
        int i = 0;
        while (*p && i < ui.hw_n) {
            const char *e = strchr(p, '\n');
            size_t n = e ? (size_t)(e - p) : strlen(p);
            const char *t = memchr(p, '\t', n);
            if (t) {
                char v[128];
                size_t vn = n - (size_t)(t + 1 - p);
                if (vn >= sizeof v) vn = sizeof v - 1;
                memcpy(v, t + 1, vn);
                v[vn] = 0;
                set_text(ui.hw_val[i++], v);
            }
            p += n + (e ? 1 : 0);
        }
        return;
    }
    if (ui.set_cat == N8_SET_HARDWARE && ui.pages[N8_PAGE_SETTINGS]) {
        int32_t y = lv_obj_get_scroll_y(ui.pages[N8_PAGE_SETTINGS]);
        fill_settings(ui.pages[N8_PAGE_SETTINGS]);
        lv_obj_scroll_to_y(ui.pages[N8_PAGE_SETTINGS], y, LV_ANIM_OFF);
    }
}

static void build_settings_page(lv_obj_t *page) {
    const metrics_t *m = &ui.m;
    glass(page, m->radius);
    scroller(page, LV_SCROLLBAR_MODE_ACTIVE);
    lv_obj_set_style_pad_all(page, m->big ? 10 : 6, 0);
    lv_obj_set_style_pad_row(page, m->big ? 8 : 6, 0);
    lv_obj_set_flex_flow(page, LV_FLEX_FLOW_COLUMN);
    fill_settings(page);
}

void n8_ui_set_account(const n8_account_t *acc) {
    ui.acc = *acc;
    if (ui.pages[N8_PAGE_SETTINGS]) {
        n8_page_t p = ui.page;
        rebuild();
        show_page(p);
    }
}

void n8_ui_set_wifi_list(const char *const *ssids, int count) {
    if (count > 12) count = 12;
    ui.wifi_count = count;
    for (int i = 0; i < count; i++) snprintf(ui.wifi_list[i], sizeof ui.wifi_list[i], "%s", ssids[i]);
    if (ui.page == N8_PAGE_SETTINGS) rebuild();
}

void n8_ui_set_net_info(const char *text) {
    if (strcmp(ui.net_text, text) == 0) return;
    snprintf(ui.net_text, sizeof ui.net_text, "%s", text);
    if (ui.net_info) lv_label_set_text(ui.net_info, text);
}

void n8_ui_set_update_info(const char *text) {
    if (strcmp(ui.upd_text, text) == 0) return;
    snprintf(ui.upd_text, sizeof ui.upd_text, "%s", text);
    if (ui.upd_info) lv_label_set_text(ui.upd_info, text);
}

static void toast_del(lv_timer_t *t) {
    if (ui.toast) lv_obj_add_flag(ui.toast, LV_OBJ_FLAG_HIDDEN);
    lv_timer_delete(t);
}

void n8_ui_toast(const char *text, bool error) {
    const n8_look_t *l = &ui.look;
    if (!ui.toast) {
        ui.toast = lv_label_create(lv_layer_top());
        lv_obj_set_style_radius(ui.toast, 12, 0);
        lv_obj_set_style_pad_hor(ui.toast, 12, 0);
        lv_obj_set_style_pad_ver(ui.toast, 6, 0);
        lv_obj_set_style_bg_opa(ui.toast, 240, 0);
        lv_obj_set_style_border_width(ui.toast, 1, 0);
        lv_label_set_long_mode(ui.toast, LV_LABEL_LONG_WRAP);
    }
    lv_obj_set_width(ui.toast, LV_SIZE_CONTENT);
    lv_obj_set_style_max_width(ui.toast, ui.cfg.width - 24, 0);
    lv_obj_set_style_bg_color(ui.toast, l->popup, 0);
    lv_obj_set_style_text_color(ui.toast, error ? lv_color_hex(0xFF8A80) : l->text, 0);
    lv_obj_set_style_border_color(ui.toast, error ? lv_color_hex(N8_RED) : l->accent, 0);
    lv_obj_set_style_text_font(ui.toast, ui.m.f_body, 0);
    lv_label_set_text(ui.toast, text);
    lv_obj_align(ui.toast, LV_ALIGN_TOP_MID, 0, ui.m.pad + ui.m.header_h + 4);
    lv_obj_remove_flag(ui.toast, LV_OBJ_FLAG_HIDDEN);
    lv_timer_create(toast_del, error ? 6000 : 3000, NULL);
}

/* ---- Raumwahl ---- */

static void room_pick_cb(lv_event_t *e) {
    const char *r = (const char *)lv_event_get_user_data(e);
    if (ui.cb.room_selected) ui.cb.room_selected(r);
    if (ui.room_popup) {
        lv_obj_delete(ui.room_popup);
        ui.room_popup = NULL;
    }
}

static void room_close_cb(lv_event_t *e) {
    (void)e;
    if (ui.room_popup) {
        lv_obj_delete_async(ui.room_popup);
        ui.room_popup = NULL;
    }
}

static void room_open_cb(lv_event_t *e) {
    (void)e;
    const metrics_t *m = &ui.m;
    const n8_look_t *l = &ui.look;
    if (ui.room_popup || !ui.room_count) return;
    lv_obj_t *bg = ui.room_popup = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(bg);
    lv_obj_set_size(bg, ui.cfg.width, ui.cfg.height);
    lv_obj_set_style_bg_color(bg, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(bg, 120, 0);
    lv_obj_add_flag(bg, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(bg, room_close_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *p = box(bg);
    lv_obj_add_flag(p, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(p, ui.cfg.width * 3 / 4, LV_SIZE_CONTENT);
    lv_obj_set_style_max_height(p, ui.cfg.height * 4 / 5, 0);
    lv_obj_center(p);
    lv_obj_set_style_bg_color(p, l->popup, 0);
    lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(p, 14, 0);
    lv_obj_set_style_border_width(p, 1, 0);
    lv_obj_set_style_border_color(p, l->glass_border, 0);
    lv_obj_set_style_pad_all(p, 6, 0);
    lv_obj_set_style_pad_row(p, 2, 0);
    lv_obj_set_flex_flow(p, LV_FLEX_FLOW_COLUMN);
    lv_obj_t *t = label(p, m->f_bold, l->text_dim, "RAUM WÄHLEN");
    lv_obj_set_style_pad_bottom(t, 4, 0);
    for (int i = 0; i < ui.room_count; i++) {
        bool cur = strcmp(ui.rooms[i], ui.cur.room) == 0;
        lv_obj_t *b = button(p, cur ? N8_ICON_CHECK : N8_ICON_TOWER, ui.rooms[i], cur);
        lv_obj_set_width(b, lv_pct(100));
        lv_obj_set_flex_align(b, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_add_event_cb(b, room_pick_cb, LV_EVENT_CLICKED, ui.rooms[i]);
        if (cur) lv_group_focus_obj(b);
    }
}

void n8_ui_open_rooms(void) { room_open_cb(NULL); }

void n8_ui_set_rooms(const char (*rooms)[32], int count) {
    if (count > 32) count = 32;
    ui.room_count = count;
    for (int i = 0; i < count; i++) snprintf(ui.rooms[i], 32, "%s", rooms[i]);
}

/* ------------------------------------------------------------------ Aufbau */

static void show_page(n8_page_t p) {
    if (p == N8_PAGE_CHAT && !ui.chat_enabled) p = N8_PAGE_RADIO;
    ui.page = p;
    for (int i = 0; i < N8_PAGE_COUNT; i++) {
        if (!ui.pages[i]) continue;
        if (i == (int)p) lv_obj_remove_flag(ui.pages[i], LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(ui.pages[i], LV_OBJ_FLAG_HIDDEN);
    }
    update_nav();
    if (p == N8_PAGE_RADIO && ui.ptt) lv_group_focus_obj(ui.ptt);
    if (p == N8_PAGE_CHAT && ui.chat_ta) {
        lv_group_focus_obj(ui.chat_ta);
        ui.cur.unread = 0;
    }
    update_badge(ui.cur.unread);
}

/* Trackball/Drehknopf: das fokussierte Element immer ins Bild scrollen (LVGL macht das nur mit
 * LV_OBJ_FLAG_SCROLL_ON_FOCUS, das standardmäßig aus ist) */
static void group_focus_cb(lv_group_t *g) {
    lv_obj_t *o = lv_group_get_focused(g);
    if (o) lv_obj_scroll_to_view_recursive(o, LV_ANIM_ON);
}

static void build(void) {
    lv_obj_t *scr = lv_screen_active();
    lv_obj_clean(scr);
    if (ui.group) lv_group_delete(ui.group);
    ui.group = lv_group_create();
    lv_group_set_focus_cb(ui.group, group_focus_cb);
    lv_group_set_default(ui.group);
    /* Tastatur und Trackball/Drehgeber an die neue Gruppe hängen */
    for (lv_indev_t *in = lv_indev_get_next(NULL); in; in = lv_indev_get_next(in)) {
        lv_indev_type_t t = lv_indev_get_type(in);
        if (t == LV_INDEV_TYPE_KEYPAD || t == LV_INDEV_TYPE_ENCODER) lv_indev_set_group(in, ui.group);
    }
    memset(ui.nav_btn, 0, sizeof ui.nav_btn);
    memset(ui.wifi_bar, 0, sizeof ui.wifi_bar);
    memset(ui.pages, 0, sizeof ui.pages);
    ui.strip = ui.st_count = NULL;
    ui.chip = ui.ptt = NULL;
    ui.dtmf_btn = ui.dtmf_pad = ui.ptt_hint = NULL;
    ui.chat_list = ui.chat_ta = NULL;
    ui.st_list = NULL;
    ui.sig_info = ui.upd_info = ui.net_info = ui.sd_info = ui.sd_fmt_btn = NULL;

    n8_look_build(&ui.look, ui.cfg.preset, ui.cfg.skin);
    if (ui.cfg.monochrome) {
        /* E-Paper: eigenes schwarz-weißes „Design“ */
        static n8_skin_t mono;
        mono = n8_skins[5];
        mono.id = "mono";
        mono.body_top = mono.body_bottom = mono.lcd_top = mono.lcd_bottom = 0xFFFFFFFF;
        mono.body_border = mono.lcd_border = mono.label = 0xFF000000;
        mono.text = mono.bright = mono.accent = 0xFF000000;
        mono.badge_top = 0xFF000000;
        mono.segment = false;
        ui.look.skin = &mono;
        ui.look.text = lv_color_black();
        ui.look.text_dim = lv_color_hex(0x444444);
        ui.look.text_faint = lv_color_hex(0x777777);
        ui.look.accent = lv_color_black();
        ui.look.bg = lv_color_white();
        ui.look.bg_glow = lv_color_white();
        ui.look.light = true;
    }
    metrics();
    ui.chat_enabled = ui.cfg.chat_mode == N8_CHAT_ON || (ui.cfg.chat_mode == N8_CHAT_AUTO && ui.cfg.has_keyboard);

    lv_display_t *disp = lv_display_get_default();
    lv_theme_t *th = lv_theme_default_init(disp, ui.look.accent, ui.look.accent2, !ui.look.light, ui.m.f_body);
    lv_display_set_theme(disp, th);

    lv_obj_set_style_bg_color(scr, ui.look.bg_glow, 0);
    lv_obj_set_style_bg_grad_color(scr, ui.look.bg, 0);
    lv_obj_set_style_bg_grad_dir(scr, ui.cfg.monochrome ? LV_GRAD_DIR_NONE : LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_main_stop(scr, 0, 0);
    lv_obj_set_style_bg_grad_stop(scr, 170, 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_style_text_font(scr, ui.m.f_body, 0);
    lv_obj_set_style_text_color(scr, ui.look.text, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    build_header(scr);
    build_strip(scr);

    const metrics_t *m = &ui.m;
    int y0 = m->pad + m->header_h + (m->strip_h ? m->strip_h : 0) + m->gap;
    int bw = ui.cfg.width - 2 * m->pad, bh = ui.cfg.height - y0 - m->pad;
    for (int i = 0; i < N8_PAGE_COUNT; i++) {
        if (i == N8_PAGE_CHAT && !ui.chat_enabled) continue;
        lv_obj_t *p = ui.pages[i] = box(scr);
        lv_obj_set_pos(p, m->pad, y0);
        lv_obj_set_size(p, bw, bh);
        lv_obj_update_layout(p);
        switch (i) {
            case N8_PAGE_RADIO: build_radio_page(p); break;
            case N8_PAGE_CHAT: build_chat_page(p); break;
            case N8_PAGE_STATIONS: build_stations_page(p); break;
            case N8_PAGE_SETTINGS: build_settings_page(p); break;
        }
    }
    chat_replay();
    ui.kb = NULL;
    kb_page = NULL;
    ui.toast = NULL;
    ui.room_popup = NULL;
    lv_obj_clean(lv_layer_top());
    ui.have_cur = false;
    ui.ptt_tx = false;
    style_ptt(false, ui.cur.mode);
    style_chip(ui.cur.mode);
    show_page(ui.page);
}

static void rebuild(void) {
    n8_model_t keep = ui.cur;
    build();
    n8_ui_set_stations(s_stations, s_station_count);
    n8_ui_update(&keep);
    show_page(N8_PAGE_SETTINGS);
}

void n8_ui_init(const n8_ui_config_t *cfg, const n8_ui_callbacks_t *cb) {
    memset(&ui, 0, sizeof ui);
    ui.cfg = *cfg;
    if (cb) ui.cb = *cb;
    ui.page = N8_PAGE_RADIO;
    ui.set_cat = N8_SET_HOME;
    build();
}

/* ------------------------------------------------------------------ Zustand anzeigen */

static void fmt_dur(char *b, size_t n, uint32_t ms) {
    uint32_t s = ms / 1000;
    if (s >= 3600) snprintf(b, n, "%lu:%02lu:%02lu", (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60), (unsigned long)(s % 60));
    else snprintf(b, n, "%lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
}

static const char *bat_icon(int p) {
    return p >= 88 ? N8_ICON_BAT_FULL : p >= 63 ? N8_ICON_BAT_3 : p >= 38 ? N8_ICON_BAT_2 : p >= 13 ? N8_ICON_BAT_1 : N8_ICON_BAT_0;
}

void n8_ui_update(const n8_model_t *m) {
    n8_model_t *c = &ui.cur;
    bool all = !ui.have_cur;
    bool notes = all || m->wifi != c->wifi;
    const n8_skin_t *s = ui.look.skin;
    char b[64];

    /* Verbindung */
    if (all || m->net != c->net) {
        static const char *t[] = {"Getrennt", "Verbinde …", "Verbunden", "Fehler"};
        static const uint32_t col[] = {N8_GREY, N8_AMBER, N8_GREEN, N8_RED};
        if (ui.st_net) {
            set_text(ui.st_net, t[m->net]);
            lv_obj_set_style_bg_color(ui.st_dot_net, lv_color_hex(col[m->net]), 0);
        }
    }
    if (all || strcmp(m->room, c->room) || m->stations != c->stations) {
        if (ui.st_room) set_text(ui.st_room, m->room[0] ? m->room : "–");
        snprintf(b, sizeof b, "%u", m->stations);
        if (ui.st_count) set_text(ui.st_count, b);
        /* Raumname in Großbuchstaben mit Pfeil wie im Client */
        char up[40];
        size_t i = 0;
        for (; m->room[i] && i < sizeof(up) - 1; i++) {
            char ch = m->room[i];
            up[i] = (ch >= 'a' && ch <= 'z') ? (char)(ch - 32) : ch;
        }
        up[i] = 0;
        set_text(ui.room, i ? up : "–");
        snprintf(b, sizeof b, "%u ST", m->stations);
        set_text(ui.count, b);
    }
    if (all || m->wifi != c->wifi || m->wifi_rssi_bars != c->wifi_rssi_bars) set_wifi(m->wifi, m->wifi_rssi_bars);
    if (all || m->wifi != c->wifi || m->wifi_rssi / 3 != c->wifi_rssi / 3) set_sig_text(m->wifi, m->wifi_rssi);
    /* LEDs */
    if (all || m->rx != c->rx || m->tx != c->tx || m->net != c->net || m->bt != c->bt) {
        set_led(0, m->rx, N8_RX);
        set_led(1, m->tx, N8_TX);
        set_led(2, m->net == N8_NET_ONLINE || m->net == N8_NET_CONNECTING,
                m->net == N8_NET_ONLINE ? N8_GREEN : N8_AMBER);
        set_led(3, m->bt, N8_GREEN);
    }
    if (all || strcmp(m->clock, c->clock)) {
        set_text(ui.clock, m->clock[0] ? m->clock : "--:--");
        if (s->segment) lv_obj_set_style_text_font(ui.clock, ui.m.big ? &n8_seg_20 : &n8_seg_16, 0);
    }
    if (all || m->battery != c->battery || m->charging != c->charging) {
        if (m->battery >= 0) {
            snprintf(b, sizeof b, "%d%%", m->battery);
            set_text(ui.bat, b);
            set_text(ui.bat_icon, bat_icon(m->battery));
            set_color(ui.bat_icon, m->battery < 15 ? lv_color_hex(N8_RED) : lv_obj_get_style_text_color(ui.bat, 0));
        }
    }

    /* Display: Sprecher oder Senden */
    bool active = m->rx || m->tx;
    lv_color_t rx_text = ui.cfg.monochrome ? lv_color_black() : n8_rgb(s->light_lcd ? 0xFF0B4F9E : 0xFF8CC4FF);
    lv_color_t tx_text = ui.cfg.monochrome ? lv_color_black() : n8_rgb(s->light_lcd ? 0xFF8E0D72 : 0xFFFF7AE4);
    if (all || m->rx != c->rx || m->tx != c->tx || strcmp(m->callsign, c->callsign) || strcmp(m->info, c->info) ||
        strcmp(m->last, c->last)) {
        if (active) {
            set_text(ui.arrow, m->tx ? N8_ICON_CARET_UP : N8_ICON_CARET_DOWN);
            set_color(ui.arrow, m->tx ? tx_text : rx_text);
            set_text(ui.call, m->callsign);
            set_color(ui.call, n8_rgb(s->bright));
            set_text(ui.info, m->tx ? "Du sendest" : m->info);
        } else {
            set_text(ui.arrow, "");
            set_text(ui.call, m->net == N8_NET_ONLINE ? "BEREIT" : (m->net == N8_NET_CONNECTING ? "VERBINDE" : "OFFLINE"));
            set_color(ui.call, alpha_on(n8_rgb(s->text), n8_rgb(s->lcd_bottom), 150));
            set_text(ui.info, m->last[0] ? m->last : "Noch nichts gehört");
            set_text(ui.timer, "");
        }
    }
    if (active && (all || m->talk_ms / 1000 != c->talk_ms / 1000 || m->rx != c->rx || m->tx != c->tx)) {
        fmt_dur(b, sizeof b, m->talk_ms);
        set_text(ui.timer, b);
    }
    set_level(active ? (m->level * ui.m.seg_n + 50) / 100 : 0);
    /* PTT leuchtet im Takt der Stimme */
    if (ui.ptt && !ui.cfg.monochrome) {
        int glow = active ? m->level / 10 : 0;
        if (all || glow != ui.ptt_glow) {
            ui.ptt_glow = glow;
            lv_obj_set_style_shadow_spread(ui.ptt, glow, 0);
            lv_obj_set_style_shadow_opa(ui.ptt, active ? 170 : 110, 0);
        }
    }
    if (ui.scope) n8_scope_set(m->tx ? N8_SCOPE_TX : (m->rx ? N8_SCOPE_RX : N8_SCOPE_IDLE), active ? m->level : 0);

    /* PTT und Betriebsart */
    if (all || m->tx != c->tx || m->mode != c->mode) {
        if (ui.ptt_hint && !ui.cfg.monochrome) {
            lv_obj_set_style_bg_color(ui.ptt_hint, m->tx ? lv_color_hex(N8_TX) : lv_color_black(), 0);
            lv_obj_set_style_bg_opa(ui.ptt_hint, m->tx ? 220 : 120, 0);
        }
        style_ptt(m->tx, m->mode);
        style_chip(m->mode);
        ui.ptt_tx = m->tx;
    }
    if (all || m->unread != c->unread) update_badge(m->unread);
    if (ui.chat_title && (all || m->unread != c->unread)) {
        if (m->unread) snprintf(b, sizeof b, "%u neu", m->unread);
        else b[0] = 0;
        set_text(ui.chat_title, b);
    }

    *c = *m;
    if (ui.page == N8_PAGE_CHAT) c->unread = 0;
    ui.have_cur = true;
    if (notes) refresh_notes();
}

void n8_ui_set_keyboard(bool present) {
    if (ui.cfg.has_keyboard == present) return;
    ui.cfg.has_keyboard = present;
    n8_model_t keep = ui.cur;
    n8_page_t p = ui.page;
    build();
    n8_ui_set_stations(s_stations, s_station_count);
    n8_ui_update(&keep);
    show_page(p);
}

void n8_ui_show_page(n8_page_t page) { show_page(page); }
n8_page_t n8_ui_page(void) { return ui.page; }
n8_layout_t n8_ui_layout(void) { return ui.layout; }
const n8_ui_config_t *n8_ui_config(void) { return &ui.cfg; }
lv_group_t *n8_ui_group(void) { return ui.group; }

void n8_ui_set_ptt_visual(bool tx) {
    if (!ui.ptt) return;
    style_ptt(tx, ui.cur.mode);
}

void n8_ui_scope_push(const int16_t *pcm, int n) { n8_scope_push(pcm, n); }
