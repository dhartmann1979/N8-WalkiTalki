//! SPI-Display (ST7789 und verwandte) über `esp_lcd`: Slint rendert Zeile für Zeile, wir sammeln die
//! Zeilen in zwei DMA-Puffern und schicken sie im Hintergrund zum Display, während der nächste Block
//! gerechnet wird. Gezeichnet wird nur, was sich geändert hat (der Display-Speicher behält den Rest).

use core::ffi::c_void;
use core::ops::Range;
use core::ptr;
use core::sync::atomic::{AtomicU32, Ordering};

use esp_idf_svc::hal::delay::FreeRtos;
use esp_idf_svc::sys as idf;
use n8_ui::slint::platform::software_renderer::{LineBufferProvider, Rgb565Pixel};

// MADCTL-Bits
pub const MY: u8 = 0x80;
pub const MX: u8 = 0x40;
pub const MV: u8 = 0x20;

/// Fertige Farbübertragungen (zählt im Interrupt hoch)
static DONE: AtomicU32 = AtomicU32::new(0);

unsafe extern "C" fn color_done(
    _io: idf::esp_lcd_panel_io_handle_t,
    _e: *mut idf::esp_lcd_panel_io_event_data_t,
    _ctx: *mut c_void,
) -> bool {
    DONE.fetch_add(1, Ordering::Release);
    false
}

pub struct Config {
    pub host: idf::spi_host_device_t,
    pub cs: i32,
    pub dc: i32,
    pub hz: u32,
    /// Breite und Höhe in der Grundlage (Drehung 0)
    pub width: u16,
    pub height: u16,
    pub madctl: u8,
    pub invert: bool,
    pub init: &'static [(u8, &'static [u8], bool)],
    pub buf_lines: usize,
}

pub struct LcdSpi {
    io: idf::esp_lcd_panel_io_handle_t,
    bufs: [*mut Rgb565Pixel; 2],
    buf_px: usize,
    base_madctl: u8,
    /// Breite und Höhe in der aktuellen Drehung
    pub width: u16,
    pub height: u16,
    rotation: u8,
    madctl_dirty: bool,
    madctl: u8,
    // Block, der gerade gefüllt wird
    cur: usize,
    y0: usize,
    lines: usize,
    x: Range<usize>,
    sent: [u32; 2],
    seq: u32,
}

/// Lineare Abbildung logisch (x, y) → Speicher (Spalte, Zeile) für MADCTL m: erst MV tauschen, dann
/// MX/MY spiegeln (wie `madctl_mat` in `src/board/lcd_spi.cpp`)
fn madctl_mat(m: u8) -> [i32; 4] {
    let sx = if m & MX != 0 { -1 } else { 1 };
    let sy = if m & MY != 0 { -1 } else { 1 };
    if m & MV != 0 {
        [0, sx, sy, 0]
    } else {
        [sx, 0, 0, sy]
    }
}

/// MADCTL für das um r × 90° im Uhrzeigersinn gedrehte Bild
pub fn rotate_madctl(base: u8, r: u8) -> u8 {
    // logisch (lx, ly) → Grundlage (bx, by), nur der lineare Teil
    const R: [[i32; 4]; 4] = [[1, 0, 0, 1], [0, -1, 1, 0], [-1, 0, 0, -1], [0, 1, -1, 0]];
    let b = madctl_mat(base);
    let r = R[(r & 3) as usize];
    let want = [
        b[0] * r[0] + b[1] * r[2],
        b[0] * r[1] + b[1] * r[3],
        b[2] * r[0] + b[3] * r[2],
        b[2] * r[1] + b[3] * r[3],
    ];
    (0..8u8)
        .map(|i| {
            (if i & 1 != 0 { MX } else { 0 })
                | (if i & 2 != 0 { MY } else { 0 })
                | (if i & 4 != 0 { MV } else { 0 })
        })
        .find(|&c| madctl_mat(c) == want)
        .map(|c| c | (base & !(MX | MY | MV)))
        .unwrap_or(base)
}

/// Punkt der Grundlage (bx, by) in die Lage nach Drehung r umrechnen (für den Touch)
pub fn rotate_point(bx: i32, by: i32, w0: i32, h0: i32, r: u8) -> (i32, i32) {
    match r & 3 {
        1 => (by, w0 - 1 - bx),
        2 => (w0 - 1 - bx, h0 - 1 - by),
        3 => (h0 - 1 - by, bx),
        _ => (bx, by),
    }
}

