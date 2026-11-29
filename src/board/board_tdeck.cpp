// LilyGO T-Deck und T-Deck Plus (ESP32-S3, ST7789 320×240, GT911-Touch, I2C-Tastatur, Trackball).
// Pins nach LilyGO T-Deck „utilities.h“. Die Ausrichtung von Display und Touch lässt sich über
// die TDECK_*-Schalter unten anpassen, falls ein Gerät anders verbaut ist.
#if defined(BOARD_TDECK)

#include <Arduino.h>
#include <Wire.h>
#include <driver/spi_master.h>

#include "board.h"
#include "lcd_spi.h"
#include "lvgl.h"

/* ---- Pins ---- */
#define PIN_POWER_ON   10
#define PIN_I2C_SDA    18
#define PIN_I2C_SCL    8
#define PIN_SPI_MOSI   41
#define PIN_SPI_MISO   38
#define PIN_SPI_SCK    40
#define PIN_TFT_CS     12
#define PIN_TFT_DC     11
#define PIN_TFT_BL     42
#define PIN_SD_CS      39
#define PIN_RADIO_CS   9
#define PIN_TOUCH_INT  16
#define PIN_KB_INT     46
#define PIN_BAT_ADC    4
#define PIN_TB_UP      3
#define PIN_TB_DOWN    15
#define PIN_TB_LEFT    1
#define PIN_TB_RIGHT   2
#define PIN_TB_CLICK   0

#define KB_ADDR        0x55
#define GT911_ADDR1    0x5D
#define GT911_ADDR2    0x14

/* ---- Display ---- */
#define LCD_W          320
#define LCD_H          240
#define LCD_SPI_HZ     (40 * 1000 * 1000)
#define LCD_BUF_LINES  40
/* MADCTL wie TFT_eSPI setRotation(1) beim LilyGO-Beispiel: Querlage, RGB */
#ifndef TDECK_MADCTL
#define TDECK_MADCTL   (LCD_MX | LCD_MV)
#endif
#ifndef TDECK_INVERT
#define TDECK_INVERT   1
#endif

static uint8_t gt911_addr;
static bool kb_present;

/* ---------------------------------------------------------------- Display */

/* Init-Folge aus dem LilyGO-T-Deck-Beispiel (ST7789V, eigene Spannungs- und Gamma-Werte).
 * Wichtig ist vor allem genug Wartezeit nach Reset und Aufwachen, sonst bleibt das Panel dunkel. */
static const uint8_t lcd_init_seq[] = {
    0x11, 0 | LCD_DELAY,
    0xB2, 5, 0x0C, 0x0C, 0x00, 0x33, 0x33,
    0xB7, 1, 0x75,
    0xBB, 1, 0x1A,
    0xC0, 1, 0x2C,
    0xC2, 1, 0x01,
    0xC3, 1, 0x13,
    0xC4, 1, 0x20,
    0xC6, 1, 0x0F,
    0xD0, 2, 0xA4, 0xA1,
    0xD6, 1, 0xA1,
    0xE0, 14, 0xD0, 0x0D, 0x14, 0x0D, 0x0D, 0x09, 0x38, 0x44, 0x4E, 0x3A, 0x17, 0x18, 0x2F, 0x30,
    0xE1, 14, 0xD0, 0x09, 0x0F, 0x08, 0x07, 0x14, 0x37, 0x44, 0x4D, 0x38, 0x15, 0x16, 0x2C, 0x3E,
    LCD_END};

static void display_init(void) {
    lcd_spi_cfg_t c = {};
    c.host = SPI2_HOST;
    c.mosi = PIN_SPI_MOSI;
    c.miso = PIN_SPI_MISO;
    c.sck = PIN_SPI_SCK;
    c.cs = PIN_TFT_CS;
    c.dc = PIN_TFT_DC;
    c.rst = -1;
    c.init_bus = true;
    c.hz = LCD_SPI_HZ;
    c.width = LCD_W;
    c.height = LCD_H;
    c.madctl = TDECK_MADCTL;
    c.invert = TDECK_INVERT;
    c.init = lcd_init_seq;
    c.buf_lines = LCD_BUF_LINES;
    lcd_spi_init(&c);
}

/* Hintergrundbeleuchtung: Treiber mit 16 Stufen, gesteuert über Pulse (wie im LilyGO-Beispiel) */
void board_set_rotation(uint8_t r) { lcd_spi_rotate(r); }

