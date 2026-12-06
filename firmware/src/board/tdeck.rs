//! LilyGO T-Deck und T-Deck Plus (ESP32-S3, ST7789 320×240, GT911-Touch, I2C-Tastatur, Trackball).
//! Pins und Init-Folge wie `src/board/board_tdeck.cpp` der Arduino-Firmware.

use core::ffi::c_void;
use core::sync::atomic::{AtomicI32, Ordering};
use std::time::Duration;

use esp_idf_svc::hal::delay::{Ets, FreeRtos};
use esp_idf_svc::hal::i2c::{I2cConfig, I2cDriver};
use esp_idf_svc::hal::peripherals::Peripherals;
use esp_idf_svc::hal::spi::{config::DriverConfig, Dma, SpiDriver};
use esp_idf_svc::hal::units::FromValueType;
use esp_idf_svc::sys as idf;
use log::info;

use super::lcd_spi::{self, LcdSpi};
use super::{Device, Input, Key, Touch};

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

/// Querlage wie TFT_eSPI setRotation(1) beim LilyGO-Beispiel
const TDECK_MADCTL: u8 = lcd_spi::MX | lcd_spi::MV;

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

static TB_X: AtomicI32 = AtomicI32::new(0);
static TB_Y: AtomicI32 = AtomicI32::new(0);

pub struct TDeck {
    _spi: SpiDriver<'static>,
    pub lcd: LcdSpi,
    i2c: I2cDriver<'static>,
    gt911: u8,
    kb_present: bool,
    backlight_level: u8,
    touch_down: bool,
    touch_xy: (i32, i32),
    tb_click: bool,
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

// ---------------------------------------------------------------- Trackball

/// Bit 0: Achse (0 = x, 1 = y), Bit 2: Richtung (+1, sonst −1)
unsafe extern "C" fn tb_isr(arg: *mut c_void) {
    let a = arg as usize;
    let d = if a & 4 != 0 { 1 } else { -1 };
    if a & 1 == 0 {
        TB_X.fetch_add(d, Ordering::Relaxed);
    } else {
        TB_Y.fetch_add(d, Ordering::Relaxed);
    }
}

fn trackball_init() -> anyhow::Result<()> {
    unsafe {
        let r = idf::gpio_install_isr_service(0);
        if r != idf::ESP_OK as i32 && r != idf::ESP_ERR_INVALID_STATE as i32 {
            idf::esp!(r)?;
        }
        for (pin, arg) in [
            (PIN_TB_LEFT, 0usize),
            (PIN_TB_RIGHT, 4),
            (PIN_TB_UP, 1),
            (PIN_TB_DOWN, 5),
        ] {
            gpio_in_pullup(pin);
            idf::gpio_set_intr_type(pin, idf::gpio_int_type_t_GPIO_INTR_NEGEDGE);
            idf::esp!(idf::gpio_isr_handler_add(
                pin,
                Some(tb_isr),
                arg as *mut c_void
            ))?;
            idf::gpio_intr_enable(pin);
        }
        gpio_in_pullup(PIN_TB_CLICK);
    }
    Ok(())
}

// ---------------------------------------------------------------- Start

impl TDeck {
    pub fn init(p: Peripherals) -> anyhow::Result<(Self, Device)> {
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
        let mut lcd = LcdSpi::new(&lcd_spi::Config {
            host: spi.host(),
            cs: PIN_TFT_CS,
            dc: PIN_TFT_DC,
            hz: LCD_SPI_HZ,
            width: LCD_W,
            height: LCD_H,
            madctl: TDECK_MADCTL,
            invert: true,
            init: LCD_INIT,
            buf_lines: LCD_BUF_LINES,
        })?;
        lcd.clear();
        FreeRtos::delay_ms(500); // Tastatur-Controller und Touch brauchen etwas zum Starten

        let i2c = I2cDriver::new(
            p.i2c0,
            pins.gpio18,
            pins.gpio8,
            &I2cConfig::new().baudrate(400.kHz().into()),
        )?;
        unsafe {
            idf::gpio_reset_pin(PIN_TOUCH_INT);
            idf::gpio_set_direction(PIN_TOUCH_INT, idf::gpio_mode_t_GPIO_MODE_INPUT);
        }
        let mut me = TDeck {
            _spi: spi,
            lcd,
            i2c,
            gt911: 0,
            kb_present: false,
            backlight_level: 0,
            touch_down: false,
            touch_xy: (0, 0),
            tb_click: false,
        };
        me.gt911 = if me.probe(GT911_ADDR1) {
            GT911_ADDR1
        } else if me.probe(GT911_ADDR2) {
            GT911_ADDR2
        } else {
            0
        };
        me.kb_present = me.probe(KB_ADDR);
        info!(
            "T-Deck: Touch {}, Tastatur {}",
            if me.gt911 != 0 {
                "gefunden"
            } else {
                "nicht gefunden"
            },
            if me.kb_present {
                "gefunden"
            } else {
                "nicht gefunden"
            }
        );
        trackball_init()?;

        let dev = Device {
            name: if cfg!(feature = "tdeck-plus") {
                "T-Deck Plus"
            } else {
                "T-Deck"
            },
            width: LCD_W,
            height: LCD_H,
            has_touch: me.gt911 != 0,
            has_keyboard: me.kb_present,
            has_ptt_key: true, // Trackball drücken und halten
            has_battery: false,
            monochrome: false,
            kb_release: false, // die Tastatur meldet kein Loslassen
        };
        Ok((me, dev))
    }

