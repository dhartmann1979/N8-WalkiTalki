// LilyGO T-Embed (ESP32-S3): ST7789 170×320 quer, Drehknopf mit Taste, 7 RGB-LEDs (APA102) im Ring,
// Lautsprecher und Mikrofon wie am T-Deck (audio_es7210.cpp). Pins nach LilyGO „pin_config.h“.
//
// Bedienung: Drehen wählt aus, kurz drücken löst aus, gedrückt halten = Senden (PTT).
#if defined(BOARD_TEMBED)

#include <Arduino.h>
#include <Wire.h>

#include "board.h"
#include "lcd_spi.h"
#include "lvgl.h"

#define PIN_POWER_ON  46
#define PIN_I2C_SDA   18
#define PIN_I2C_SCL   8
#define PIN_LCD_BL    15
#define PIN_LCD_DC    13
#define PIN_LCD_CS    10
#define PIN_LCD_CLK   12
#define PIN_LCD_MOSI  11
#define PIN_LCD_RES   9
#define PIN_BAT       4
#define PIN_ENC_A     2
#define PIN_ENC_B     1
#define PIN_ENC_BTN   0
#define PIN_LED_CLK   45
#define PIN_LED_DI    42
#define PIN_SD_CS     39
#define PIN_RADIO_CS  17
#define LED_COUNT     7
#define BL_CH         0
#define LCD_W         320
#define LCD_H         170
#define PTT_HOLD_MS   300

#ifndef TEMBED_MADCTL
#define TEMBED_MADCTL (LCD_MV | LCD_MY)   /* wie TFT_eSPI setRotation(3) */
#endif
#ifndef TEMBED_INVERT
#define TEMBED_INVERT 1
#endif

static const uint8_t lcd_init_seq[] = {
    0x11, 0 | LCD_DELAY,
    0x13, 0,            /* Normalbetrieb */
    LCD_END};

void board_set_brightness(uint8_t percent) { ledcWrite(BL_CH, percent * 255 / 100); }

/* ---------------------------------------------------------------- Drehknopf */

static volatile int32_t enc_quarter;
static volatile uint8_t enc_state;

static void IRAM_ATTR enc_isr(void) {
    /* Gray-Code-Tabelle: alter Zustand × neuer Zustand → -1/0/+1 */
    static const int8_t tab[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};
    uint8_t s = (digitalRead(PIN_ENC_A) << 1) | digitalRead(PIN_ENC_B);
    enc_quarter += tab[(enc_state << 2) | s];
    enc_state = s;
}

/* Taste: kurz = Klick für LVGL, lang = PTT */
static uint32_t btn_down_at;
static bool btn_was, ptt_active, click_pending;

static void button_poll(void) {
    bool down = digitalRead(PIN_ENC_BTN) == LOW;
    uint32_t now = millis();
    if (down && !btn_was) btn_down_at = now;
    if (down && !ptt_active && now - btn_down_at >= PTT_HOLD_MS) ptt_active = true;
    if (!down && btn_was) {
        if (!ptt_active && now - btn_down_at >= 20) click_pending = true;
        ptt_active = false;
    }
    btn_was = down;
}

static void encoder_read(lv_indev_t *, lv_indev_data_t *data) {
    static bool click_sent;
    button_poll();
    noInterrupts();
    int32_t q = enc_quarter;
    int32_t steps = q / 2;  /* zwei Wechsel je Rastung */
    enc_quarter = q - steps * 2;
    interrupts();
    data->enc_diff = (int16_t)steps;
    /* Ein Klick wird als ein Durchgang „gedrückt“ und einer „losgelassen“ gemeldet */
    if (click_pending && !click_sent) {
        data->state = LV_INDEV_STATE_PRESSED;
        click_sent = true;
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
        if (click_sent) click_pending = click_sent = false;
    }
}

/* Der Drehknopf ist schon PTT; frei sind die Pins am UART-Stecker */
int board_ptt_gpio_candidates(const uint8_t **pins) {
    static const uint8_t p[] = {43, 44};
    *pins = p;
    return sizeof p;
}

bool board_ptt_pressed(void) {
    button_poll();
    return ptt_active;
}

/* ---------------------------------------------------------------- LEDs (APA102) */

