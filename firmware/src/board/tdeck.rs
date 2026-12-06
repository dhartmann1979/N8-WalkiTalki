//! LilyGO T-Deck und T-Deck Plus (ESP32-S3, ST7789 320×240, GT911-Touch, I2C-Tastatur, Trackball).
//! Pins und Init-Folge wie `src/board/board_tdeck.cpp` der Arduino-Firmware.

use core::ffi::c_void;
use core::ptr;
use core::sync::atomic::{AtomicBool, AtomicI32, AtomicPtr, AtomicU8, Ordering};
use std::sync::Mutex;
use std::time::Duration;

use esp_idf_svc::hal::delay::{Ets, FreeRtos};
use esp_idf_svc::hal::i2c::{I2cConfig, I2cDriver};
use esp_idf_svc::hal::peripherals::Peripherals;
use esp_idf_svc::hal::spi::{config::DriverConfig, Dma, SpiDriver};
use esp_idf_svc::hal::units::FromValueType;
use esp_idf_svc::sys as idf;
use log::info;

use crate::ui::{self, sys as lv};

const PIN_POWER_ON: i32 = 10;
const PIN_TFT_CS: i32 = 12;
const PIN_TFT_DC: i32 = 11;
const PIN_TFT_BL: i32 = 42;
const PIN_SD_CS: i32 = 39;
const PIN_RADIO_CS: i32 = 9;
const PIN_SPI_MISO: i32 = 38;
const PIN_TOUCH_INT: i32 = 16;
const PIN_TB_UP: i32 = 3;
const PIN_TB_DOWN: i32 = 15;
const PIN_TB_LEFT: i32 = 1;
const PIN_TB_RIGHT: i32 = 2;
const PIN_TB_CLICK: i32 = 0;

const KB_ADDR: u8 = 0x55;
const GT911_ADDR1: u8 = 0x5D;
const GT911_ADDR2: u8 = 0x14;

pub const LCD_W: u16 = 320;
pub const LCD_H: u16 = 240;
const LCD_SPI_HZ: u32 = 40_000_000;
const LCD_BUF_LINES: usize = 40;
const I2C_TIMEOUT: u32 = 20; // Ticks (1 ms bei 1000 Hz)

// MADCTL-Bits
const LCD_MX: u8 = 0x40;
const LCD_MV: u8 = 0x20;
/// Querlage wie TFT_eSPI setRotation(1) beim LilyGO-Beispiel
const TDECK_MADCTL: u8 = LCD_MX | LCD_MV;
const TDECK_INVERT: bool = true;

/// Init-Folge aus dem LilyGO-T-Deck-Beispiel (ST7789V): (Befehl, Daten, danach warten)
const LCD_INIT: &[(u8, &[u8], bool)] = &[
    (0x11, &[], true),
    (0xB2, &[0x0C, 0x0C, 0x00, 0x33, 0x33], false),
    (0xB7, &[0x75], false),
    (0xBB, &[0x1A], false),
    (0xC0, &[0x2C], false),
    (0xC2, &[0x01], false),
    (0xC3, &[0x13], false),
    (0xC4, &[0x20], false),
    (0xC6, &[0x0F], false),
    (0xD0, &[0xA4, 0xA1], false),
    (0xD6, &[0xA1], false),
    (
        0xE0,
        &[
            0xD0, 0x0D, 0x14, 0x0D, 0x0D, 0x09, 0x38, 0x44, 0x4E, 0x3A, 0x17, 0x18, 0x2F, 0x30,
        ],
        false,
    ),
    (
        0xE1,
        &[
            0xD0, 0x09, 0x0F, 0x08, 0x07, 0x14, 0x37, 0x44, 0x4D, 0x38, 0x15, 0x16, 0x2C, 0x3E,
        ],
        false,
    ),
];

static LCD_IO: AtomicPtr<c_void> = AtomicPtr::new(ptr::null_mut());
static MADCTL: AtomicU8 = AtomicU8::new(TDECK_MADCTL);
static MADCTL_DIRTY: AtomicBool = AtomicBool::new(false);
static TB_STEPS: AtomicI32 = AtomicI32::new(0);
static KB_PRESENT: AtomicBool = AtomicBool::new(false);

