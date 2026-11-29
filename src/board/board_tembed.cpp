// LilyGO T-Embed (ESP32-S3): ST7789 170×320 quer, Drehknopf mit Taste.
// Zwei Ausführungen, beim Start erkannt:
//  - T-Embed (ältere): 7 RGB-LEDs (APA102), Lautsprecher und Mikrofon wie am T-Deck (ES7210).
//    Pins nach LilyGO T-Embed „pin_config.h“.
//  - T-Embed CC1101 (neuere, mit Funkmodul): andere Pins für Display, Drehknopf und Ton, Ladechip BQ25896
//    und Akkuanzeige BQ27220 an I2C (SDA 8, SCL 18), 8 LEDs WS2812, Seitentaste (GPIO 6), PDM-Mikrofon.
//    Pins nach LilyGO T-Embed-CC1101 „examples/utilities.h“. Erkannt an BQ27220/BQ25896 auf I2C.
//
// Bedienung: Drehen wählt aus, kurz drücken löst aus, gedrückt halten = Senden (PTT).
#if defined(BOARD_TEMBED)

#include <Arduino.h>
#include <Wire.h>

#include "board.h"
#include "lcd_spi.h"
#include "lvgl.h"
#include <soc/gpio_reg.h>

/* ältere Ausführung */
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
/* T-Embed CC1101 */
#define CC_PWR_EN     15
#define CC_I2C_SDA    8
#define CC_I2C_SCL    18
#define CC_LCD_BL     21
#define CC_LCD_CS     41
#define CC_LCD_DC     16
#define CC_SPI_SCK    11
#define CC_SPI_MOSI   9
#define CC_SPI_MISO   10
#define CC_ENC_A      4
#define CC_ENC_B      5
#define CC_ENC_BTN    0
#define CC_USER_KEY   6
#define CC_WS2812     14
#define CC_WS_COUNT   8
#define CC_SD_CS      13
#define CC_LORA_CS    12
#define CC_NRF_CS     44
#define CC_PN532_RST  45
#define BQ27220_ADDR  0x55
#define BQ25896_ADDR  0x6B

#define BL_CH         0
#define LCD_W         320
#define LCD_H         170
#define PTT_HOLD_MS   300

static bool cc1101;
static int pin_enc_a = PIN_ENC_A, pin_enc_b = PIN_ENC_B, pin_enc_btn = PIN_ENC_BTN;
bool board_tembed_cc1101(void) { return cc1101; }

#ifndef TEMBED_MADCTL
#define TEMBED_MADCTL (LCD_MV | LCD_MY)   /* wie TFT_eSPI setRotation(3) */
#endif
/* CC1101: hochkant 170×320 – das Querbild stand um 90° verdreht (Rückmeldung am Gerät) */
#ifndef TEMBED_CC_MADCTL
#define TEMBED_CC_MADCTL (LCD_MX | LCD_MY)   /* wie TFT_eSPI setRotation(2) */
#endif
#ifndef TEMBED_INVERT
#define TEMBED_INVERT 1
#endif

static const uint8_t lcd_init_seq[] = {
    0x11, 0 | LCD_DELAY,
    0x13, 0,            /* Normalbetrieb */
    LCD_END};

void board_set_rotation(uint8_t r) { lcd_spi_rotate(r); }

void board_set_brightness(uint8_t percent) { ledcWrite(BL_CH, percent * 255 / 100); }

/* ---------------------------------------------------------------- Drehknopf */

static volatile int32_t enc_quarter;
static volatile uint8_t enc_state;

static void IRAM_ATTR enc_isr(void) {
    /* Gray-Code-Tabelle: alter Zustand × neuer Zustand → -1/0/+1 */
    static const int8_t tab[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};
    uint8_t s = (digitalRead(pin_enc_a) << 1) | digitalRead(pin_enc_b);
    enc_quarter += tab[(enc_state << 2) | s];
    enc_state = s;
}

/* Taste: kurz = Klick für LVGL, lang = PTT */
static uint32_t btn_down_at;
static bool btn_was, ptt_active, click_pending;

static void button_poll(void) {
    bool down = digitalRead(pin_enc_btn) == LOW;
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
    return cc1101 ? 0 : (int)sizeof p;  /* CC1101: 43/44 gehören dem NRF24-Steckplatz, PTT hat die Seitentaste */
}