static void apa_byte(uint8_t b) {
    for (int i = 7; i >= 0; i--) {
        digitalWrite(PIN_LED_DI, (b >> i) & 1);
        digitalWrite(PIN_LED_CLK, HIGH);
        digitalWrite(PIN_LED_CLK, LOW);
    }
}

static void leds_set(uint8_t r, uint8_t g, uint8_t b) {
    for (int i = 0; i < 4; i++) apa_byte(0);
    for (int i = 0; i < LED_COUNT; i++) {
        apa_byte(0xE0 | 4);  /* geringe Helligkeit */
        apa_byte(b);
        apa_byte(g);
        apa_byte(r);
    }
    for (int i = 0; i < 4; i++) apa_byte(0xFF);
}

void board_status_led(int state) {
    static int last = -1;
    if (state == last) return;
    last = state;
    if (state == 1) leds_set(0x30, 0x80, 0xFF);       /* Empfang: blau wie die RX-LED */
    else if (state == 2) leds_set(0xFF, 0x20, 0xC0);  /* Senden: magenta wie die TX-LED */
    else leds_set(0, 0, 0);
}

/* ---------------------------------------------------------------- Sonstiges */

bool board_keyboard_present(void) { return false; }

int board_battery_percent(void) {
    uint32_t mv = analogReadMilliVolts(PIN_BAT) * 2;
    if (mv < 2500) return -1;
    int p = (int)((int)mv - 3300) * 100 / (4150 - 3300);
    return p < 0 ? 0 : (p > 100 ? 100 : p);
}

void board_init(board_info_t *info) {
    pinMode(PIN_POWER_ON, OUTPUT);
    digitalWrite(PIN_POWER_ON, HIGH);
    pinMode(PIN_SD_CS, OUTPUT);
    digitalWrite(PIN_SD_CS, HIGH);
    pinMode(PIN_RADIO_CS, OUTPUT);
    digitalWrite(PIN_RADIO_CS, HIGH);
    pinMode(PIN_LED_CLK, OUTPUT);
    pinMode(PIN_LED_DI, OUTPUT);
    leds_set(0, 0, 0);

    ledcSetup(BL_CH, 5000, 8);
    ledcAttachPin(PIN_LCD_BL, BL_CH);
    ledcWrite(BL_CH, 0);

    lcd_spi_cfg_t c = {};
    c.host = SPI2_HOST;
    c.mosi = PIN_LCD_MOSI;
    c.miso = -1;
    c.sck = PIN_LCD_CLK;
    c.cs = PIN_LCD_CS;
    c.dc = PIN_LCD_DC;
    c.rst = PIN_LCD_RES;
    c.init_bus = true;
    c.hz = 40 * 1000 * 1000;
    c.width = LCD_W;
    c.height = LCD_H;
    c.x_gap = 0;
    c.y_gap = 35;  /* 170 Zeilen mittig im 240er Speicher des ST7789 */
    c.madctl = TEMBED_MADCTL;
    c.invert = TEMBED_INVERT;
    c.init = lcd_init_seq;
    c.buf_lines = 40;
    lcd_spi_init(&c);
    board_set_brightness(80);

    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 400000);  /* für das Mikrofon (ES7210) */

    pinMode(PIN_ENC_A, INPUT_PULLUP);
    pinMode(PIN_ENC_B, INPUT_PULLUP);
    pinMode(PIN_ENC_BTN, INPUT_PULLUP);
    enc_state = (digitalRead(PIN_ENC_A) << 1) | digitalRead(PIN_ENC_B);
    attachInterrupt(PIN_ENC_A, enc_isr, CHANGE);
    attachInterrupt(PIN_ENC_B, enc_isr, CHANGE);
    lv_indev_t *enc = lv_indev_create();
    lv_indev_set_type(enc, LV_INDEV_TYPE_ENCODER);
    lv_indev_set_read_cb(enc, encoder_read);

    info->name = "T-Embed";
    info->width = LCD_W;
    info->height = LCD_H;
    info->has_touch = false;
    info->has_keyboard = false;
    info->has_ptt_key = true;  /* Drehknopf gedrückt halten */
    info->has_battery = board_battery_percent() >= 0;
    info->monochrome = false;
}

void board_loop(void) {}

#endif  // BOARD_TEMBED
