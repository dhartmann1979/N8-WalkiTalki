// I2S-Lautsprecher + PDM-Mikrofon (T-Deck Pro, T-Embed CC1101)
#pragma once

typedef struct {
    int spk_bck, spk_lrck, spk_dout;  /* spk_dout < 0: kein Lautsprecher */
    int mic_clk, mic_data;
} audio_pdm_pins_t;

/* Treiber einrichten und Ton starten; spk_name nur für die Meldung über USB */
bool audio_pdm_init(const audio_pdm_pins_t *p, const char *spk_name);
