// Siehe n8_scope.h
#include "n8_scope.h"

#include <math.h>
#include <string.h>

#define PTS 64          /* Punkte der Kurve */
#define FRAME_MS 33     /* ~30 Bilder/s, nur solange sich etwas bewegt */
#define REAL_MS 150     /* so lange gelten echte Samples als aktuell */

static struct {
    lv_obj_t *obj;
    lv_timer_t *timer;
    n8_scope_style_t st;
    n8_scope_state_t state;
    uint8_t level;
    int8_t pts[PTS];       /* -100 … 100 */
    int16_t real[PTS];
    uint32_t real_at;
    bool have_real;
    bool flat_drawn;
} sc;

static void synth(uint32_t t) {
    if (sc.state == N8_SCOPE_IDLE) {
        memset(sc.pts, 0, sizeof sc.pts);
        return;
    }
    /* Sprachähnliche Kurve: zwei Töne und etwas „Rauheit“, Hüllkurve aus dem Pegel */
    float amp = sc.level / 100.0f * 0.85f;
    float ph = t / 1000.0f;
    for (int i = 0; i < PTS; i++) {
        float x = (float)i / PTS;
        float env = 0.75f + 0.25f * sinf(6.2832f * (x * 0.7f + ph * 0.9f));
        float v = 0.62f * sinf(6.2832f * (x * 3.0f - ph * 2.1f)) + 0.28f * sinf(6.2832f * (x * 7.3f - ph * 3.7f)) +
                  0.10f * sinf(6.2832f * (x * 17.0f + ph * 5.3f));
        int s = (int)(v * env * amp * 100.0f);
        sc.pts[i] = (int8_t)(s > 100 ? 100 : (s < -100 ? -100 : s));
    }
}

static void from_real(void) {
    /* Etwas verstärken, Sprache nutzt den Bereich selten voll aus */
    for (int i = 0; i < PTS; i++) {
        int s = sc.real[i] * 250 / 32768;
        sc.pts[i] = (int8_t)(s > 100 ? 100 : (s < -100 ? -100 : s));
    }
}

static void draw_cb(lv_event_t *e) {
    lv_obj_t *o = lv_event_get_target(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_content_coords(o, &a);
    int32_t w = lv_area_get_width(&a), h = lv_area_get_height(&a);
    if (w < 8 || h < 8) return;
    int32_t cy = a.y1 + h / 2;

    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.color = sc.st.grid;
    d.width = 1;

    /* Raster: 8 × 6 Teilungen, Mittellinien kräftiger, kleine Striche auf den Achsen */
    for (int i = 1; i < 8; i++) {
        int32_t x = a.x1 + w * i / 8;
        d.opa = i == 4 ? 90 : 40;
        d.p1.x = x; d.p1.y = a.y1;
        d.p2.x = x; d.p2.y = a.y2;
        lv_draw_line(layer, &d);
    }
    for (int i = 1; i < 6; i++) {
        int32_t y = a.y1 + h * i / 6;
        d.opa = i == 3 ? 90 : 40;
        d.p1.x = a.x1; d.p1.y = y;
        d.p2.x = a.x2; d.p2.y = y;
        lv_draw_line(layer, &d);
    }
    d.opa = 90;
    for (int i = 1; i < 40; i++) {
        int32_t x = a.x1 + w * i / 40;
        d.p1.x = x; d.p1.y = cy - 2;
        d.p2.x = x; d.p2.y = cy + 2;
        lv_draw_line(layer, &d);
    }

    /* Kurve: breiter, schwacher Schein und darüber die scharfe Linie */
    lv_color_t c = sc.state == N8_SCOPE_TX ? sc.st.tx : (sc.state == N8_SCOPE_RX ? sc.st.rx : sc.st.idle);
    int32_t amp = h / 2 - 3;
    for (int pass = 0; pass < 2; pass++) {
        d.color = c;
        d.width = pass == 0 ? 5 : 2;
        d.opa = pass == 0 ? (sc.state == N8_SCOPE_IDLE ? 30 : 60) : (sc.state == N8_SCOPE_IDLE ? 150 : LV_OPA_COVER);
        d.round_start = d.round_end = 1;
        for (int i = 0; i + 1 < PTS; i++) {
            d.p1.x = a.x1 + w * i / (PTS - 1);
            d.p1.y = cy - amp * sc.pts[i] / 100;
            d.p2.x = a.x1 + w * (i + 1) / (PTS - 1);
            d.p2.y = cy - amp * sc.pts[i + 1] / 100;
            lv_draw_line(layer, &d);
        }
        if (!sc.st.animate) break;  /* E-Paper: nur die scharfe Linie */
    }
}

static void tick_cb(lv_timer_t *t) {
    (void)t;
    if (!sc.obj) return;
    uint32_t now = lv_tick_get();
    bool real = sc.have_real && lv_tick_elaps(sc.real_at) < REAL_MS;
    if (sc.state == N8_SCOPE_IDLE && !real) {
        /* Ruhe: einmal die flache Linie zeichnen, danach nichts mehr tun */
        if (!sc.flat_drawn) {
            synth(now);
            lv_obj_invalidate(sc.obj);
            sc.flat_drawn = true;
        }
        return;
    }
    sc.flat_drawn = false;
    if (real) from_real();
    else synth(now);
    lv_obj_invalidate(sc.obj);
}

static void delete_cb(lv_event_t *e) {
    (void)e;
    if (sc.timer) lv_timer_delete(sc.timer);
    sc.timer = NULL;
    sc.obj = NULL;
}

lv_obj_t *n8_scope_create(lv_obj_t *parent, const n8_scope_style_t *style) {
    if (sc.obj) lv_obj_delete(sc.obj);
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(o, draw_cb, LV_EVENT_DRAW_MAIN_END, NULL);
    lv_obj_add_event_cb(o, delete_cb, LV_EVENT_DELETE, NULL);
    sc.obj = o;
    sc.st = *style;
    sc.flat_drawn = false;
    memset(sc.pts, 0, sizeof sc.pts);
    synth(lv_tick_get());
    if (sc.st.animate) sc.timer = lv_timer_create(tick_cb, FRAME_MS, NULL);
    return o;
}

void n8_scope_set(n8_scope_state_t state, uint8_t level) {
    bool changed = state != sc.state;
    sc.state = state;
    sc.level = level;
    if (!sc.obj) return;
    if (changed) {
        synth(lv_tick_get());
        lv_obj_invalidate(sc.obj);
    }
}

void n8_scope_push(const int16_t *pcm, int n) {
    if (n <= 0) return;
    for (int i = 0; i < PTS; i++) sc.real[i] = pcm[(long)i * n / PTS];
    sc.real_at = lv_tick_get();
    sc.have_real = true;
}
