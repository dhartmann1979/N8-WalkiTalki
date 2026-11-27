// Geräte-Schicht: alles, was sich zwischen den Geräten unterscheidet (Display, Touch, Tastatur,
// Trackball/Drehgeber, Tasten, Akku, Helligkeit). Je Gerät gibt es eine Datei board_<gerät>.cpp,
// ausgewählt über das Build-Flag BOARD_<GERÄT> in platformio.ini.
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    const char *name;       /* z. B. „T-Deck Plus“ */
    uint16_t width, height; /* Displaygröße in der genutzten Ausrichtung */
    bool has_touch;
    bool has_keyboard;      /* Tastatur gefunden */
    bool has_ptt_key;       /* Taste am Gerät, die als PTT dient */
    bool has_battery;
    bool monochrome;        /* E-Paper */
} board_info_t;

/* Hardware einschalten, LVGL-Display und Eingabegeräte anlegen. lv_init() muss vorher laufen. */
void board_init(board_info_t *info);

/* Regelmäßig aus loop() aufrufen (Tastatur prüfen usw.). */
void board_loop(void);

/* Ist die Tastatur (noch) angeschlossen? Wird alle paar Sekunden abgefragt. */
bool board_keyboard_present(void);

/* Akkustand 0..100 oder -1, wenn kein Akku. */
int board_battery_percent(void);

/* Helligkeit 0..100 */
void board_set_brightness(uint8_t percent);