impl LcdSpi {
    pub fn new(c: &Config) -> anyhow::Result<Self> {
        unsafe {
            let mut ioc: idf::esp_lcd_panel_io_spi_config_t = core::mem::zeroed();
            ioc.cs_gpio_num = c.cs;
            ioc.dc_gpio_num = c.dc;
            ioc.spi_mode = 0;
            ioc.pclk_hz = c.hz;
            ioc.trans_queue_depth = 10;
            ioc.on_color_trans_done = Some(color_done);
            ioc.lcd_cmd_bits = 8;
            ioc.lcd_param_bits = 8;
            let mut io: idf::esp_lcd_panel_io_handle_t = ptr::null_mut();
            idf::esp!(idf::esp_lcd_new_panel_io_spi(c.host as _, &ioc, &mut io))?;

            let buf_px = c.width.max(c.height) as usize * c.buf_lines;
            let caps = idf::MALLOC_CAP_DMA | idf::MALLOC_CAP_INTERNAL;
            let b1 = idf::heap_caps_malloc(buf_px * 2, caps) as *mut Rgb565Pixel;
            let b2 = idf::heap_caps_malloc(buf_px * 2, caps) as *mut Rgb565Pixel;
            anyhow::ensure!(
                !b1.is_null() && !b2.is_null(),
                "kein DMA-Speicher für das Display"
            );

            let me = LcdSpi {
                io,
                bufs: [b1, b2],
                buf_px,
                base_madctl: c.madctl,
                width: c.width,
                height: c.height,
                rotation: 0,
                madctl_dirty: false,
                madctl: c.madctl,
                cur: 0,
                y0: 0,
                lines: 0,
                x: 0..0,
                sent: [0; 2],
                seq: 0,
            };
            me.param(0x01, &[]); // Software-Reset
            FreeRtos::delay_ms(150);
            for (cmd, data, wait) in c.init {
                me.param(*cmd, data);
                if *wait {
                    FreeRtos::delay_ms(120);
                }
            }
            me.param(0x36, &[c.madctl]);
            me.param(0x3A, &[0x55]); // 16 Bit
            me.param(if c.invert { 0x21 } else { 0x20 }, &[]);
            me.param(0x11, &[]); // aufwachen
            FreeRtos::delay_ms(120);
            me.param(0x29, &[]); // Anzeige an
            Ok(me)
        }
    }

    fn param(&self, cmd: u8, data: &[u8]) {
        let p = if data.is_empty() {
            ptr::null()
        } else {
            data.as_ptr() as *const c_void
        };
        unsafe {
            idf::esp_lcd_panel_io_tx_param(self.io, cmd as i32, p, data.len());
        }
    }

    /// Drehung r × 90° im Uhrzeigersinn; Breite und Höhe tauschen bei 90°/270°
    pub fn set_rotation(&mut self, r: u8, w0: u16, h0: u16) {
        self.rotation = r & 3;
        self.madctl = rotate_madctl(self.base_madctl, r);
        self.madctl_dirty = true;
        (self.width, self.height) = if r & 1 != 0 { (h0, w0) } else { (w0, h0) };
    }

    pub fn rotation(&self) -> u8 {
        self.rotation
    }

    fn wait(&self, i: usize) {
        while (DONE.load(Ordering::Acquire).wrapping_sub(self.sent[i]) as i32) < 0 {
            FreeRtos::delay_ms(1);
        }
    }

    /// Gefüllten Block senden (läuft per DMA im Hintergrund)
    fn flush(&mut self) {
        if self.lines == 0 {
            return;
        }
        let w = self.x.len();
        let n = w * self.lines;
        let buf = unsafe { core::slice::from_raw_parts_mut(self.bufs[self.cur], n) };
        // Display erwartet die Farbe mit dem höheren Byte zuerst
        for p in buf.iter_mut() {
            p.0 = p.0.swap_bytes();
        }
        if self.madctl_dirty {
            self.madctl_dirty = false;
            self.param(0x36, &[self.madctl]);
        }
        let (x1, x2) = (self.x.start as u16, (self.x.end - 1) as u16);
        let (y1, y2) = (self.y0 as u16, (self.y0 + self.lines - 1) as u16);
        self.param(
            0x2A,
            &[(x1 >> 8) as u8, x1 as u8, (x2 >> 8) as u8, x2 as u8],
        );
        self.param(
            0x2B,
            &[(y1 >> 8) as u8, y1 as u8, (y2 >> 8) as u8, y2 as u8],
        );
        self.seq = self.seq.wrapping_add(1);
        self.sent[self.cur] = self.seq;
        unsafe {
            idf::esp_lcd_panel_io_tx_color(self.io, 0x2C, buf.as_ptr() as *const c_void, n * 2);
        }
        self.cur ^= 1;
        self.lines = 0;
    }

    /// Nach dem Rendern: den letzten Block senden
    pub fn finish(&mut self) {
        self.flush();
    }

    /// Ganze Fläche schwarz (vor dem ersten Bild)
    pub fn clear(&mut self) {
        let (w, h) = (self.width as usize, self.height as usize);
        let mut this = &mut *self;
        for y in 0..h {
            this.process_line(y, 0..w, |l| l.fill(Rgb565Pixel(0)));
        }
        self.finish();
    }
}

impl LineBufferProvider for &mut LcdSpi {
    type TargetPixel = Rgb565Pixel;

    fn process_line(
        &mut self,
        line: usize,
        range: Range<usize>,
        render_fn: impl FnOnce(&mut [Rgb565Pixel]),
    ) {
        let w = range.len();
        if w == 0 {
            return;
        }
        let cap = self.buf_px / w;
        if self.lines > 0 && (range != self.x || line != self.y0 + self.lines || self.lines >= cap)
        {
            self.flush();
        }
        if self.lines == 0 {
            // Puffer erst wieder füllen, wenn seine letzte Übertragung fertig ist
            self.wait(self.cur);
            self.y0 = line;
            self.x = range;
        }
        let off = self.lines * w;
        let buf = unsafe { core::slice::from_raw_parts_mut(self.bufs[self.cur].add(off), w) };
        render_fn(buf);
        self.lines += 1;
    }
}
