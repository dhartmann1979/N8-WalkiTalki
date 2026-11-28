// FRN-Sprachpakete: 325 Byte GSM 06.10 (WAV49) = 10 Rahmen à 20 ms = 1600 Samples (200 ms, 8 kHz, 16 Bit).
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FRN_PACKET_BYTES   325
#define FRN_PACKET_SAMPLES 1600

typedef struct frn_gsm frn_gsm_t;

frn_gsm_t *frn_gsm_create(void);
void frn_gsm_destroy(frn_gsm_t *g);

/* 1600 Samples → 325 Byte */
void frn_gsm_encode(frn_gsm_t *g, const int16_t *pcm, uint8_t *out);
/* 325 Byte → 1600 Samples; liefert 0 bei Erfolg */
int frn_gsm_decode(frn_gsm_t *g, const uint8_t *in, int16_t *pcm);

#ifdef __cplusplus
}
#endif
