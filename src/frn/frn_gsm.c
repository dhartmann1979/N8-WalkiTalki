#include "frn_gsm.h"

#include <stdlib.h>

#include "gsm.h"

struct frn_gsm {
    gsm enc, dec;
};

static gsm mk(void) {
    gsm g = gsm_create();
    int one = 1;
    gsm_option(g, GSM_OPT_WAV49, &one);
    return g;
}

frn_gsm_t *frn_gsm_create(void) {
    frn_gsm_t *g = (frn_gsm_t *)calloc(1, sizeof *g);
    if (!g) return NULL;
    g->enc = mk();
    g->dec = mk();
    return g;
}

void frn_gsm_destroy(frn_gsm_t *g) {
    if (!g) return;
    gsm_destroy(g->enc);
    gsm_destroy(g->dec);
    free(g);
}

void frn_gsm_encode(frn_gsm_t *g, const int16_t *pcm, uint8_t *out) {
    /* WAV49: je zwei Rahmen ergeben 65 Byte (33 + 32) */
    for (int f = 0; f < 10; f += 2) {
        uint8_t *o = out + (f / 2) * 65;
        gsm_encode(g->enc, (gsm_signal *)(pcm + f * 160), o);
        gsm_encode(g->enc, (gsm_signal *)(pcm + f * 160 + 160), o + 32);
    }
}

int frn_gsm_decode(frn_gsm_t *g, const uint8_t *in, int16_t *pcm) {
    int err = 0;
    for (int f = 0; f < 10; f += 2) {
        const uint8_t *p = in + (f / 2) * 65;
        err |= gsm_decode(g->dec, (gsm_byte *)p, pcm + f * 160);
        err |= gsm_decode(g->dec, (gsm_byte *)(p + 33), pcm + f * 160 + 160);
    }
    return err ? -1 : 0;
}
