// „Cheap Yellow Display“ (ESP32, ohne PSRAM):
//   CYD 2,8"  ESP32-2432S028R: ILI9341 240×320, resistiver Touch XPT2046 (eigene Pins)
//   CYD 3,5"  ESP32-3248S035C: ST7796 320×480, kapazitiver Touch GT911 (I2C)
// Beide hochkant. Lautsprecher-Anschluss an GPIO 26 (interner DAC, siehe audio_cyd.cpp),
// RGB-LED an 4/16/17 (leuchtet bei LOW), BOOT-Taste (GPIO 0) dient als PTT-Taste.
// Bei Abweichungen (andere Display-Variante) helfen die CYD_*-Schalter in platformio.ini.
#if defined(BOARD_CYD)

#include <Arduino.h>
#include <Wire.h>

#include "board.h"
#include "lcd_spi.h"
#include "lvgl.h"

#define PIN_SPI_MOSI  13
#define PIN_SPI_MISO  12
#define PIN_SPI_SCK   14
#define PIN_TFT_CS    15
#define PIN_TFT_DC    2
#define PIN_LED_R     4
#define PIN_LED_G     16
#define PIN_LED_B     17
#define PIN_BOOT      0
#define BL_CH         0

#if defined(BOARD_CYD28)
#define PIN_TFT_BL    21
#define LCD_W         240
#define LCD_H         320
#define PIN_TP_CLK    25
#define PIN_TP_MOSI   32
#define PIN_TP_MISO   39
#define PIN_TP_CS     33
#define PIN_TP_IRQ    36
#ifndef CYD_MADCTL
#define CYD_MADCTL    (LCD_MX | LCD_BGR)
#endif
#ifndef CYD_INVERT
#define CYD_INVERT    0
#endif
/* Rohwerte des Touch an den Rändern (lassen sich über build_flags anpassen) */
#ifndef CYD_TOUCH_X_MIN
#define CYD_TOUCH_X_MIN 200
#endif
#ifndef CYD_TOUCH_X_MAX
#define CYD_TOUCH_X_MAX 3700
#endif
#ifndef CYD_TOUCH_Y_MIN
#define CYD_TOUCH_Y_MIN 240
#endif
#ifndef CYD_TOUCH_Y_MAX
#define CYD_TOUCH_Y_MAX 3800
#endif
#else  /* BOARD_CYD35 */
#define PIN_TFT_BL    27
#define LCD_W         320
#define LCD_H         480
#define PIN_TP_SDA    33
#define PIN_TP_SCL    32
#define PIN_TP_INT    21
#define PIN_TP_RST    25
#ifndef CYD_MADCTL
#define CYD_MADCTL    (LCD_MX | LCD_BGR)
#endif
#ifndef CYD_INVERT
#define CYD_INVERT    0
#endif
#endif

/* ---------------------------------------------------------------- Display */

#if defined(BOARD_CYD28)
/* ILI9341, Folge nach Adafruit_ILI9341 */
static const uint8_t lcd_init_seq[] = {
    0xEF, 3, 0x03, 0x80, 0x02,
    0xCF, 3, 0x00, 0xC1, 0x30,
    0xED, 4, 0x64, 0x03, 0x12, 0x81,
    0xE8, 3, 0x85, 0x00, 0x78,
    0xCB, 5, 0x39, 0x2C, 0x00, 0x34, 0x02,
    0xF7, 1, 0x20,
    0xEA, 2, 0x00, 0x00,
    0xC0, 1, 0x23,
    0xC1, 1, 0x10,
    0xC5, 2, 0x3E, 0x28,
    0xC7, 1, 0x86,
    0x37, 1, 0x00,
    0xB1, 2, 0x00, 0x18,
    0xB6, 3, 0x08, 0x82, 0x27,
    0xF2, 1, 0x00,
    0x26, 1, 0x01,
    0xE0, 15, 0x0F, 0x31, 0x2B, 0x0C, 0x0E, 0x08, 0x4E, 0xF1, 0x37, 0x07, 0x10, 0x03, 0x0E, 0x09, 0x00,
    0xE1, 15, 0x00, 0x0E, 0x14, 0x03, 0x11, 0x07, 0x31, 0xC1, 0x48, 0x08, 0x0F, 0x0C, 0x31, 0x36, 0x0F,
    LCD_END};