void board_set_brightness(uint8_t percent) {
    static uint8_t level = 0;
    const uint8_t steps = 16;
    uint8_t value = percent == 0 ? 0 : (uint8_t)(1 + (percent * (steps - 1)) / 100);
    if (value == 0) {
        digitalWrite(PIN_TFT_BL, LOW);
        delay(3);
        level = 0;
        return;
    }
    if (level == 0) {
        digitalWrite(PIN_TFT_BL, HIGH);
        level = steps;
        delayMicroseconds(30);
    }
    int from = steps - level, to = steps - value;
    int num = (steps + to - from) % steps;
    for (int i = 0; i < num; i++) {
        digitalWrite(PIN_TFT_BL, LOW);
        digitalWrite(PIN_TFT_BL, HIGH);
    }
    level = value;
}

/* ---------------------------------------------------------------- Touch (GT911) */

static bool gt911_read_reg(uint16_t reg, uint8_t *buf, size_t n) {
    Wire.beginTransmission(gt911_addr);
    Wire.write(reg >> 8);
    Wire.write(reg & 0xFF);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((int)gt911_addr, (int)n) != (int)n) return false;
    for (size_t i = 0; i < n; i++) buf[i] = Wire.read();
    return true;
}

static void gt911_write_reg(uint16_t reg, uint8_t v) {
    Wire.beginTransmission(gt911_addr);
    Wire.write(reg >> 8);
    Wire.write(reg & 0xFF);
    Wire.write(v);
    Wire.endTransmission();
}

static void touch_read(lv_indev_t *indev, lv_indev_data_t *data) {
    static int16_t lx, ly;
    static bool down;
    uint8_t st = 0;
    /* Ohne neue Daten (Bit 7 nicht gesetzt) den letzten Zustand behalten. Sonst sieht LVGL beim
     * Wischen abwechselnd „gedrückt“ und „losgelassen“ und erkennt nie eine Scroll-Geste. */
    if (gt911_read_reg(0x814E, &st, 1) && (st & 0x80)) {
        down = false;
        if ((st & 0x0F) > 0) {
            uint8_t p[4];
            if (gt911_read_reg(0x8150, p, 4)) {
                int16_t rx = p[0] | (p[1] << 8), ry = p[2] | (p[3] << 8);
                /* Touch ist hochkant verbaut: auf die Querlage des Displays drehen */
                lx = ry;
                ly = LCD_H - 1 - rx;
                if (lx < 0) lx = 0;
                if (lx >= LCD_W) lx = LCD_W - 1;
                if (ly < 0) ly = 0;
                if (ly >= LCD_H) ly = LCD_H - 1;
                down = true;
            }
        }
        gt911_write_reg(0x814E, 0);
    }
    data->state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    data->point.x = lx;
    data->point.y = ly;
}

/* ---------------------------------------------------------------- Tastatur (I2C, ESP32-C3) */

static bool i2c_probe(uint8_t addr) {
    Wire.beginTransmission(addr);
    return Wire.endTransmission() == 0;
}

bool board_keyboard_present(void) {
    kb_present = i2c_probe(KB_ADDR);
    return kb_present;
}

static void keyboard_read(lv_indev_t *indev, lv_indev_data_t *data) {
    static uint32_t last_key;
    static bool pressed;
    if (pressed) {  /* jede Taste kommt als Druck + Loslassen */
        pressed = false;
        data->key = last_key;
        data->state = LV_INDEV_STATE_RELEASED;
        return;
    }
    data->state = LV_INDEV_STATE_RELEASED;
    if (!kb_present) return;
    if (Wire.requestFrom(KB_ADDR, 1) != 1) return;
    uint8_t c = Wire.read();
    if (!c) return;
    uint32_t k = c;
    if (c == '\r' || c == '\n') k = LV_KEY_ENTER;
    else if (c == 0x08) k = LV_KEY_BACKSPACE;
    else if (c == 0x1B) k = LV_KEY_ESC;
    if (board_key_hook && board_key_hook(k, true)) return;  /* PTT-Taste */
    last_key = k;
    pressed = true;
    data->key = k;
    data->state = LV_INDEV_STATE_PRESSED;
}

/* ---------------------------------------------------------------- Trackball */

static volatile int32_t tb_steps;
static void IRAM_ATTR tb_up(void) { tb_steps--; }
static void IRAM_ATTR tb_down(void) { tb_steps++; }

static void trackball_read(lv_indev_t *indev, lv_indev_data_t *data) {
    noInterrupts();
    int32_t s = tb_steps;
    tb_steps = 0;
    interrupts();
    data->enc_diff = (int16_t)s;
    /* gedrückt halten = PTT, wenn die PTT-Taste im Fokus ist */
    data->state = digitalRead(PIN_TB_CLICK) == LOW && board_ptt_gpio != PIN_TB_CLICK ? LV_INDEV_STATE_PRESSED
                                                                                   : LV_INDEV_STATE_RELEASED;
}

