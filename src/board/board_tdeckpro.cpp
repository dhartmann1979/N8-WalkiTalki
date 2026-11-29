// LilyGO T-Deck Pro (ESP32-S3): E-Paper GDEQ031T10 240×320 (UC8253), Touch CST328, Tastatur TCA8418,
// Akku-Anzeige BQ27220. Pins nach LilyGO „utilities.h“ (T-Deck-Pro, examples/factory).
//
// E-Paper braucht für jedes neue Bild ca. 0,3 s. Deshalb sammelt der Treiber geänderte Bereiche und
// frischt höchstens alle EPD_MIN_MS auf; alle EPD_FULL_EVERY Teil-Bilder einmal komplett, gegen Schatten.
#if defined(BOARD_TDECK_PRO)

#include <Arduino.h>
#include <GxEPD2_BW.h>
#include <SPI.h>
#include <esp_heap_caps.h>
#include <Wire.h>

#include "board.h"
#include "lvgl.h"

#define PIN_I2C_SDA   13
#define PIN_I2C_SCL   14
#define PIN_SPI_SCK   36
#define PIN_SPI_MOSI  33
#define PIN_SPI_MISO  47
#define PIN_EPD_DC    35
#define PIN_EPD_CS    34
#define PIN_EPD_BUSY  37
#define PIN_SD_CS     48
#define PIN_LORA_CS   3
#define PIN_LORA_EN   46
#define PIN_GPS_EN    39
#define PIN_TOUCH_INT 12
#define PIN_TOUCH_RST 45
#define PIN_KB_INT    15
#define PIN_KB_LED    42
#define PIN_BOOT      0
#define PIN_MOTOR     2

#define ADDR_TOUCH    0x1A
#define ADDR_KB       0x34
#define ADDR_GAUGE    0x55

#define LCD_W         240
#define LCD_H         320
#define EPD_MIN_MS    500
#define EPD_FULL_EVERY 40

static GxEPD2_BW<GxEPD2_310_GDEQ031T10, GxEPD2_310_GDEQ031T10::HEIGHT> epd(
    GxEPD2_310_GDEQ031T10(PIN_EPD_CS, PIN_EPD_DC, -1, PIN_EPD_BUSY));

static bool dirty;
static int16_t dx1 = LCD_W, dy1 = LCD_H, dx2 = -1, dy2 = -1;
static uint32_t last_refresh;
static int partials;
static bool kb_present;

/* ---------------------------------------------------------------- E-Paper */

static void flush_cb(lv_display_t *d, const lv_area_t *a, uint8_t *px) {
    /* RGB565 → schwarz/weiß in den Bildpuffer von GxEPD2 */
    const uint16_t *p = (const uint16_t *)px;
    for (int y = a->y1; y <= a->y2; y++) {
        for (int x = a->x1; x <= a->x2; x++) {
            uint16_t c = *p++;
            int lum = ((c >> 11) & 0x1F) * 2 * 30 + ((c >> 5) & 0x3F) * 59 + (c & 0x1F) * 2 * 11;  /* 0…6300 */
            epd.drawPixel(x, y, lum < 3150 ? GxEPD_BLACK : GxEPD_WHITE);
        }
    }
    if (a->x1 < dx1) dx1 = a->x1;
    if (a->y1 < dy1) dy1 = a->y1;
    if (a->x2 > dx2) dx2 = a->x2;
    if (a->y2 > dy2) dy2 = a->y2;
    dirty = true;
    lv_display_flush_ready(d);
}

static void epd_refresh(void) {
    if (!dirty || millis() - last_refresh < EPD_MIN_MS) return;
    if (++partials >= EPD_FULL_EVERY) {
        partials = 0;
        epd.display(false);  /* komplett, entfernt Schatten */
    } else {
        epd.displayWindow(dx1, dy1, dx2 - dx1 + 1, dy2 - dy1 + 1);
    }
    dirty = false;
    dx1 = dy1 = 10000, dx2 = dy2 = -1;
    last_refresh = millis();
}

static void display_init(void) {
    SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI);
    epd.epd2.selectSPI(SPI, SPISettings(10000000, MSBFIRST, SPI_MODE0));
    epd.init(0, true, 2, false);
    epd.setRotation(0);
    epd.fillScreen(GxEPD_WHITE);
    epd.display(false);

    lv_display_t *disp = lv_display_create(LCD_W, LCD_H);
    size_t sz = LCD_W * 40 * 2;
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(disp, heap_caps_malloc(sz, MALLOC_CAP_INTERNAL), NULL, sz, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(disp, flush_cb);
}

