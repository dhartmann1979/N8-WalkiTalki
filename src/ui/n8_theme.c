// Farbprofile und Funkgerät-Designs – 1:1 aus dem N8-Client übernommen.
#include "n8_theme.h"

#include <string.h>

const n8_preset_t n8_presets[N8_PRESET_COUNT] = {
    {"n8", "N8 Night", 0xFF5AC8FA, 0xFF9BD8FF, 0xFF070B17, 0xFF0A84FF, 0xFFBF5AF2, 0xFF30D158, 0xFFF5F7FB, 0xFFFFFFFF},
    {"ocean", "Ocean", 0xFF22D3EE, 0xFF99F6E4, 0xFF04121C, 0xFF0EA5E9, 0xFF14B8A6, 0xFF3B82F6, 0xFFEFFBFA, 0xFFE6FFFB},
    {"aurora", "Aurora", 0xFF34D399, 0xFFBEF264, 0xFF04130E, 0xFF10B981, 0xFF22D3EE, 0xFFA3E635, 0xFFF0FDF4, 0xFFECFDF5},
    {"ember", "Ember", 0xFFFB923C, 0xFFFDE68A, 0xFF140906, 0xFFF97316, 0xFFEF4444, 0xFFFACC15, 0xFFFFF7ED, 0xFFFFF1E6},
    {"violet", "Violet", 0xFFC084FC, 0xFFF0ABFC, 0xFF0D0918, 0xFF8B5CF6, 0xFFEC4899, 0xFF6366F1, 0xFFFAF5FF, 0xFFF5ECFF},
    {"graphite", "Graphite", 0xFFA3B1C6, 0xFFE2E8F0, 0xFF0B0C0F, 0xFF64748B, 0xFF475569, 0xFF94A3B8, 0xFFF1F5F9, 0xFFFFFFFF},
    {"daylight", "Daylight", 0xFF0A6FD6, 0xFF5E5CE6, 0xFFEEF3F9, 0xFF7CC4FF, 0xFFD6B4FF, 0xFF9DE8B6, 0xFF152235, 0xFFFFFFFF},
};

const n8_skin_t n8_skins[N8_SKIN_COUNT] = {
    {.id = "n8", .name = "N8 Nacht", .note = "Glas-Optik der N8-Portale, cyanfarbenes Display",
     .body_top = 0xEB2A3042, .body_bottom = 0xF5141824, .body_border = 0x1AFFFFFF, .label = 0x9EFFFFFF,
     .badge_top = 0xFF5AC8FA, .badge_bottom = 0xFF2A8BD8, .badge_text = 0xFF0B1224, .radius = 22,
     .texture = N8_TEX_NONE, .screw = 0xFF8A919C,
     .lcd_top = 0xFF0A1A24, .lcd_bottom = 0xFF07121B, .lcd_border = 0x405AC8FA,
     .text = 0xFFCFEFFF, .bright = 0xFFF4FBFF, .accent = 0xFF8FDCFF, .glow = 0x295AC8FA, .scan = 6},
    {.id = "amber", .name = "Bernstein-LCD", .note = "Klassisches Funkgerät mit orange beleuchtetem Display",
     .body_top = 0xFF2E2F33, .body_bottom = 0xFF151618, .body_border = 0x22FFFFFF, .label = 0xFFB9BCC2,
     .badge_top = 0xFFFFB74D, .badge_bottom = 0xFFE68A1E, .badge_text = 0xFF231200, .radius = 22,
     .texture = N8_TEX_RUBBER, .screw = 0xFF8A919C,
     .lcd_top = 0xFFFFB955, .lcd_bottom = 0xFFF29A2E, .lcd_border = 0xFF1A1206,
     .text = 0xFF3A1F00, .bright = 0xFF1C0E00, .accent = 0xFF5A3000, .glow = 0x55FFF3D6,
     .segment = true, .light_lcd = true},
    {.id = "green", .name = "Grün-LCD", .note = "Handfunkgerät mit grün hinterleuchtetem Display",
     .body_top = 0xFF26282A, .body_bottom = 0xFF101112, .body_border = 0x1FFFFFFF, .label = 0xFFA9AFB6,
     .badge_top = 0xFF9CCC65, .badge_bottom = 0xFF689F38, .badge_text = 0xFF0E1E05, .radius = 22,
     .texture = N8_TEX_RUBBER, .screw = 0xFF8A919C,
     .lcd_top = 0xFFCDE7A8, .lcd_bottom = 0xFF9FCB69, .lcd_border = 0xFF151A10,
     .text = 0xFF1F3B0C, .bright = 0xFF0F2405, .accent = 0xFF2F5E14, .glow = 0x44F4FFE6,
     .segment = true, .light_lcd = true},
    {.id = "oled", .name = "OLED Schwarz", .note = "Tiefschwarzes Display, gestochen scharfe Schrift",
     .body_top = 0xFF1D1E21, .body_bottom = 0xFF0B0B0D, .body_border = 0x26FFFFFF, .label = 0xFF9EA4AD,
     .badge_top = 0xFFE6E9EE, .badge_bottom = 0xFFAEB4BD, .badge_text = 0xFF0B0B0D, .radius = 18,
     .texture = N8_TEX_BRUSHED, .screw = 0xFF8A919C,
     .lcd_top = 0xFF000000, .lcd_bottom = 0xFF040507, .lcd_border = 0x33FFFFFF,
     .text = 0xFFDCE3EA, .bright = 0xFFFFFFFF, .accent = 0xFF7FD3FF, .glow = 0x00000000},
    {.id = "field", .name = "Feldfunk Oliv", .note = "Olivgrünes Gehäuse, Phosphor-Display mit Rasterzeilen",
     .body_top = 0xFF4E5624, .body_bottom = 0xFF2D3313, .body_border = 0xFF6E7836, .label = 0xFFDDE2C2,
     .badge_top = 0xFFC8CFA0, .badge_bottom = 0xFF8E9862, .badge_text = 0xFF1E230B, .radius = 14,
     .texture = N8_TEX_RUBBER, .screw = 0xFFB8BE9C,
     .lcd_top = 0xFF071A0C, .lcd_bottom = 0xFF031106, .lcd_border = 0xFF1C2A12,
     .text = 0xFF7CFC8E, .bright = 0xFFC0FFC8, .accent = 0xFF4FE07D, .glow = 0x2E4FE07D, .scan = 18,
     .segment = true},
    {.id = "arctic", .name = "Arktis Weiß", .note = "Helles Gehäuse und blau-graues Display",
     .body_top = 0xFFEDF1F5, .body_bottom = 0xFFC7D0DA, .body_border = 0xFFAEB8C4, .label = 0xFF3D4958,
     .badge_top = 0xFF2E7DD1, .badge_bottom = 0xFF1B5FA8, .badge_text = 0xFFFFFFFF, .radius = 22,
     .texture = N8_TEX_BRUSHED, .screw = 0xFF8C97A5,
     .lcd_top = 0xFFE3EDF4, .lcd_bottom = 0xFFC9DAE6, .lcd_border = 0xFF7E8C9C,
     .text = 0xFF223344, .bright = 0xFF0B1826, .accent = 0xFF1E6FB8, .glow = 0x66FFFFFF,
     .light_lcd = true, .light_body = true},
    {.id = "nixie", .name = "Röhre & Holz", .note = "Nussbaum-Gehäuse und orange glühende Anzeige",
     .body_top = 0xFF6B4329, .body_bottom = 0xFF3B2414, .body_border = 0xFF8A5D3B, .label = 0xFFF1D9B5,
     .badge_top = 0xFFD9B26C, .badge_bottom = 0xFF9C7433, .badge_text = 0xFF2A1A08, .radius = 16,
     .texture = N8_TEX_WOOD, .screw = 0xFFD2B48C,
     .lcd_top = 0xFF140905, .lcd_bottom = 0xFF0A0402, .lcd_border = 0xFF4A2E1A,
     .text = 0xFFFFA455, .bright = 0xFFFFCB94, .accent = 0xFFFF8A2A, .glow = 0x33FF8A2A, .scan = 8,
     .segment = true},
};

