//! Farbprofile und Funkgerät-Designs – 1:1 aus dem N8-Client (über `src/ui/n8_theme.c`).

/// Farben als 0xAARRGGBB wie in Flutter
pub struct Preset {
    pub key: &'static str,
    pub name: &'static str,
    pub accent: u32,
    pub accent2: u32,
    pub background: u32,
    pub glow1: u32,
    pub glow2: u32,
    pub glow3: u32,
    pub text: u32,
    pub panel: u32,
}

pub struct Skin {
    pub id: &'static str,
    pub name: &'static str,
    pub note: &'static str,
    pub body_top: u32,
    pub body_bottom: u32,
    pub body_border: u32,
    pub label: u32,
    pub badge_top: u32,
    pub badge_bottom: u32,
    pub badge_text: u32,
    pub radius: u8,
    pub screw: u32,
    pub lcd_top: u32,
    pub lcd_bottom: u32,
    pub lcd_border: u32,
    pub text: u32,
    pub bright: u32,
    pub accent: u32,
    pub glow: u32,
    /// Deckkraft der Rasterzeilen 0..255
    pub scan: u8,
    /// 7-Segment-Ziffern für Uhr und Laufzeit
    pub segment: bool,
    /// helles Display, dunkle Schrift
    pub light_lcd: bool,
    /// helles Gehäuse
    pub light_body: bool,
}

const fn p(key: &'static str, name: &'static str, c: [u32; 8]) -> Preset {
    Preset {
        key,
        name,
        accent: c[0],
        accent2: c[1],
        background: c[2],
        glow1: c[3],
        glow2: c[4],
        glow3: c[5],
        text: c[6],
        panel: c[7],
    }
}

pub const PRESETS: [Preset; 7] = [
    p(
        "n8",
        "N8 Night",
        [
            0xFF5AC8FA, 0xFF9BD8FF, 0xFF070B17, 0xFF0A84FF, 0xFFBF5AF2, 0xFF30D158, 0xFFF5F7FB,
            0xFFFFFFFF,
        ],
    ),
    p(
        "ocean",
        "Ocean",
        [
            0xFF22D3EE, 0xFF99F6E4, 0xFF04121C, 0xFF0EA5E9, 0xFF14B8A6, 0xFF3B82F6, 0xFFEFFBFA,
            0xFFE6FFFB,
        ],
    ),
    p(
        "aurora",
        "Aurora",
        [
            0xFF34D399, 0xFFBEF264, 0xFF04130E, 0xFF10B981, 0xFF22D3EE, 0xFFA3E635, 0xFFF0FDF4,
            0xFFECFDF5,
        ],
    ),
    p(
        "ember",
        "Ember",
        [
            0xFFFB923C, 0xFFFDE68A, 0xFF140906, 0xFFF97316, 0xFFEF4444, 0xFFFACC15, 0xFFFFF7ED,
            0xFFFFF1E6,
        ],
    ),
    p(
        "violet",
        "Violet",
        [
            0xFFC084FC, 0xFFF0ABFC, 0xFF0D0918, 0xFF8B5CF6, 0xFFEC4899, 0xFF6366F1, 0xFFFAF5FF,
            0xFFF5ECFF,
        ],
    ),
    p(
        "graphite",
        "Graphite",
        [
            0xFFA3B1C6, 0xFFE2E8F0, 0xFF0B0C0F, 0xFF64748B, 0xFF475569, 0xFF94A3B8, 0xFFF1F5F9,
            0xFFFFFFFF,
        ],
    ),
    p(
        "daylight",
        "Daylight",
        [
            0xFF0A6FD6, 0xFF5E5CE6, 0xFFEEF3F9, 0xFF7CC4FF, 0xFFD6B4FF, 0xFF9DE8B6, 0xFF152235,
            0xFFFFFFFF,
        ],
    ),
];

