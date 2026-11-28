// LilyGO T-Deck und T-Deck Plus (ESP32-S3, ST7789 320×240, GT911-Touch, I2C-Tastatur, Trackball).
// Pins nach LilyGO T-Deck „utilities.h“. Die Ausrichtung von Display und Touch lässt sich über
// die TDECK_*-Schalter unten anpassen, falls ein Gerät anders verbaut ist.
#if defined(BOARD_TDECK)

#include <Arduino.h>
#include <Wire.h>
#include <driver/spi_master.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_vendor.h>
#include <esp_heap_caps.h>

#include "board.h"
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
#ifndef TDECK_SWAP_XY
#define TDECK_SWAP_XY  1
#endif
#ifndef TDECK_MIRROR_X
#define TDECK_MIRROR_X 1
#endif
#ifndef TDECK_MIRROR_Y
#define TDECK_MIRROR_Y 0
#endif
#ifndef TDECK_INVERT
#define TDECK_INVERT   1
#endif

static esp_lcd_panel_handle_t panel;
static lv_display_t *disp;
static uint8_t gt911_addr;
static bool kb_present;

/* ---------------------------------------------------------------- Display */

static bool IRAM_ATTR flush_done(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *e, void *ctx) {
    lv_display_flush_ready((lv_display_t *)ctx);
    return false;
}

static void flush_cb(lv_display_t *d, const lv_area_t *a, uint8_t *px) {
    lv_draw_sw_rgb565_swap(px, lv_area_get_size(a));
    /* läuft per DMA im Hintergrund; flush_done meldet LVGL das Ende */
    esp_lcd_panel_draw_bitmap(panel, a->x1, a->y1, a->x2 + 1, a->y2 + 1, px);
}

static void display_init(void) {
    spi_bus_config_t bus = {};
    bus.mosi_io_num = PIN_SPI_MOSI;
    bus.miso_io_num = PIN_SPI_MISO;
    bus.sclk_io_num = PIN_SPI_SCK;
    bus.quadwp_io_num = -1;
    bus.quadhd_io_num = -1;
    bus.max_transfer_sz = LCD_W * LCD_BUF_LINES * 2 + 8;
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));

    disp = lv_display_create(LCD_W, LCD_H);

    esp_lcd_panel_io_handle_t io;
    esp_lcd_panel_io_spi_config_t ioc = {};
    ioc.cs_gpio_num = PIN_TFT_CS;
    ioc.dc_gpio_num = PIN_TFT_DC;
    ioc.spi_mode = 0;
    ioc.pclk_hz = LCD_SPI_HZ;
    ioc.trans_queue_depth = 10;
    ioc.on_color_trans_done = flush_done;
    ioc.user_ctx = disp;
    ioc.lcd_cmd_bits = 8;
    ioc.lcd_param_bits = 8;
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &ioc, &io));

    esp_lcd_panel_dev_config_t pc = {};
    pc.reset_gpio_num = -1;
#if ESP_IDF_VERSION_MAJOR >= 5
    pc.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB;
#else
    pc.color_space = ESP_LCD_COLOR_SPACE_RGB;
#endif
    pc.bits_per_pixel = 16;
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(io, &pc, &panel));
    esp_lcd_panel_reset(panel);
    esp_lcd_panel_init(panel);
    esp_lcd_panel_invert_color(panel, TDECK_INVERT);
    esp_lcd_panel_swap_xy(panel, TDECK_SWAP_XY);
    esp_lcd_panel_mirror(panel, TDECK_MIRROR_X, TDECK_MIRROR_Y);
#if ESP_IDF_VERSION_MAJOR >= 5
    esp_lcd_panel_disp_on_off(panel, true);
#else
    esp_lcd_panel_disp_off(panel, false);
#endif

    /* Zwei Puffer im internen DMA-RAM: LVGL zeichnet in den einen, während der andere übertragen wird */
    size_t sz = LCD_W * LCD_BUF_LINES * 2;
    void *b1 = heap_caps_malloc(sz, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    void *b2 = heap_caps_malloc(sz, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(disp, b1, b2, sz, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(disp, flush_cb);
}

/* Hintergrundbeleuchtung: Treiber mit 16 Stufen, gesteuert über Pulse (wie im LilyGO-Beispiel) */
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
    uint8_t st = 0;
    data->state = LV_INDEV_STATE_RELEASED;
    if (gt911_read_reg(0x814E, &st, 1) && (st & 0x80)) {
        if ((st & 0x0F) > 0) {
            uint8_t p[4];
            if (gt911_read_reg(0x8150, p, 4)) {
                int16_t rx = p[0] | (p[1] << 8), ry = p[2] | (p[3] << 8);
                /* Touch ist hochkant verbaut: auf die Querlage des Displays drehen */
                lx = ry;
                ly = LCD_H - 1 - rx;
                if (lx < 0) lx = 0;
                if (ly < 0) ly = 0;
                data->state = LV_INDEV_STATE_PRESSED;
            }
        }
        gt911_write_reg(0x814E, 0);
    }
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
    data->state = digitalRead(PIN_TB_CLICK) == LOW ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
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
    digitalWrite(PIN_POWER_ON, HIGH);  /* Peripherie (Tastatur, Funkmodul, …) einschalten */
    /* Gemeinsamer SPI-Bus: SD-Karte und Funkmodul abwählen */
    pinMode(PIN_SD_CS, OUTPUT);
    digitalWrite(PIN_SD_CS, HIGH);
    pinMode(PIN_RADIO_CS, OUTPUT);
    digitalWrite(PIN_RADIO_CS, HIGH);
    pinMode(PIN_TFT_BL, OUTPUT);
    digitalWrite(PIN_TFT_BL, LOW);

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
void board_status_led(int state) { (void)state; }

#endif  // BOARD_TDECK