#else
/* ST7796, Folge nach TFT_eSPI */
static const uint8_t lcd_init_seq[] = {
    0x11, 0 | LCD_DELAY,
    0xF0, 1, 0xC3,
    0xF0, 1, 0x96,
    0xB4, 1, 0x01,
    0xB6, 3, 0x80, 0x02, 0x3B,
    0xE8, 8, 0x40, 0x8A, 0x00, 0x00, 0x29, 0x19, 0xA5, 0x33,
    0xC1, 1, 0x06,
    0xC2, 1, 0xA7,
    0xC5, 1 | LCD_DELAY, 0x18,
    0xE0, 14, 0xF0, 0x09, 0x0B, 0x06, 0x04, 0x15, 0x2F, 0x54, 0x42, 0x3C, 0x17, 0x14, 0x18, 0x1B,
    0xE1, 14 | LCD_DELAY, 0xE0, 0x09, 0x0B, 0x06, 0x04, 0x03, 0x2B, 0x43, 0x42, 0x3B, 0x16, 0x14, 0x17, 0x1B,
    0xF0, 1, 0x3C,
    0xF0, 1, 0x69,
    LCD_END};
#endif

void board_set_rotation(uint8_t r) { lcd_spi_rotate(r); }

void board_set_brightness(uint8_t percent) { ledcWrite(BL_CH, percent * 255 / 100); }

/* ---------------------------------------------------------------- Touch */

#if defined(BOARD_CYD28)
/* XPT2046 an eigenen Pins, per Software-SPI (langsam genug für den Chip) */
static uint16_t xpt_cmd(uint8_t cmd) {
    for (int i = 7; i >= 0; i--) {
        digitalWrite(PIN_TP_MOSI, (cmd >> i) & 1);
        digitalWrite(PIN_TP_CLK, HIGH);
        digitalWrite(PIN_TP_CLK, LOW);
    }
    uint16_t v = 0;
    for (int i = 0; i < 16; i++) {
        digitalWrite(PIN_TP_CLK, HIGH);
        v = (v << 1) | digitalRead(PIN_TP_MISO);
        digitalWrite(PIN_TP_CLK, LOW);
    }
    return (v >> 3) & 0x0FFF;  /* 1 Takt „busy“, dann 12 Bit */
}

static bool xpt_read(int *rx, int *ry) {
    digitalWrite(PIN_TP_CS, LOW);
    int z1 = xpt_cmd(0xB1), z2 = xpt_cmd(0xC1);
    int z = z1 + 4095 - z2;
    bool down = z > 400;
    if (down) {
        int sx = 0, sy = 0;
        for (int i = 0; i < 4; i++) {
            sx += xpt_cmd(0xD1);
            sy += xpt_cmd(0x91);
        }
        *rx = sx / 4;
        *ry = sy / 4;
    }
    xpt_cmd(0xD0);  /* Stromsparen, IRQ wieder an */
    digitalWrite(PIN_TP_CS, HIGH);
    return down;
}

static int map_clamp(int v, int a, int b, int n) {
    int r = (v - a) * (n - 1) / (b - a);
    return r < 0 ? 0 : (r > n - 1 ? n - 1 : r);
}

static void touch_read(lv_indev_t *, lv_indev_data_t *data) {
    static int16_t lx, ly;
    int rx, ry;
    data->state = LV_INDEV_STATE_RELEASED;
    if (xpt_read(&rx, &ry)) {
        /* hochkant: x folgt dem Y-Rohwert (umgekehrt), y dem X-Rohwert */
        lx = map_clamp(4095 - ry, 4095 - CYD_TOUCH_Y_MAX, 4095 - CYD_TOUCH_Y_MIN, LCD_W);
        ly = map_clamp(rx, CYD_TOUCH_X_MIN, CYD_TOUCH_X_MAX, LCD_H);
        data->state = LV_INDEV_STATE_PRESSED;
    }
    data->point.x = lx;
    data->point.y = ly;
}

static bool touch_init(void) {
    pinMode(PIN_TP_CLK, OUTPUT);
    pinMode(PIN_TP_MOSI, OUTPUT);
    pinMode(PIN_TP_CS, OUTPUT);
    pinMode(PIN_TP_MISO, INPUT);
    pinMode(PIN_TP_IRQ, INPUT);
    digitalWrite(PIN_TP_CS, HIGH);
    digitalWrite(PIN_TP_CLK, LOW);
    return true;
}
#else
/* GT911 an I2C */
static uint8_t gt_addr;

static bool gt_read(uint16_t reg, uint8_t *buf, size_t n) {
    Wire.beginTransmission(gt_addr);
    Wire.write(reg >> 8);
    Wire.write(reg & 0xFF);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((int)gt_addr, (int)n) != (int)n) return false;
    for (size_t i = 0; i < n; i++) buf[i] = Wire.read();
    return true;
}

static void gt_write(uint16_t reg, uint8_t v) {
    Wire.beginTransmission(gt_addr);
    Wire.write(reg >> 8);
    Wire.write(reg & 0xFF);
    Wire.write(v);
    Wire.endTransmission();
}