struct I2cBus {
    i2c: I2cDriver<'static>,
    gt911: u8,
}
static I2C: Mutex<Option<I2cBus>> = Mutex::new(None);

pub struct TDeck {
    _spi: SpiDriver<'static>,
    backlight_level: u8,
    pub has_touch: bool,
}

fn gpio_out(pin: i32, level: u32) {
    unsafe {
        idf::gpio_reset_pin(pin);
        idf::gpio_set_direction(pin, idf::gpio_mode_t_GPIO_MODE_OUTPUT);
        idf::gpio_set_level(pin, level);
    }
}

fn gpio_in_pullup(pin: i32) {
    unsafe {
        idf::gpio_reset_pin(pin);
        idf::gpio_set_direction(pin, idf::gpio_mode_t_GPIO_MODE_INPUT);
        idf::gpio_set_pull_mode(pin, idf::gpio_pull_mode_t_GPIO_PULLUP_ONLY);
    }
}

fn lcd_param(cmd: u8, data: &[u8]) {
    let io = LCD_IO.load(Ordering::Acquire) as idf::esp_lcd_panel_io_handle_t;
    let p = if data.is_empty() {
        ptr::null()
    } else {
        data.as_ptr() as *const c_void
    };
    unsafe {
        idf::esp_lcd_panel_io_tx_param(io, cmd as i32, p, data.len());
    }
}

/// DMA fertig: LVGL darf den Puffer wieder beschreiben
unsafe extern "C" fn flush_done(
    _io: idf::esp_lcd_panel_io_handle_t,
    _e: *mut idf::esp_lcd_panel_io_event_data_t,
    ctx: *mut c_void,
) -> bool {
    lv::lv_display_flush_ready(ctx as *mut lv::lv_display_t);
    false
}

unsafe extern "C" fn flush(_d: *mut lv::lv_display_t, a: *const lv::lv_area_t, px: *mut u8) {
    let a = &*a;
    let n = lv::lv_area_get_size(a);
    lv::lv_draw_sw_rgb565_swap(px as *mut c_void, n);
    if MADCTL_DIRTY.swap(false, Ordering::AcqRel) {
        lcd_param(0x36, &[MADCTL.load(Ordering::Acquire)]);
    }
    let (x1, x2, y1, y2) = (a.x1 as u16, a.x2 as u16, a.y1 as u16, a.y2 as u16);
    lcd_param(
        0x2A,
        &[(x1 >> 8) as u8, x1 as u8, (x2 >> 8) as u8, x2 as u8],
    );
    lcd_param(
        0x2B,
        &[(y1 >> 8) as u8, y1 as u8, (y2 >> 8) as u8, y2 as u8],
    );
    // läuft per DMA im Hintergrund; flush_done meldet LVGL das Ende
    let io = LCD_IO.load(Ordering::Acquire) as idf::esp_lcd_panel_io_handle_t;
    idf::esp_lcd_panel_io_tx_color(io, 0x2C, px as *const c_void, n as usize * 2);
}

