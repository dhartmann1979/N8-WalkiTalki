// Der GSM-Codec muss bit-genau dasselbe liefern wie libgsm im N8-Client und bei den anderen FRN-Clients.
// Referenzdaten: test/fixtures (aus dem N8-Client, erzeugt mit libgsm, WAV49).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "../src/frn/frn_gsm.h"
#include "test.h"

static uint8_t *read_file(const char *dir, const char *name, size_t *len) {
    char p[512];
    snprintf(p, sizeof p, "%s/%s", dir, name);
    FILE *f = fopen(p, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    *len = (size_t)ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc(*len);
    if (fread(b, 1, *len, f) != *len) { free(b); b = NULL; }
    fclose(f);
    return b;
}

void test_gsm(const char *fixtures) {
    size_t n_pcm, n_ref, n_dec;
    int16_t *pcm = (int16_t *)read_file(fixtures, "in.pcm", &n_pcm);
    uint8_t *ref = read_file(fixtures, "libgsm_wav49.gsm", &n_ref);
    int16_t *ref_dec = (int16_t *)read_file(fixtures, "libgsm_decoded.pcm", &n_dec);
    CHECK(pcm && ref && ref_dec, "Referenzdaten lesen");
    if (!pcm || !ref || !ref_dec) return;
    int packets = (int)(n_pcm / 2 / FRN_PACKET_SAMPLES);
    CHECK(packets == 15 && n_ref == (size_t)packets * FRN_PACKET_BYTES, "15 Pakete à 325 Byte");

    frn_gsm_t *g = frn_gsm_create();
    int bad = -1;
    uint8_t out[FRN_PACKET_BYTES];
    for (int p = 0; p < packets && bad < 0; p++) {
        frn_gsm_encode(g, pcm + p * FRN_PACKET_SAMPLES, out);
        if (memcmp(out, ref + p * FRN_PACKET_BYTES, FRN_PACKET_BYTES)) bad = p;
    }
    CHECK(bad < 0, "Kodierer = libgsm (WAV49), Byte für Byte");

    int16_t dec[FRN_PACKET_SAMPLES];
    bad = -1;
    for (int p = 0; p < packets && bad < 0; p++) {
        if (frn_gsm_decode(g, ref + p * FRN_PACKET_BYTES, dec) != 0) bad = p;
        else if (memcmp(dec, ref_dec + p * FRN_PACKET_SAMPLES, sizeof dec)) bad = p;
    }
    CHECK(bad < 0, "Dekodierer = libgsm (WAV49), Sample für Sample");
    frn_gsm_destroy(g);
    free(pcm);
    free(ref);
    free(ref_dec);
}
