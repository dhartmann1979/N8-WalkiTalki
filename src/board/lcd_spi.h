// Kleiner Treiber für SPI-Displays (ILI9341, ST7789, ST7796): Init-Folge senden, Fenster setzen,
// Pixel per DMA übertragen. LVGL zeichnet in zwei Puffer, während der jeweils andere übertragen wird.
#pragma once

#include <stdint.h>

#include <driver/spi_master.h>

#include "lvgl.h"

/* Init-Folge: Befehl, Anzahl Datenbytes (| LCD_DELAY = danach 120 ms warten), Daten …; Ende: LCD_END */
#define LCD_DELAY 0x80
#define LCD_END   0xFF

/* MADCTL-Bits */
#define LCD_MY  0x80
#define LCD_MX  0x40
#define LCD_MV  0x20
#define LCD_BGR 0x08

typedef struct {
    int host;              /* SPI2_HOST / SPI3_HOST */
    int mosi, miso, sck, cs, dc, rst;
    bool init_bus;         /* Bus hier einrichten (sonst schon geschehen) */
    uint32_t hz;
    uint16_t width, height;  /* in der genutzten Ausrichtung */
    uint16_t x_gap, y_gap;   /* Versatz im Speicher des Controllers */
    uint8_t madctl;
    bool invert;
    const uint8_t *init;   /* Folge ohne MADCTL, ohne INVON/INVOFF, ohne DISPON */
    uint16_t buf_lines;
} lcd_spi_cfg_t;

lv_display_t *lcd_spi_init(const lcd_spi_cfg_t *cfg);
/* Bild um cw × 90° im Uhrzeigersinn drehen (0..3). Der Controller dreht selbst
 * (MADCTL), LVGL tauscht die Auflösung und rechnet Touch-Punkte um – kostet keine Rechenzeit. */
void lcd_spi_rotate(uint8_t cw);