/* Kein Licht am E-Paper */
/* GxEPD2 dreht beim Zeichnen (Adafruit-GFX: im Uhrzeigersinn); LVGL zählt andersherum */
void board_set_rotation(uint8_t cw) {
    cw &= 3;
    uint8_t r = (uint8_t)((4 - cw) & 3);
    epd.setRotation(cw);
    epd.fillScreen(GxEPD_WHITE);
    partials = EPD_FULL_EVERY;  /* nächstes Bild komplett, sonst bleiben Reste der alten Lage */
    lv_display_set_rotation(lv_display_get_default(), (lv_display_rotation_t)r);
}

void board_set_brightness(uint8_t percent) { (void)percent; }

/* ---------------------------------------------------------------- I2C-Hilfen (16-Bit-Register) */

static bool i2c_probe(uint8_t addr) {
    Wire.beginTransmission(addr);
    return Wire.endTransmission() == 0;
}

static bool rd16(uint8_t addr, uint16_t reg, uint8_t *buf, size_t n) {
    Wire.beginTransmission(addr);
    Wire.write(reg >> 8);
    Wire.write(reg & 0xFF);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((int)addr, (int)n) != (int)n) return false;
    for (size_t i = 0; i < n; i++) buf[i] = Wire.read();
    return true;
}

static void wr16(uint8_t addr, uint16_t reg, uint8_t v) {
    Wire.beginTransmission(addr);
    Wire.write(reg >> 8);
    Wire.write(reg & 0xFF);
    Wire.write(v);
    Wire.endTransmission();
}

static bool rd8(uint8_t addr, uint8_t reg, uint8_t *buf, size_t n) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((int)addr, (int)n) != (int)n) return false;
    for (size_t i = 0; i < n; i++) buf[i] = Wire.read();
    return true;
}

static void wr8(uint8_t addr, uint8_t reg, uint8_t v) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    Wire.write(v);
    Wire.endTransmission();
}

/* ---------------------------------------------------------------- Touch (CST328) */

static void touch_read(lv_indev_t *, lv_indev_data_t *data) {
    static int16_t lx, ly;
    uint8_t n = 0;
    data->state = LV_INDEV_STATE_RELEASED;
    if (rd16(ADDR_TOUCH, 0xD005, &n, 1) && (n & 0x0F)) {
        uint8_t p[5];
        if (rd16(ADDR_TOUCH, 0xD000, p, 5)) {
            lx = (p[1] << 4) | (p[3] >> 4);
            ly = (p[2] << 4) | (p[3] & 0x0F);
            if (lx >= LCD_W) lx = LCD_W - 1;
            if (ly >= LCD_H) ly = LCD_H - 1;
            data->state = LV_INDEV_STATE_PRESSED;
        }
        wr16(ADDR_TOUCH, 0xD005, 0);
    }
    data->point.x = lx;
    data->point.y = ly;
}

/* ---------------------------------------------------------------- Tastatur (TCA8418, 4 × 10) */

/* Belegung nach LilyGO (peri_keypad.cpp); Sonderzeichen: B = Rücktaste, E = Enter, A = Alt, S = Umschalt */
static const char keymap[4][10] = {
    {'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p'},
    {'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', 'B'},
    {'A', 'z', 'x', 'c', 'v', 'b', 'n', 'm', '$', 'E'},
    {' ', ' ', ' ', ' ', ' ', '-', '*', 'S', '0', 'U'},
};
/* Mit Alt: Zahlen und Zeichen wie auf der T-Deck-Tastatur */
static char alt_key(char c) {
    static const char *from = "qwertyuiopasdfghjklzxcvbnm$";
    static const char *to = "#123()_-+@*456/:;'\"789?!,.0";
    const char *p = strchr(from, c);
    return p ? to[p - from] : c;
}

static bool alt_on, shift_on;

static void keyboard_read(lv_indev_t *, lv_indev_data_t *data) {
    static uint32_t last_key;
    static bool pressed;
    if (pressed) {
        pressed = false;
        data->key = last_key;
        data->state = LV_INDEV_STATE_RELEASED;
        return;
    }
    data->state = LV_INDEV_STATE_RELEASED;
    if (!kb_present) return;
    uint8_t cnt = 0;
    while (rd8(ADDR_KB, 0x03, &cnt, 1) && (cnt & 0x0F)) {
        uint8_t ev = 0;
        if (!rd8(ADDR_KB, 0x04, &ev, 1)) break;
        bool down = (ev & 0x80) != 0;
        int k = (ev & 0x7F) - 1;
        if (k < 0 || k >= 40) continue;
        char c = keymap[k / 10][9 - k % 10];
        /* PTT-Taste: bekommt Drücken und Loslassen, mit der Grundbelegung der Taste */
        if (c != 'A' && c != 'S' && board_key_hook) {
            uint32_t base = c == 'B' ? LV_KEY_BACKSPACE : (c == 'E' ? LV_KEY_ENTER : (uint8_t)c);
            if (board_key_hook(base, down)) continue;
        }
        if (!down) continue;  /* sonst nur Drücken */
        uint32_t key = 0;
        if (c == 'A') alt_on = !alt_on;
        else if (c == 'S') shift_on = !shift_on;
        else if (c == 'B') key = LV_KEY_BACKSPACE;
        else if (c == 'E') key = LV_KEY_ENTER;
        else if (c == 'U' || c == '0') key = 0;
        else {
            if (alt_on) c = alt_key(c), alt_on = false;
            else if (shift_on && c >= 'a' && c <= 'z') c -= 32, shift_on = false;
            key = (uint8_t)c;
        }
        if (key) {
            last_key = key;
            pressed = true;
            data->key = key;
            data->state = LV_INDEV_STATE_PRESSED;
            break;
        }
    }
    wr8(ADDR_KB, 0x02, 0x1F);  /* Interrupt-Flags löschen */
}