const BASE: Skin = Skin {
    id: "",
    name: "",
    note: "",
    body_top: 0,
    body_bottom: 0,
    body_border: 0,
    label: 0,
    badge_top: 0,
    badge_bottom: 0,
    badge_text: 0,
    radius: 22,
    screw: 0xFF8A919C,
    lcd_top: 0,
    lcd_bottom: 0,
    lcd_border: 0,
    text: 0,
    bright: 0,
    accent: 0,
    glow: 0,
    scan: 0,
    segment: false,
    light_lcd: false,
    light_body: false,
};

pub const SKINS: [Skin; 7] = [
    Skin {
        id: "n8",
        name: "N8 Nacht",
        note: "Glas-Optik der N8-Portale, cyanfarbenes Display",
        body_top: 0xEB2A3042,
        body_bottom: 0xF5141824,
        body_border: 0x1AFFFFFF,
        label: 0x9EFFFFFF,
        badge_top: 0xFF5AC8FA,
        badge_bottom: 0xFF2A8BD8,
        badge_text: 0xFF0B1224,
        lcd_top: 0xFF0A1A24,
        lcd_bottom: 0xFF07121B,
        lcd_border: 0x405AC8FA,
        text: 0xFFCFEFFF,
        bright: 0xFFF4FBFF,
        accent: 0xFF8FDCFF,
        glow: 0x295AC8FA,
        scan: 6,
        ..BASE
    },
    Skin {
        id: "amber",
        name: "Bernstein-LCD",
        note: "Klassisches Funkgerät mit orange beleuchtetem Display",
        body_top: 0xFF2E2F33,
        body_bottom: 0xFF151618,
        body_border: 0x22FFFFFF,
        label: 0xFFB9BCC2,
        badge_top: 0xFFFFB74D,
        badge_bottom: 0xFFE68A1E,
        badge_text: 0xFF231200,
        lcd_top: 0xFFFFB955,
        lcd_bottom: 0xFFF29A2E,
        lcd_border: 0xFF1A1206,
        text: 0xFF3A1F00,
        bright: 0xFF1C0E00,
        accent: 0xFF5A3000,
        glow: 0x55FFF3D6,
        segment: true,
        light_lcd: true,
        ..BASE
    },
    Skin {
        id: "green",
        name: "Grün-LCD",
        note: "Handfunkgerät mit grün hinterleuchtetem Display",
        body_top: 0xFF26282A,
        body_bottom: 0xFF101112,
        body_border: 0x1FFFFFFF,
        label: 0xFFA9AFB6,
        badge_top: 0xFF9CCC65,
        badge_bottom: 0xFF689F38,
        badge_text: 0xFF0E1E05,
        lcd_top: 0xFFCDE7A8,
        lcd_bottom: 0xFF9FCB69,
        lcd_border: 0xFF151A10,
        text: 0xFF1F3B0C,
        bright: 0xFF0F2405,
        accent: 0xFF2F5E14,
        glow: 0x44F4FFE6,
        segment: true,
        light_lcd: true,
        ..BASE
    },
    Skin {
        id: "oled",
        name: "OLED Schwarz",
        note: "Tiefschwarzes Display, gestochen scharfe Schrift",
        body_top: 0xFF1D1E21,
        body_bottom: 0xFF0B0B0D,
        body_border: 0x26FFFFFF,
        label: 0xFF9EA4AD,
        badge_top: 0xFFE6E9EE,
        badge_bottom: 0xFFAEB4BD,
        badge_text: 0xFF0B0B0D,
        radius: 18,
        lcd_top: 0xFF000000,
        lcd_bottom: 0xFF040507,
        lcd_border: 0x33FFFFFF,
        text: 0xFFDCE3EA,
        bright: 0xFFFFFFFF,
        accent: 0xFF7FD3FF,
        glow: 0x00000000,
        ..BASE
    },
    Skin {
        id: "field",
        name: "Feldfunk Oliv",
        note: "Olivgrünes Gehäuse, Phosphor-Display mit Rasterzeilen",
        body_top: 0xFF4E5624,
        body_bottom: 0xFF2D3313,
        body_border: 0xFF6E7836,
        label: 0xFFDDE2C2,
        badge_top: 0xFFC8CFA0,
        badge_bottom: 0xFF8E9862,
        badge_text: 0xFF1E230B,
        radius: 14,
        screw: 0xFFB8BE9C,
        lcd_top: 0xFF071A0C,
        lcd_bottom: 0xFF031106,
        lcd_border: 0xFF1C2A12,
        text: 0xFF7CFC8E,
        bright: 0xFFC0FFC8,
        accent: 0xFF4FE07D,
        glow: 0x2E4FE07D,
        scan: 18,
        segment: true,
        ..BASE
    },
    Skin {
        id: "arctic",
        name: "Arktis Weiß",
        note: "Helles Gehäuse und blau-graues Display",
        body_top: 0xFFEDF1F5,
        body_bottom: 0xFFC7D0DA,
        body_border: 0xFFAEB8C4,
        label: 0xFF3D4958,
        badge_top: 0xFF2E7DD1,
        badge_bottom: 0xFF1B5FA8,
        badge_text: 0xFFFFFFFF,
        screw: 0xFF8C97A5,
        lcd_top: 0xFFE3EDF4,
        lcd_bottom: 0xFFC9DAE6,
        lcd_border: 0xFF7E8C9C,
        text: 0xFF223344,
        bright: 0xFF0B1826,
        accent: 0xFF1E6FB8,
        glow: 0x66FFFFFF,
        light_lcd: true,
        light_body: true,
        ..BASE
    },
    Skin {
        id: "nixie",
        name: "Röhre & Holz",
        note: "Nussbaum-Gehäuse und orange glühende Anzeige",
        body_top: 0xFF6B4329,
        body_bottom: 0xFF3B2414,
        body_border: 0xFF8A5D3B,
        label: 0xFFF1D9B5,
        badge_top: 0xFFD9B26C,
        badge_bottom: 0xFF9C7433,
        badge_text: 0xFF2A1A08,
        radius: 16,
        screw: 0xFFD2B48C,
        lcd_top: 0xFF140905,
        lcd_bottom: 0xFF0A0402,
        lcd_border: 0xFF4A2E1A,
        text: 0xFFFFA455,
        bright: 0xFFFFCB94,
        accent: 0xFFFF8A2A,
        glow: 0x33FF8A2A,
        scan: 8,
        segment: true,
        ..BASE
    },
];