static void touch_read(lv_indev_t *, lv_indev_data_t *data) {
    static int16_t lx, ly;
    static bool down;
    uint8_t st = 0;
    /* ohne neue Daten letzten Zustand behalten, sonst erkennt LVGL kein Wischen */
    if (gt_read(0x814E, &st, 1) && (st & 0x80)) {
        down = false;
        if ((st & 0x0F) > 0) {
            uint8_t p[4];
            if (gt_read(0x8150, p, 4)) {
                lx = p[0] | (p[1] << 8);
                ly = p[2] | (p[3] << 8);
#if defined(CYD_TOUCH_INV_X)
                lx = LCD_W - 1 - lx;
#endif
#if defined(CYD_TOUCH_INV_Y)
                ly = LCD_H - 1 - ly;
#endif
                if (lx >= LCD_W) lx = LCD_W - 1;
                if (ly >= LCD_H) ly = LCD_H - 1;
                down = true;
            }
        }
        gt_write(0x814E, 0);
    }
    data->state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    data->point.x = lx;
    data->point.y = ly;
}

static bool touch_init(void) {
    /* Reset; INT während des Resets LOW wählt die Adresse 0x5D */
    pinMode(PIN_TP_RST, OUTPUT);
    pinMode(PIN_TP_INT, OUTPUT);
    digitalWrite(PIN_TP_INT, LOW);
    digitalWrite(PIN_TP_RST, LOW);
    delay(10);
    digitalWrite(PIN_TP_RST, HIGH);
    delay(10);
    pinMode(PIN_TP_INT, INPUT);
    delay(50);
    Wire.begin(PIN_TP_SDA, PIN_TP_SCL, 400000);
    for (uint8_t a : {0x5D, 0x14}) {
        Wire.beginTransmission(a);
        if (Wire.endTransmission() == 0) {
            gt_addr = a;
            return true;
        }
    }
    return false;
}
#endif

/* ---------------------------------------------------------------- Sonstiges */

bool board_keyboard_present(void) { return false; }
int board_battery_percent(void) { return -1; }
bool board_ptt_pressed(void) { return digitalRead(PIN_BOOT) == LOW; }

/* BOOT-Taste; beim 2,8" ohne Mikrofon auch GPIO 22 und 27 (Stecker CN1/P3) */
int board_ptt_gpio_candidates(const uint8_t **pins) {
#if defined(BOARD_CYD28) && !(defined(CYD_MIC) && CYD_MIC)
    static const uint8_t p[] = {PIN_BOOT, 22, 27};
#else
    static const uint8_t p[] = {PIN_BOOT};
#endif
    *pins = p;
    return sizeof p;
}

void board_status_led(int state) {
    /* leuchtet bei LOW: Empfang blau, Senden rot */
    digitalWrite(PIN_LED_R, state == 2 ? LOW : HIGH);
    digitalWrite(PIN_LED_G, HIGH);
    digitalWrite(PIN_LED_B, state == 1 ? LOW : HIGH);
}

void board_init(board_info_t *info) {
    pinMode(PIN_LED_R, OUTPUT);
    pinMode(PIN_LED_G, OUTPUT);
    pinMode(PIN_LED_B, OUTPUT);
    board_status_led(0);
    pinMode(PIN_BOOT, INPUT_PULLUP);

    ledcSetup(BL_CH, 5000, 8);
    ledcAttachPin(PIN_TFT_BL, BL_CH);
    ledcWrite(BL_CH, 0);

    lcd_spi_cfg_t c = {};
    c.host = SPI2_HOST;  /* HSPI */
    c.mosi = PIN_SPI_MOSI;
    c.miso = PIN_SPI_MISO;
    c.sck = PIN_SPI_SCK;
    c.cs = PIN_TFT_CS;
    c.dc = PIN_TFT_DC;
    c.rst = -1;
    c.init_bus = true;
    c.hz = 40 * 1000 * 1000;
    c.width = LCD_W;
    c.height = LCD_H;
    c.madctl = CYD_MADCTL;
    c.invert = CYD_INVERT;
    c.init = lcd_init_seq;
    c.buf_lines = 20;  /* ohne PSRAM: kleine Puffer */
    lcd_spi_init(&c);
    board_set_brightness(80);

    bool touch = touch_init();
    if (touch) {
        lv_indev_t *t = lv_indev_create();
        lv_indev_set_type(t, LV_INDEV_TYPE_POINTER);
        lv_indev_set_read_cb(t, touch_read);
    }

#if defined(BOARD_CYD28)
    info->name = "CYD 2,8\"";
#else
    info->name = "CYD 3,5\"";
#endif
    info->width = LCD_W;
    info->height = LCD_H;
    info->has_touch = touch;
    info->has_keyboard = false;
    info->has_ptt_key = false;  /* die BOOT-Taste ist klein – PTT bleibt auf dem Display */
    info->has_battery = false;
    info->monochrome = false;
}

void board_loop(void) {}

#endif  // BOARD_CYD
