// Demo-Betrieb: füllt die Oberfläche mit Beispiel-Stationen, Durchgängen und Chat,
// solange die FRN-Verbindung (Schritt 2) noch nicht eingebaut ist.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "../ui/n8_model.h"

#ifdef __cplusplus
extern "C" {
#endif

void demo_init(n8_model_t *m);
/* Ruft man regelmäßig (z. B. alle 20 ms) auf; aktualisiert Sprecher, Pegel, Laufzeit und Chat. */
void demo_tick(n8_model_t *m, uint32_t now_ms);
void demo_ptt(n8_model_t *m, bool pressed, uint32_t now_ms);
const n8_station_t *demo_stations(int *count);

#ifdef __cplusplus
}
#endif
