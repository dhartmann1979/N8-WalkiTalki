// Siehe lcd_spi.h
#if defined(ARDUINO) && !defined(BOARD_TDECK)

#include "lcd_spi.h"

#include <Arduino.h>
#include <driver/spi_master.h>
#include <esp_heap_caps.h>
#include <esp_lcd_panel_io.h>

static esp_lcd_panel_io_handle_t io;
static lcd_spi_cfg_t cfg;

static bool IRAM_ATTR flush_done(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t *, void *ctx) {
    lv_display_flush_ready((lv_display_t *)ctx);
    return false;
}

static void flush_cb(lv_display_t *d, const lv_area_t *a, uint8_t *px) {
    lv_draw_sw_rgb565_swap(px, lv_area_get_size(a));
    int x1 = a->x1 + cfg.x_gap, x2 = a->x2 + cfg.x_gap;
    int y1 = a->y1 + cfg.y_gap, y2 = a->y2 + cfg.y_gap;
    uint8_t c[4] = {(uint8_t)(x1 >> 8), (uint8_t)x1, (uint8_t)(x2 >> 8), (uint8_t)x2};
    esp_lcd_panel_io_tx_param(io, 0x2A, c, 4);
    uint8_t r[4] = {(uint8_t)(y1 >> 8), (uint8_t)y1, (uint8_t)(y2 >> 8), (uint8_t)y2};
    esp_lcd_panel_io_tx_param(io, 0x2B, r, 4);
    /* läuft per DMA im Hintergrund; flush_done meldet LVGL das Ende */
    esp_lcd_panel_io_tx_color(io, 0x2C, px, lv_area_get_size(a) * 2);
}

static void send_init(const uint8_t *p) {
    while (p && *p != LCD_END) {
        uint8_t cmd = *p++;
        uint8_t n = *p++;
        esp_lcd_panel_io_tx_param(io, cmd, n & 0x7F ? p : NULL, n & 0x7F);
        p += n & 0x7F;
        if (n & LCD_DELAY) delay(120);
    }
}

lv_display_t *lcd_spi_init(const lcd_spi_cfg_t *c) {
    cfg = *c;
    size_t sz = (size_t)cfg.width * cfg.buf_lines * 2;
    if (cfg.init_bus) {
        spi_bus_config_t bus = {};
        bus.mosi_io_num = cfg.mosi;
        bus.miso_io_num = cfg.miso;
        bus.sclk_io_num = cfg.sck;
        bus.quadwp_io_num = -1;
        bus.quadhd_io_num = -1;
        bus.max_transfer_sz = sz + 8;
        ESP_ERROR_CHECK(spi_bus_initialize((spi_host_device_t)cfg.host, &bus, SPI_DMA_CH_AUTO));
    }

    lv_display_t *disp = lv_display_create(cfg.width, cfg.height);

    esp_lcd_panel_io_spi_config_t ioc = {};
    ioc.cs_gpio_num = cfg.cs;
    ioc.dc_gpio_num = cfg.dc;
    ioc.spi_mode = 0;
    ioc.pclk_hz = cfg.hz;
    ioc.trans_queue_depth = 10;
    ioc.on_color_trans_done = flush_done;
    ioc.user_ctx = disp;
    ioc.lcd_cmd_bits = 8;
    ioc.lcd_param_bits = 8;
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)cfg.host, &ioc, &io));

    if (cfg.rst >= 0) {
        pinMode(cfg.rst, OUTPUT);
        digitalWrite(cfg.rst, LOW);
        delay(20);
        digitalWrite(cfg.rst, HIGH);
        delay(120);
    }
    esp_lcd_panel_io_tx_param(io, 0x01, NULL, 0);  /* Software-Reset */
    delay(150);
    send_init(cfg.init);
    esp_lcd_panel_io_tx_param(io, 0x36, &cfg.madctl, 1);
    uint8_t pf = 0x55;  /* 16 Bit */
    esp_lcd_panel_io_tx_param(io, 0x3A, &pf, 1);
    esp_lcd_panel_io_tx_param(io, cfg.invert ? 0x21 : 0x20, NULL, 0);
    esp_lcd_panel_io_tx_param(io, 0x11, NULL, 0);  /* aufwachen */
    delay(120);
    esp_lcd_panel_io_tx_param(io, 0x29, NULL, 0);  /* Anzeige an */

    void *b1 = heap_caps_malloc(sz, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    void *b2 = heap_caps_malloc(sz, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(disp, b1, b2, sz, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(disp, flush_cb);
    return disp;
}

#endif