/* ---------------------------------------------------------------- Akku */

int board_battery_percent(void) {
    uint32_t mv = analogReadMilliVolts(PIN_BAT_ADC) * 2;
    if (mv < 2500) return -1;  /* kein Akku angeschlossen */
    int p = (int)((mv - 3300) * 100 / (4150 - 3300));
    if ((int)mv < 3300) p = 0;
    return p > 100 ? 100 : p;
}

/* ---------------------------------------------------------------- Start */

void board_init(board_info_t *info) {
    pinMode(PIN_POWER_ON, OUTPUT);
    digitalWrite(PIN_POWER_ON, HIGH);  /* Peripherie (Display, Tastatur, Funkmodul, …) einschalten */
    /* Gemeinsamer SPI-Bus: SD-Karte und Funkmodul abwählen */
    pinMode(PIN_SD_CS, OUTPUT);
    digitalWrite(PIN_SD_CS, HIGH);
    pinMode(PIN_RADIO_CS, OUTPUT);
    digitalWrite(PIN_RADIO_CS, HIGH);
    pinMode(PIN_TFT_CS, OUTPUT);
    digitalWrite(PIN_TFT_CS, HIGH);
    pinMode(PIN_SPI_MISO, INPUT_PULLUP);
    pinMode(PIN_TFT_BL, OUTPUT);
    digitalWrite(PIN_TFT_BL, LOW);
    delay(200);  /* Display-Controller nach dem Einschalten hochkommen lassen */

    BOOT_LOG("T-Deck: Display …");
    display_init();
    BOOT_LOG("T-Deck: Display fertig, Licht an");
    board_set_brightness(80);

    delay(500);  /* Tastatur-Controller und Touch brauchen etwas zum Starten */
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 400000);
    BOOT_LOG("T-Deck: I2C an");

    pinMode(PIN_TOUCH_INT, INPUT);
    gt911_addr = i2c_probe(GT911_ADDR1) ? GT911_ADDR1 : (i2c_probe(GT911_ADDR2) ? GT911_ADDR2 : 0);
    if (gt911_addr) {
        lv_indev_t *t = lv_indev_create();
        lv_indev_set_type(t, LV_INDEV_TYPE_POINTER);
        lv_indev_set_read_cb(t, touch_read);
    }

    BOOT_LOG("T-Deck: Touch %s", gt911_addr ? "gefunden" : "nicht gefunden");
    board_keyboard_present();
    BOOT_LOG("T-Deck: Tastatur %s", kb_present ? "gefunden" : "nicht gefunden");
    lv_indev_t *kb = lv_indev_create();
    lv_indev_set_type(kb, LV_INDEV_TYPE_KEYPAD);
    lv_indev_set_read_cb(kb, keyboard_read);

    pinMode(PIN_TB_UP, INPUT_PULLUP);
    pinMode(PIN_TB_DOWN, INPUT_PULLUP);
    pinMode(PIN_TB_LEFT, INPUT_PULLUP);
    pinMode(PIN_TB_RIGHT, INPUT_PULLUP);
    pinMode(PIN_TB_CLICK, INPUT_PULLUP);
    attachInterrupt(PIN_TB_UP, tb_up, FALLING);
    attachInterrupt(PIN_TB_LEFT, tb_up, FALLING);
    attachInterrupt(PIN_TB_DOWN, tb_down, FALLING);
    attachInterrupt(PIN_TB_RIGHT, tb_down, FALLING);
    lv_indev_t *tb = lv_indev_create();
    lv_indev_set_type(tb, LV_INDEV_TYPE_ENCODER);
    lv_indev_set_read_cb(tb, trackball_read);

#if defined(BOARD_TDECK_PLUS)
    info->name = "T-Deck Plus";
#else
    info->name = "T-Deck";
#endif
    info->width = LCD_W;
    info->height = LCD_H;
    info->has_touch = gt911_addr != 0;
    info->has_keyboard = kb_present;
    info->has_ptt_key = true;  /* Trackball drücken und halten */
    info->has_battery = board_battery_percent() >= 0;
    info->monochrome = false;
}

void board_loop(void) {}

/* PTT geht am T-Deck über den Trackball (Fokus auf der PTT-Taste), LEDs gibt es keine */
bool board_ptt_pressed(void) { return false; }

/* Trackball-Klick (GPIO 0); an den Steckern ist beim T-Deck nichts frei */
int board_ptt_gpio_candidates(const uint8_t **pins) {
    static const uint8_t p[] = {PIN_TB_CLICK};
    *pins = p;
    return sizeof p;
}
void board_status_led(int state) { (void)state; }

#endif  // BOARD_TDECK