bool board_ptt_pressed(void) {
    button_poll();
    /* CC1101: die Seitentaste sendet sofort, solange sie gedrückt ist */
    return ptt_active || (cc1101 && digitalRead(CC_USER_KEY) == LOW);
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

/* WS2812 (CC1101): Bits per Takt-Zähler (800 kHz), 8 LEDs = 0,25 ms ohne Unterbrechungen */
static void ws_set(uint8_t r, uint8_t g, uint8_t b) {
    const uint32_t mhz = getCpuFrequencyMhz();
    const uint32_t t0 = mhz * 40 / 100, t1 = mhz * 80 / 100, tp = mhz * 125 / 100;
    const uint32_t mask = 1u << CC_WS2812;
    uint8_t px[3] = {(uint8_t)(g / 4), (uint8_t)(r / 4), (uint8_t)(b / 4)};  /* gedämpft */
    portDISABLE_INTERRUPTS();
    for (int l = 0; l < CC_WS_COUNT; l++)
        for (int k = 0; k < 3; k++)
            for (int i = 7; i >= 0; i--) {
                uint32_t st = ESP.getCycleCount();
                REG_WRITE(GPIO_OUT_W1TS_REG, mask);
                uint32_t hi = (px[k] >> i) & 1 ? t1 : t0;
                while (ESP.getCycleCount() - st < hi) {}
                REG_WRITE(GPIO_OUT_W1TC_REG, mask);
                while (ESP.getCycleCount() - st < tp) {}
            }
    portENABLE_INTERRUPTS();
    delayMicroseconds(80);
}

void board_status_led(int state) {
    static int last = -1;
    if (state == last) return;
    last = state;
    if (cc1101) {
        if (state == 1) ws_set(0x30, 0x80, 0xFF);
        else if (state == 2) ws_set(0xFF, 0x20, 0xC0);
        else ws_set(0, 0, 0);
        return;
    }
    if (state == 1) leds_set(0x30, 0x80, 0xFF);       /* Empfang: blau wie die RX-LED */
    else if (state == 2) leds_set(0xFF, 0x20, 0xC0);  /* Senden: magenta wie die TX-LED */
    else leds_set(0, 0, 0);
}

/* ---------------------------------------------------------------- Sonstiges */

bool board_keyboard_present(void) { return false; }

static int i2c_reg16(uint8_t addr, uint8_t reg) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return -1;
    if (Wire.requestFrom((int)addr, 2) != 2) return -1;
    int lo = Wire.read();
    return lo | (Wire.read() << 8);
}

int board_battery_percent(void) {
    if (cc1101) {
        int soc = i2c_reg16(BQ27220_ADDR, 0x2C);  /* StateOfCharge in % */
        return soc < 0 || soc > 100 ? -1 : soc;
    }
    uint32_t mv = analogReadMilliVolts(PIN_BAT) * 2;
    if (mv < 2500) return -1;
    int p = (int)((int)mv - 3300) * 100 / (4150 - 3300);
    return p < 0 ? 0 : (p > 100 ? 100 : p);
}

static bool i2c_has(uint8_t addr) {
    Wire.beginTransmission(addr);
    return Wire.endTransmission() == 0;
}

/* Welche Ausführung? Beim CC1101 schaltet GPIO 15 die Versorgung ein, danach antworten BQ27220 und
 * BQ25896 auf SDA 8 / SCL 18. Bei der älteren ist GPIO 15 die Hintergrundbeleuchtung (harmlos), dort
 * liegt I2C andersherum und an 0x55/0x6B antwortet niemand. */
static void detect(void) {
    pinMode(CC_PWR_EN, OUTPUT);
    digitalWrite(CC_PWR_EN, HIGH);
    pinMode(PIN_POWER_ON, OUTPUT);
    digitalWrite(PIN_POWER_ON, HIGH);
    delay(50);
    Wire.begin(CC_I2C_SDA, CC_I2C_SCL, 100000);
    cc1101 = i2c_has(BQ27220_ADDR) || i2c_has(BQ25896_ADDR);
    if (!cc1101) Wire.end();
    Serial.printf("T-Embed: Ausführung %s\n", cc1101 ? "CC1101" : "ältere (ES7210)");
}