fn display_init(host: idf::spi_host_device_t) -> anyhow::Result<()> {
    unsafe {
        let disp = lv::lv_display_create(LCD_W as i32, LCD_H as i32);
        let mut ioc: idf::esp_lcd_panel_io_spi_config_t = core::mem::zeroed();
        ioc.cs_gpio_num = PIN_TFT_CS;
        ioc.dc_gpio_num = PIN_TFT_DC;
        ioc.spi_mode = 0;
        ioc.pclk_hz = LCD_SPI_HZ;
        ioc.trans_queue_depth = 10;
        ioc.on_color_trans_done = Some(flush_done);
        ioc.user_ctx = disp as *mut c_void;
        ioc.lcd_cmd_bits = 8;
        ioc.lcd_param_bits = 8;
        let mut io: idf::esp_lcd_panel_io_handle_t = ptr::null_mut();
        idf::esp!(idf::esp_lcd_new_panel_io_spi(host as _, &ioc, &mut io))?;
        LCD_IO.store(io as *mut c_void, Ordering::Release);

        lcd_param(0x01, &[]); // Software-Reset
        FreeRtos::delay_ms(150);
        for (cmd, data, wait) in LCD_INIT {
            lcd_param(*cmd, data);
            if *wait {
                FreeRtos::delay_ms(120);
            }
        }
        lcd_param(0x36, &[TDECK_MADCTL]);
        lcd_param(0x3A, &[0x55]); // 16 Bit
        lcd_param(if TDECK_INVERT { 0x21 } else { 0x20 }, &[]);
        lcd_param(0x11, &[]); // aufwachen
        FreeRtos::delay_ms(120);
        lcd_param(0x29, &[]); // Anzeige an

        let sz = LCD_W as usize * LCD_BUF_LINES * 2;
        let caps = idf::MALLOC_CAP_DMA | idf::MALLOC_CAP_INTERNAL;
        let b1 = idf::heap_caps_malloc(sz, caps);
        let b2 = idf::heap_caps_malloc(sz, caps);
        anyhow::ensure!(
            !b1.is_null() && !b2.is_null(),
            "kein DMA-Speicher für das Display"
        );
        lv::lv_display_set_color_format(disp, ui::COLOR_FORMAT_RGB565 as _);
        lv::lv_display_set_buffers(disp, b1, b2, sz as u32, ui::RENDER_PARTIAL as _);
        lv::lv_display_set_flush_cb(disp, Some(flush));
    }
    Ok(())
}

// ---------------------------------------------------------------- Touch (GT911)

fn gt911_read(bus: &mut I2cBus, reg: u16, buf: &mut [u8]) -> bool {
    bus.i2c
        .write_read(bus.gt911, &reg.to_be_bytes(), buf, I2C_TIMEOUT)
        .is_ok()
}

unsafe extern "C" fn touch_read(_i: *mut lv::lv_indev_t, data: *mut lv::lv_indev_data_t) {
    static STATE: Mutex<(i32, i32, bool)> = Mutex::new((0, 0, false));
    let mut st = STATE.lock().unwrap();
    if let Some(bus) = I2C.lock().unwrap().as_mut() {
        let mut s = [0u8];
        // Ohne neue Daten (Bit 7) den letzten Zustand behalten, sonst erkennt LVGL kein Wischen
        if gt911_read(bus, 0x814E, &mut s) && s[0] & 0x80 != 0 {
            st.2 = false;
            if s[0] & 0x0F > 0 {
                let mut p = [0u8; 4];
                if gt911_read(bus, 0x8150, &mut p) {
                    let rx = i16::from_le_bytes([p[0], p[1]]) as i32;
                    let ry = i16::from_le_bytes([p[2], p[3]]) as i32;
                    // Touch ist hochkant verbaut: auf die Querlage des Displays drehen
                    st.0 = ry.clamp(0, LCD_W as i32 - 1);
                    st.1 = (LCD_H as i32 - 1 - rx).clamp(0, LCD_H as i32 - 1);
                    st.2 = true;
                }
            }
            let _ = bus.i2c.write(bus.gt911, &[0x81, 0x4E, 0], I2C_TIMEOUT);
        }
    }
    let d = &mut *data;
    d.state = if st.2 {
        ui::STATE_PRESSED
    } else {
        ui::STATE_RELEASED
    } as _;
    d.point.x = st.0;
    d.point.y = st.1;
}

// ---------------------------------------------------------------- Tastatur (I2C, ESP32-C3)