int n8_preset_index(const char *key) {
    for (int i = 0; key && i < N8_PRESET_COUNT; i++)
        if (strcmp(n8_presets[i].key, key) == 0) return i;
    return 0;
}

int n8_skin_index(const char *id) {
    for (int i = 0; id && i < N8_SKIN_COUNT; i++)
        if (strcmp(n8_skins[i].id, id) == 0) return i;
    return 0;
}

static uint32_t luminance(uint32_t c) {
    return (((c >> 16) & 0xFF) * 299 + ((c >> 8) & 0xFF) * 587 + (c & 0xFF) * 114) / 1000;
}

void n8_look_build(n8_look_t *l, int preset, int skin) {
    if (preset < 0 || preset >= N8_PRESET_COUNT) preset = 0;
    if (skin < 0 || skin >= N8_SKIN_COUNT) skin = 0;
    const n8_preset_t *p = &n8_presets[preset];
    l->preset = p;
    l->skin = &n8_skins[skin];
    l->light = luminance(p->background) > 128;
    l->accent = n8_rgb(p->accent);
    l->accent2 = n8_rgb(p->accent2);
    l->text = n8_rgb(p->text);
    l->bg = n8_rgb(p->background);
    l->bg_glow = lv_color_mix(n8_rgb(p->glow1), l->bg, l->light ? 70 : 46);
    l->text_dim = lv_color_mix(l->text, l->bg, l->light ? 168 : 158);
    l->text_faint = lv_color_mix(l->text, l->bg, 107);
    if (l->light) {
        l->glass = lv_color_white();            l->glass_opa = 158;
        l->glass_border = lv_color_hex(0x0B1730); l->glass_border_opa = 31;
        l->header = lv_color_white();           l->header_opa = 189;
        l->strip = lv_color_white();            l->strip_opa = 199;
        l->popup = lv_color_white();
        l->input = lv_color_black();            l->input_opa = 13;
    } else {
        l->glass = lv_color_white();            l->glass_opa = 14;
        l->glass_border = lv_color_white();     l->glass_border_opa = 31;
        l->header = lv_color_hex(0x141A2D);     l->header_opa = 158;
        l->strip = lv_color_hex(0x0C1122);      l->strip_opa = 184;
        l->popup = lv_color_hex(0x12182C);
        l->input = lv_color_black();            l->input_opa = 71;
    }
}