/// Farbe aus 0xAARRGGBB
pub fn argb(c: u32) -> slint::Color {
    slint::Color::from_argb_u8((c >> 24) as u8, (c >> 16) as u8, (c >> 8) as u8, c as u8)
}

/// Farbe ohne Alpha (deckend)
pub fn rgb(c: u32) -> slint::Color {
    argb(c | 0xFF00_0000)
}

/// Wie lv_color_mix: `mix`/255 von `a`, der Rest von `b`
pub fn mix(a: u32, b: u32, mix: u32) -> slint::Color {
    let ch = |s: u32| -> u8 {
        let x = (a >> s) & 0xFF;
        let y = (b >> s) & 0xFF;
        ((x * mix + y * (255 - mix)) / 255) as u8
    };
    slint::Color::from_rgb_u8(ch(16), ch(8), ch(0))
}

fn with_alpha(c: u32, a: u8) -> slint::Color {
    argb((c & 0xFF_FFFF) | (a as u32) << 24)
}

fn luminance(c: u32) -> u32 {
    (((c >> 16) & 0xFF) * 299 + ((c >> 8) & 0xFF) * 587 + (c & 0xFF) * 114) / 1000
}

/// Farbprofil und Design auf die Oberfläche anwenden (wie n8_look_build).
pub fn apply(look: &crate::Look<'_>, preset: usize, skin: usize, mono: bool) {
    let pr = &PRESETS[preset.min(PRESETS.len() - 1)];
    let s = &SKINS[skin.min(SKINS.len() - 1)];
    let light = luminance(pr.background) > 128;
    look.set_mono(mono);
    look.set_light(light || mono);
    look.set_accent(if mono { rgb(0) } else { rgb(pr.accent) });
    look.set_accent2(rgb(pr.accent2));
    look.set_text(if mono { rgb(0) } else { rgb(pr.text) });
    look.set_bg(if mono {
        rgb(0xFFFFFF)
    } else {
        rgb(pr.background)
    });
    look.set_bg_glow(if mono {
        rgb(0xFFFFFF)
    } else {
        mix(pr.glow1, pr.background, if light { 70 } else { 46 })
    });
    look.set_text_dim(if mono {
        rgb(0x444444)
    } else {
        mix(pr.text, pr.background, if light { 168 } else { 158 })
    });
    look.set_text_faint(if mono {
        rgb(0x777777)
    } else {
        mix(pr.text, pr.background, 107)
    });
    if light {
        look.set_glass(with_alpha(0xFFFFFF, 158));
        look.set_glass_border(with_alpha(0x0B1730, 31));
        look.set_header(with_alpha(0xFFFFFF, 189));
        look.set_strip(with_alpha(0xFFFFFF, 199));
        look.set_popup(rgb(0xFFFFFF));
        look.set_input(with_alpha(0x000000, 13));
    } else {
        look.set_glass(with_alpha(0xFFFFFF, 14));
        look.set_glass_border(with_alpha(0xFFFFFF, 31));
        look.set_header(with_alpha(0x141A2D, 158));
        look.set_strip(with_alpha(0x0C1122, 184));
        look.set_popup(rgb(0x12182C));
        look.set_input(with_alpha(0x000000, 71));
    }
    look.set_ptt_top(rgb(pr.accent));
    look.set_ptt_bottom(rgb(if light { 0x1F5FD6 } else { 0x2A6FD8 }));

    // Design
    look.set_body_top(argb(s.body_top));
    look.set_body_bottom(argb(s.body_bottom));
    look.set_body_border(argb(s.body_border));
    let strong = if s.light_body { 0x17202B } else { 0xFFFFFF };
    look.set_body_strong(rgb(strong));
    look.set_body_dim(mix(strong, s.body_bottom, 190));
    look.set_led_off(rgb(if s.light_body { 0xC3CBD5 } else { 0x262B38 }));
    look.set_radius(s.radius as i32);
    look.set_lcd_top(rgb(s.lcd_top));
    look.set_lcd_bottom(rgb(s.lcd_bottom));
    look.set_lcd_border(argb(s.lcd_border));
    look.set_lcd_text(rgb(s.text));
    look.set_lcd_text_dim(mix(s.text, s.lcd_bottom, 180));
    look.set_lcd_idle(mix(s.text, s.lcd_bottom, 150));
    look.set_lcd_bright(rgb(s.bright));
    let tint = if s.id == "n8" {
        pr.accent
    } else if s.light_lcd {
        s.badge_top
    } else {
        s.accent
    };
    look.set_lcd_tint(rgb(tint));
    look.set_rx_text(rgb(if s.light_lcd { 0x0B4F9E } else { 0x8CC4FF }));
    look.set_tx_text(rgb(if s.light_lcd { 0x8E0D72 } else { 0xFF7AE4 }));
    look.set_scope_rx(rgb(if s.light_lcd { 0x0B6FD6 } else { 0x3D9BFF }));
    look.set_scope_idle(mix(pr.accent, s.lcd_bottom, 200));
    look.set_segment(s.segment && !mono);
    look.set_light_lcd(s.light_lcd);
    look.set_scan(s.scan as i32);
    if mono {
        for f in [
            Look::set_lcd_text,
            Look::set_lcd_bright,
            Look::set_lcd_tint,
            Look::set_lcd_text_dim,
            Look::set_lcd_idle,
        ] {
            f(look, rgb(0));
        }
        look.set_body_strong(rgb(0));
        look.set_body_dim(rgb(0x444444));
    }
}

use crate::Look;
