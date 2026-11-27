// N8 Theme für LVGL – dieselben Farbprofile und Funkgerät-Designs wie der N8-Client
// (lib/theme/n8_theme.dart und lib/theme/radio_skins.dart dort).
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Farben als 0xAARRGGBB wie in Flutter. */
typedef struct {
    const char *key, *name;
    uint32_t accent, accent2, background, glow1, glow2, glow3, text, panel;
} n8_preset_t;

typedef enum { N8_TEX_NONE, N8_TEX_BRUSHED, N8_TEX_RUBBER, N8_TEX_WOOD } n8_texture_t;

typedef struct {
    const char *id, *name, *note;
    uint32_t body_top, body_bottom, body_border, label;
    uint32_t badge_top, badge_bottom, badge_text;
    uint8_t radius;
    n8_texture_t texture;
    uint32_t screw;
    uint32_t lcd_top, lcd_bottom, lcd_border;
    uint32_t text, bright, accent, glow;
    uint8_t scan;     /* Deckkraft der Rasterzeilen 0..255 */
    bool segment;     /* 7-Segment-Ziffern für Uhr und Laufzeit */
    bool light_lcd;   /* helles Display, dunkle Schrift */
    bool light_body;  /* helles Gehäuse */
} n8_skin_t;

#define N8_PRESET_COUNT 7
#define N8_SKIN_COUNT 7

extern const n8_preset_t n8_presets[N8_PRESET_COUNT];
extern const n8_skin_t n8_skins[N8_SKIN_COUNT];

/* Statusfarben wie in app.css / n8-header.css. */
#define N8_GREEN  0x30D158
#define N8_AMBER  0xFFD60A
#define N8_ORANGE 0xFF9F0A
#define N8_RED    0xFF453A
#define N8_BLUE   0x0A84FF
#define N8_VIOLET 0xBF5AF2
#define N8_GREY   0x8E8E93
/* Signalfarben: Empfang blau, Senden magenta (wie im N8-Client). */
#define N8_RX     0x3D9BFF
#define N8_TX     0xFF2DD1

/* Aktuelles Erscheinungsbild, aus Profil und Design abgeleitet. */
typedef struct {
    const n8_preset_t *preset;
    const n8_skin_t *skin;
    bool light;
    lv_color_t accent, accent2, text, text_dim, text_faint, bg, bg_glow;
    lv_color_t glass, glass_border, header, strip, popup, input;
    lv_opa_t glass_opa, glass_border_opa, header_opa, strip_opa, input_opa;
} n8_look_t;

/* Liefert den Index zu einem Schlüssel (oder 0). */
int n8_preset_index(const char *key);
int n8_skin_index(const char *id);

void n8_look_build(n8_look_t *look, int preset, int skin);

/* Hilfen */
static inline lv_color_t n8_rgb(uint32_t argb) { return lv_color_hex(argb & 0xFFFFFF); }
static inline lv_opa_t n8_alpha(uint32_t argb) { return (lv_opa_t)(argb >> 24); }

#ifdef __cplusplus
}
#endif