unsafe extern "C" fn keyboard_read(_i: *mut lv::lv_indev_t, data: *mut lv::lv_indev_data_t) {
    static LAST: Mutex<(u32, bool)> = Mutex::new((0, false));
    let d = &mut *data;
    let mut last = LAST.lock().unwrap();
    if last.1 {
        // jede Taste kommt als Druck + Loslassen
        last.1 = false;
        d.key = last.0;
        d.state = ui::STATE_RELEASED as _;
        return;
    }
    d.state = ui::STATE_RELEASED as _;
    if !KB_PRESENT.load(Ordering::Relaxed) {
        return;
    }
    let mut c = [0u8];
    let ok = I2C
        .lock()
        .unwrap()
        .as_mut()
        .map(|b| b.i2c.read(KB_ADDR, &mut c, I2C_TIMEOUT).is_ok());
    if ok != Some(true) || c[0] == 0 {
        return;
    }
    let k = match c[0] {
        b'\r' | b'\n' => ui::KEY_ENTER,
        0x08 => ui::KEY_BACKSPACE,
        0x1B => ui::KEY_ESC,
        x => x as u32,
    };
    if crate::board::key_hook(k, true) {
        return; // PTT-Taste
    }
    *last = (k, true);
    d.key = k;
    d.state = ui::STATE_PRESSED as _;
}

// ---------------------------------------------------------------- Trackball

unsafe extern "C" fn tb_isr(arg: *mut c_void) {
    TB_STEPS.fetch_add(arg as isize as i32, Ordering::Relaxed);
}

unsafe extern "C" fn trackball_read(_i: *mut lv::lv_indev_t, data: *mut lv::lv_indev_data_t) {
    let d = &mut *data;
    d.enc_diff = TB_STEPS.swap(0, Ordering::Relaxed) as i16;
    // gedrückt halten = PTT, wenn die PTT-Taste im Fokus ist
    let pressed = idf::gpio_get_level(PIN_TB_CLICK) == 0;
    d.state = if pressed {
        ui::STATE_PRESSED
    } else {
        ui::STATE_RELEASED
    } as _;
}

fn trackball_init() -> anyhow::Result<()> {
    unsafe {
        let r = idf::gpio_install_isr_service(0);
        if r != idf::ESP_OK as i32 && r != idf::ESP_ERR_INVALID_STATE as i32 {
            idf::esp!(r)?;
        }
        for (pin, dir) in [
            (PIN_TB_UP, -1),
            (PIN_TB_LEFT, -1),
            (PIN_TB_DOWN, 1),
            (PIN_TB_RIGHT, 1),
        ] {
            gpio_in_pullup(pin);
            idf::gpio_set_intr_type(pin, idf::gpio_int_type_t_GPIO_INTR_NEGEDGE);
            idf::esp!(idf::gpio_isr_handler_add(
                pin,
                Some(tb_isr),
                dir as isize as *mut c_void
            ))?;
            idf::gpio_intr_enable(pin);
        }
        gpio_in_pullup(PIN_TB_CLICK);
    }
    Ok(())
}

// ---------------------------------------------------------------- Start

impl TDeck {
    pub fn init(p: Peripherals) -> anyhow::Result<(Self, ui::Device)> {
        gpio_out(PIN_POWER_ON, 1); // Peripherie (Display, Tastatur, Funkmodul, …) einschalten
                                   // Gemeinsamer SPI-Bus: SD-Karte und Funkmodul abwählen
        gpio_out(PIN_SD_CS, 1);
        gpio_out(PIN_RADIO_CS, 1);
        gpio_out(PIN_TFT_CS, 1);
        gpio_in_pullup(PIN_SPI_MISO);
        gpio_out(PIN_TFT_BL, 0);
        FreeRtos::delay_ms(200); // Display-Controller hochkommen lassen

        let pins = p.pins;
        let spi = SpiDriver::new(
            p.spi2,
            pins.gpio40,
            pins.gpio41,
            Some(pins.gpio38),
            &DriverConfig::new().dma(Dma::Auto(LCD_W as usize * LCD_BUF_LINES * 2 + 8)),
        )?;
        info!("T-Deck: Display …");
        display_init(spi.host())?;
        let mut me = TDeck {
            _spi: spi,
            backlight_level: 0,
            has_touch: false,
        };
        me.set_brightness(80);
        info!("T-Deck: Display fertig, Licht an");
        FreeRtos::delay_ms(500); // Tastatur-Controller und Touch brauchen etwas zum Starten

        let i2c = I2cDriver::new(
            p.i2c0,
            pins.gpio18,
            pins.gpio8,
            &I2cConfig::new().baudrate(400.kHz().into()),
        )?;
        let mut bus = I2cBus { i2c, gt911: 0 };
        unsafe {
            idf::gpio_reset_pin(PIN_TOUCH_INT);
            idf::gpio_set_direction(PIN_TOUCH_INT, idf::gpio_mode_t_GPIO_MODE_INPUT);
        }
        let probe = |b: &mut I2cBus, a: u8| b.i2c.write(a, &[], I2C_TIMEOUT).is_ok();
        bus.gt911 = if probe(&mut bus, GT911_ADDR1) {
            GT911_ADDR1
        } else if probe(&mut bus, GT911_ADDR2) {
            GT911_ADDR2
        } else {
            0
        };
        me.has_touch = bus.gt911 != 0;
        KB_PRESENT.store(probe(&mut bus, KB_ADDR), Ordering::Relaxed);
        info!(
            "T-Deck: Touch {}, Tastatur {}",
            if me.has_touch {
                "gefunden"
            } else {
                "nicht gefunden"
            },
            if KB_PRESENT.load(Ordering::Relaxed) {
                "gefunden"
            } else {
                "nicht gefunden"
            }
        );
        *I2C.lock().unwrap() = Some(bus);
        trackball_init()?;

        let dev = ui::Device {
            name: if cfg!(feature = "tdeck-plus") {
                c"T-Deck Plus"
            } else {
                c"T-Deck"
            },
            width: LCD_W,
            height: LCD_H,
            has_touch: me.has_touch,
            has_keyboard: KB_PRESENT.load(Ordering::Relaxed),
            has_ptt_key: true, // Trackball drücken und halten
            has_battery: false,
            monochrome: false,
        };
        Ok((me, dev))
    }

