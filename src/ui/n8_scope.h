// Oszilloskop hinter der PTT-Taste: Raster wie auf einem Messgerät und eine Kurve, die beim
// Empfangen und Senden mitläuft. Kommen echte Samples (n8_scope_push), zeigt sie diese, sonst
// eine aus dem Pegel errechnete Kurve. Im Ruhezustand wird nichts nachgezeichnet.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "lvgl.h"

typedef enum { N8_SCOPE_IDLE, N8_SCOPE_RX, N8_SCOPE_TX } n8_scope_state_t;

typedef struct {
    lv_color_t grid, idle, rx, tx;
    bool animate;  /* false bei E-Paper */
} n8_scope_style_t;

lv_obj_t *n8_scope_create(lv_obj_t *parent, const n8_scope_style_t *style);
void n8_scope_set(n8_scope_state_t state, uint8_t level);
/* Echte Samples (8 kHz, mono) anzeigen, z. B. was gerade gespielt oder aufgenommen wird */
void n8_scope_push(const int16_t *pcm, int n);