static bool keyboard_init(void) {
    if (!i2c_probe(ADDR_KB)) return false;
    wr8(ADDR_KB, 0x1D, 0x0F);  /* Zeilen 0–3 */
    wr8(ADDR_KB, 0x1E, 0xFF);  /* Spalten 0–7 */
    wr8(ADDR_KB, 0x1F, 0x03);  /* Spalten 8–9 */
    wr8(ADDR_KB, 0x01, 0x01);  /* Tasten-Ereignisse an */
    uint8_t cnt, ev;           /* alte Ereignisse verwerfen */
    while (rd8(ADDR_KB, 0x03, &cnt, 1) && (cnt & 0x0F)) rd8(ADDR_KB, 0x04, &ev, 1);
    wr8(ADDR_KB, 0x02, 0x1F);
    return true;
}

bool board_keyboard_present(void) {
    kb_present = i2c_probe(ADDR_KB);
    return kb_present;
}

/* ---------------------------------------------------------------- Akku (BQ27220) */

int board_battery_percent(void) {
    uint8_t b[2];
    if (!rd8(ADDR_GAUGE, 0x2C, b, 2)) return -1;  /* StateOfCharge */
    int p = b[0] | (b[1] << 8);
    return p > 100 ? 100 : p;
}

/* ---------------------------------------------------------------- Sonstiges */

bool board_ptt_pressed(void) { return digitalRead(PIN_BOOT) == LOW; }  /* Seitentaste */
void board_status_led(int state) { (void)state; }

void board_init(board_info_t *info) {
    /* nicht gebrauchte Teile aus, gemeinsamen SPI-Bus freigeben */
    pinMode(PIN_LORA_EN, OUTPUT);
    digitalWrite(PIN_LORA_EN, LOW);
    pinMode(PIN_GPS_EN, OUTPUT);
    digitalWrite(PIN_GPS_EN, LOW);
    pinMode(PIN_MOTOR, OUTPUT);
    digitalWrite(PIN_MOTOR, LOW);
    pinMode(PIN_KB_LED, OUTPUT);
    digitalWrite(PIN_KB_LED, LOW);
    for (int cs : {PIN_SD_CS, PIN_LORA_CS, PIN_EPD_CS}) {
        pinMode(cs, OUTPUT);
        digitalWrite(cs, HIGH);
    }
    pinMode(PIN_BOOT, INPUT_PULLUP);

    display_init();

    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 400000);
    pinMode(PIN_TOUCH_RST, OUTPUT);
    digitalWrite(PIN_TOUCH_RST, LOW);
    delay(10);
    digitalWrite(PIN_TOUCH_RST, HIGH);
    delay(100);
    bool touch = i2c_probe(ADDR_TOUCH);
    if (touch) {
        lv_indev_t *t = lv_indev_create();
        lv_indev_set_type(t, LV_INDEV_TYPE_POINTER);
        lv_indev_set_read_cb(t, touch_read);
    }

    kb_present = keyboard_init();
    lv_indev_t *kb = lv_indev_create();
    lv_indev_set_type(kb, LV_INDEV_TYPE_KEYPAD);
    lv_indev_set_read_cb(kb, keyboard_read);

    info->name = "T-Deck Pro";
    info->width = LCD_W;
    info->height = LCD_H;
    info->has_touch = touch;
    info->has_keyboard = kb_present;
    info->has_ptt_key = false;  /* Seitentaste geht zusätzlich, PTT bleibt auf dem Display */
    info->has_battery = board_battery_percent() >= 0;
    info->monochrome = true;
    info->kb_release = true;
}

/* Seitentaste (GPIO 0) */
int board_ptt_gpio_candidates(const uint8_t **pins) {
    static const uint8_t p[] = {PIN_BOOT};
    *pins = p;
    return sizeof p;
}

void board_loop(void) { epd_refresh(); }

#endif  // BOARD_TDECK_PRO