    /// Eingabegeräte für LVGL anlegen (nach dem Display, vor `ui::init`); liefert Tastatur und Trackball
    /// für die Eingabegruppe.
    pub fn create_indevs(&self) -> Vec<*mut lv::lv_indev_t> {
        if self.has_touch {
            ui::add_indev(ui::INDEV_POINTER, touch_read);
        }
        vec![
            ui::add_indev(ui::INDEV_KEYPAD, keyboard_read),
            ui::add_indev(ui::INDEV_ENCODER, trackball_read),
        ]
    }

    /// Ist die Tastatur (noch) angeschlossen?
    pub fn keyboard_present(&self) -> bool {
        let p = I2C
            .lock()
            .unwrap()
            .as_mut()
            .map(|b| b.i2c.write(KB_ADDR, &[], I2C_TIMEOUT).is_ok())
            .unwrap_or(false);
        KB_PRESENT.store(p, Ordering::Relaxed);
        p
    }

    /// Hintergrundbeleuchtung: Treiber mit 16 Stufen, gesteuert über Pulse (wie im LilyGO-Beispiel)
    pub fn set_brightness(&mut self, percent: u8) {
        const STEPS: u8 = 16;
        let value = if percent == 0 {
            0
        } else {
            1 + (percent as u32 * (STEPS as u32 - 1) / 100) as u8
        };
        unsafe {
            if value == 0 {
                idf::gpio_set_level(PIN_TFT_BL, 0);
                std::thread::sleep(Duration::from_millis(3));
                self.backlight_level = 0;
                return;
            }
            if self.backlight_level == 0 {
                idf::gpio_set_level(PIN_TFT_BL, 1);
                self.backlight_level = STEPS;
                Ets::delay_us(30);
            }
            let from = (STEPS - self.backlight_level) as i32;
            let to = (STEPS - value) as i32;
            let num = (STEPS as i32 + to - from) % STEPS as i32;
            for _ in 0..num {
                idf::gpio_set_level(PIN_TFT_BL, 0);
                idf::gpio_set_level(PIN_TFT_BL, 1);
            }
        }
        self.backlight_level = value;
    }

    /// Bild um r × 90° im Uhrzeigersinn drehen (folgt in einem späteren Schritt; MADCTL wird schon
    /// vor der nächsten Übertragung gesendet)
    #[allow(dead_code)]
    pub fn set_madctl(&self, m: u8) {
        MADCTL.store(m, Ordering::Release);
        MADCTL_DIRTY.store(true, Ordering::Release);
    }
}
