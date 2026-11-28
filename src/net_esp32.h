// WLAN, NTP und FRN-Verbindung auf dem ESP32 (eigener Task)
#pragma once

void net_start(void);
void net_set_wifi(const char *ssid, const char *pass);
void net_scan(void);
/* Ergebnis der WLAN-Suche; -1 = noch nicht fertig */
int net_scan_result(char (*list)[33], int max);