void board_init(board_info_t *info) {
    detect();
    lcd_spi_cfg_t c = {};
    c.host = SPI2_HOST;
    c.miso = -1;
    if (cc1101) {
        /* alle anderen Teilnehmer am SPI-Bus abmelden */
        static const uint8_t cs[] = {CC_SD_CS, CC_LORA_CS, CC_NRF_CS};
        for (uint8_t p : cs) {
            pinMode(p, OUTPUT);
            digitalWrite(p, HIGH);
        }
        pinMode(CC_PN532_RST, OUTPUT);
        digitalWrite(CC_PN532_RST, HIGH);
        pinMode(CC_WS2812, OUTPUT);
        digitalWrite(CC_WS2812, LOW);
        pinMode(CC_USER_KEY, INPUT_PULLUP);
        pin_enc_a = CC_ENC_A;
        pin_enc_b = CC_ENC_B;
        pin_enc_btn = CC_ENC_BTN;
        ledcSetup(BL_CH, 5000, 8);
        ledcAttachPin(CC_LCD_BL, BL_CH);
        ledcWrite(BL_CH, 0);
        c.mosi = CC_SPI_MOSI;
        c.miso = CC_SPI_MISO;
        c.sck = CC_SPI_SCK;
        c.cs = CC_LCD_CS;
        c.dc = CC_LCD_DC;
        c.rst = -1;
        c.hz = 40 * 1000 * 1000;
    } else {
        pinMode(PIN_SD_CS, OUTPUT);
        digitalWrite(PIN_SD_CS, HIGH);
        pinMode(PIN_RADIO_CS, OUTPUT);
        digitalWrite(PIN_RADIO_CS, HIGH);
        pinMode(PIN_LED_CLK, OUTPUT);
        pinMode(PIN_LED_DI, OUTPUT);
        ledcSetup(BL_CH, 5000, 8);
        ledcAttachPin(PIN_LCD_BL, BL_CH);
        ledcWrite(BL_CH, 0);
        c.mosi = PIN_LCD_MOSI;
        c.sck = PIN_LCD_CLK;
        c.cs = PIN_LCD_CS;
        c.dc = PIN_LCD_DC;
        c.rst = PIN_LCD_RES;
        c.hz = 40 * 1000 * 1000;
    }
    board_status_led(0);
    c.init_bus = true;
    if (cc1101) {
        c.width = LCD_H;  /* hochkant */
        c.height = LCD_W;
        c.x_gap = 35;     /* 170 Spalten mittig im 240er Speicher des ST7789 */
        c.y_gap = 0;
        c.madctl = TEMBED_CC_MADCTL;
    } else {
        c.width = LCD_W;
        c.height = LCD_H;
        c.x_gap = 0;
        c.y_gap = 35;  /* 170 Zeilen mittig im 240er Speicher des ST7789 */
        c.madctl = TEMBED_MADCTL;
    }
    c.invert = TEMBED_INVERT;
    c.init = lcd_init_seq;
    c.buf_lines = 40;
    lcd_spi_init(&c);
    board_set_brightness(80);

    if (!cc1101) Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 400000);  /* für das Mikrofon (ES7210) */

    pinMode(pin_enc_a, INPUT_PULLUP);
    pinMode(pin_enc_b, INPUT_PULLUP);
    pinMode(pin_enc_btn, INPUT_PULLUP);
    enc_state = (digitalRead(pin_enc_a) << 1) | digitalRead(pin_enc_b);
    attachInterrupt(pin_enc_a, enc_isr, CHANGE);
    attachInterrupt(pin_enc_b, enc_isr, CHANGE);
    lv_indev_t *enc = lv_indev_create();
    lv_indev_set_type(enc, LV_INDEV_TYPE_ENCODER);
    lv_indev_set_read_cb(enc, encoder_read);

    info->name = cc1101 ? "T-Embed CC1101" : "T-Embed";
    info->width = cc1101 ? LCD_H : LCD_W;
    info->height = cc1101 ? LCD_W : LCD_H;
    info->has_touch = false;
    info->has_keyboard = false;
    info->has_ptt_key = true;  /* Drehknopf gedrückt halten (CC1101 auch Seitentaste) */
    info->has_battery = board_battery_percent() >= 0;
    info->monochrome = false;
}

void board_loop(void) {}

#endif  // BOARD_TEMBED
