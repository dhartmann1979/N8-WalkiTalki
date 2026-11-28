// Ton am T-Deck Pro (Ausführung mit Lautsprecher):
//   Lautsprecher: PCM5102A an I2S1 (BCK 7, LRCK 9, DOUT 8), 16 kHz – aus 8 kHz hochgerechnet
//   Mikrofon:     PDM-Mikrofon an I2S0 (CLK 18, DATA 17), 16 kHz – auf 8 kHz heruntergerechnet
// Bei der Ausführung mit 4G-Modem sind 7/8/9 mit dem Modem belegt; dort gibt es keinen Lautsprecher.
#if defined(BOARD_TDECK_PRO)

#include <Arduino.h>

#include "audio_common.h"
#include "audio_pdm.h"
#include "board.h"

#define PIN_SPK_BCK  7
#define PIN_SPK_LRCK 9
#define PIN_SPK_DOUT 8
#define PIN_MIC_CLK  18
#define PIN_MIC_DATA 17

int board_audio_raw_rate(void) { return 0; }
int board_audio_mic_quality(void) { return -1; }
void board_audio_mic_quality_reset(void) {}
int board_audio_mic_clock(int set) {
    (void)set;
    return -1;
}
void board_audio_mic_info(char *buf, int n) { snprintf(buf, n, "%s", board_audio_has_mic() ? "PDM · 16 kHz → 8 kHz" : "keins"); }

bool board_audio_init(void) {
    static const audio_pdm_pins_t p = {PIN_SPK_BCK, PIN_SPK_LRCK, PIN_SPK_DOUT, PIN_MIC_CLK, PIN_MIC_DATA};
    return audio_pdm_init(&p, "PCM5102A");
}

#endif  // BOARD_TDECK_PRO