    fn probe(&mut self, a: u8) -> bool {
        self.i2c.write(a, &[], I2C_TIMEOUT).is_ok()
    }

    fn gt911_read(&mut self, reg: u16, buf: &mut [u8]) -> bool {
        self.i2c
            .write_read(self.gt911, &reg.to_be_bytes(), buf, I2C_TIMEOUT)
            .is_ok()
    }

    /// Ist die Tastatur (noch) angeschlossen?
    pub fn keyboard_present(&mut self) -> bool {
        self.kb_present = self.probe(KB_ADDR);
        self.kb_present
    }

    fn poll_touch(&mut self) -> Option<Touch> {
        if self.gt911 == 0 {
            return None;
        }
        let mut s = [0u8];
        // Ohne neue Daten (Bit 7) bleibt der letzte Zustand
        if !self.gt911_read(0x814E, &mut s) || s[0] & 0x80 == 0 {
            return None;
        }
        let mut down = false;
        if s[0] & 0x0F > 0 {
            let mut p = [0u8; 4];
            if self.gt911_read(0x8150, &mut p) {
                let rx = i16::from_le_bytes([p[0], p[1]]) as i32;
                let ry = i16::from_le_bytes([p[2], p[3]]) as i32;
                // Touch ist hochkant verbaut: erst auf die Querlage, dann auf die gewählte Drehung
                let bx = ry.clamp(0, LCD_W as i32 - 1);
                let by = (LCD_H as i32 - 1 - rx).clamp(0, LCD_H as i32 - 1);
                self.touch_xy =
                    lcd_spi::rotate_point(bx, by, LCD_W as i32, LCD_H as i32, self.lcd.rotation());
                down = true;
            }
        }
        let _ = self.i2c.write(self.gt911, &[0x81, 0x4E, 0], I2C_TIMEOUT);
        let changed = down != self.touch_down || down;
        self.touch_down = down;
        changed.then_some(Touch {
            x: self.touch_xy.0,
            y: self.touch_xy.1,
            down,
        })
    }

    fn poll_key(&mut self) -> Option<Key> {
        if !self.kb_present {
            return None;
        }
        let mut c = [0u8];
        if self.i2c.read(KB_ADDR, &mut c, I2C_TIMEOUT).is_err() || c[0] == 0 {
            return None;
        }
        Some(match c[0] {
            b'\r' | b'\n' => Key::Enter,
            0x08 => Key::Backspace,
            0x1B => Key::Escape,
            x => Key::Char(x as char),
        })
    }

    /// Alles, was seit dem letzten Aufruf an Eingaben kam
    pub fn poll(&mut self, out: &mut Vec<Input>) {
        if let Some(t) = self.poll_touch() {
            out.push(Input::Touch(t));
        }
        // Die Tastatur liefert ein Zeichen je Abfrage
        for _ in 0..4 {
            match self.poll_key() {
                Some(k) => out.push(Input::Key(k)),
                None => break,
            }
        }
        let (dx, dy) = (
            TB_X.swap(0, Ordering::Relaxed),
            TB_Y.swap(0, Ordering::Relaxed),
        );
        if dx != 0 || dy != 0 {
            out.push(Input::Trackball(dx, dy));
        }
        let click = unsafe { idf::gpio_get_level(PIN_TB_CLICK) } == 0;
        if click != self.tb_click {
            self.tb_click = click;
            out.push(Input::PttButton(click));
        }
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

    /// Bild um r × 90° im Uhrzeigersinn drehen; liefert die neue Größe
    pub fn set_rotation(&mut self, r: u8) -> (u16, u16) {
        self.lcd.set_rotation(r, LCD_W, LCD_H);
        (self.lcd.width, self.lcd.height)
    }
}
