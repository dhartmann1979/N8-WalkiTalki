//! GSM 06.10 Full Rate (RPE-LTP) im WAV49-Format, wie FRN es nutzt.
//!
//! Rust-Fassung von libgsm 1.0.16 (Jutta Degener und Carsten Bormann, TU Berlin; siehe
//! `lib/gsm/COPYRIGHT`), Festkomma-Pfad ohne `FAST`/`USE_FLOAT_MUL`/`LTP_CUT`. Ergebnis ist Bit für Bit
//! dasselbe wie libgsm (geprüft mit den Referenzdaten in `test/fixtures`).
//!
//! FRN-Sprachpaket: 325 Byte = 5 × 65 Byte (WAV49, je zwei Rahmen à 160 Samples) = 1600 Samples
//! (200 ms bei 8 kHz, 16 Bit).

// Die Schleifen folgen absichtlich der Spezifikation (Indizes wie in GSM 06.10).
#![allow(clippy::needless_range_loop)]

/// Bytes eines FRN-Sprachpakets.
pub const PACKET_BYTES: usize = 325;
/// Samples eines FRN-Sprachpakets.
pub const PACKET_SAMPLES: usize = 1600;
/// Samples eines GSM-Rahmens.
pub const FRAME_SAMPLES: usize = 160;
/// Bytes eines WAV49-Rahmenpaars.
pub const PAIR_BYTES: usize = 65;

const MIN_WORD: i32 = -32768;
const MAX_WORD: i32 = 32767;

// ------------------------------------------------------------------------------------------------ Arithmetik

#[inline]
fn sat(x: i32) -> i16 {
    x.clamp(MIN_WORD, MAX_WORD) as i16
}
/// GSM_ADD / gsm_add
#[inline]
fn add(a: i32, b: i32) -> i16 {
    sat(a.wrapping_add(b))
}
/// GSM_SUB / gsm_sub
#[inline]
fn sub(a: i32, b: i32) -> i16 {
    sat(a.wrapping_sub(b))
}
/// GSM_MULT_R (ohne die Sonderbehandlung MIN·MIN, wie das Makro)
#[inline]
fn mult_r(a: i16, b: i16) -> i16 {
    ((a as i32 * b as i32 + 16384) >> 15) as i16
}
/// GSM_MULT
#[inline]
fn mult(a: i16, b: i16) -> i16 {
    ((a as i32 * b as i32) >> 15) as i16
}
/// gsm_mult (mit MIN·MIN → MAX)
#[inline]
fn mult_fn(a: i16, b: i16) -> i16 {
    if a == i16::MIN && b == i16::MIN {
        i16::MAX
    } else {
        mult(a, b)
    }
}
#[inline]
fn abs(a: i16) -> i16 {
    if a < 0 {
        if a == i16::MIN {
            i16::MAX
        } else {
            -a
        }
    } else {
        a
    }
}
/// GSM_L_ADD
#[inline]
fn l_add(a: i32, b: i32) -> i32 {
    a.saturating_add(b)
}
/// gsm_norm: Linksverschiebungen bis zur Normierung (a ≠ 0)
fn norm(mut a: i32) -> i16 {
    if a < 0 {
        if a <= -1073741824 {
            return 0;
        }
        a = !a;
    }
    a.leading_zeros() as i16 - 1
}
fn asr(a: i16, n: i32) -> i16 {
    if n >= 16 {
        return -((a < 0) as i16);
    }
    if n <= -16 {
        return 0;
    }
    if n < 0 {
        return ((a as i32) << -n) as i16;
    }
    a >> n
}
fn asl(a: i16, n: i32) -> i16 {
    if n >= 16 {
        return 0;
    }
    if n <= -16 {
        return -((a < 0) as i16);
    }
    if n < 0 {
        return asr(a, -n);
    }
    ((a as i32) << n) as i16
}
/// gsm_div: num/denum mit denum ≥ num ≥ 0
fn div(num: i16, denum: i16) -> i16 {
    if num == 0 {
        return 0;
    }
    let mut l_num = num as i32;
    let l_denum = denum as i32;
    let mut d: i16 = 0;
    for _ in 0..15 {
        d <<= 1;
        l_num <<= 1;
        if l_num >= l_denum {
            l_num -= l_denum;
            d += 1;
        }
    }
    d
}

// ------------------------------------------------------------------------------------------------ Tabellen

const NRFAC: [i16; 8] = [29128, 26215, 23832, 21846, 20165, 18725, 17476, 16384];
const FAC: [i16; 8] = [18431, 20479, 22527, 24575, 26623, 28671, 30719, 32767];
const DLB: [i16; 4] = [6554, 16384, 26214, 32767];
const QLB: [i16; 4] = [3277, 11469, 21299, 32767];
const H: [i32; 11] = [-134, -374, 0, 2054, 5741, 8192, 5741, 2054, 0, -374, -134];
/// (A, B, MAC, MIC) für die LAR-Quantisierung
const LAR_Q: [(i16, i32, i16, i16); 8] = [
    (20480, 0, 31, -32),
    (20480, 0, 31, -32),
    (20480, 2048, 15, -16),
    (20480, -2560, 15, -16),
    (13964, 94, 7, -8),
    (15360, -1792, 7, -8),
    (8534, -341, 3, -4),
    (9036, -1144, 3, -4),
];
/// (B·2, MIC, INVA) für die LAR-Dekodierung
const LAR_D: [(i32, i32, i16); 8] = [
    (0, -32, 13107),
    (0, -32, 13107),
    (4096, -16, 13107),
    (-5120, -16, 13107),
    (188, -8, 19223),
    (-3584, -8, 17476),
    (-682, -4, 31454),
    (-2288, -4, 29708),
];
/// Bitbreiten eines Rahmens (LARc[8], dann je Teilrahmen Nc, bc, Mc, xmaxc, 13 × xMc)
const LAR_BITS: [u32; 8] = [6, 6, 5, 5, 4, 4, 3, 3];

// ------------------------------------------------------------------------------------------------ Rahmen

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
struct Params {
    larc: [i16; 8],
    nc: [i16; 4],
    bc: [i16; 4],
    mc: [i16; 4],
    xmaxc: [i16; 4],
    xmc: [i16; 52],
}

impl Default for Params {
    fn default() -> Self {
        Self {
            larc: [0; 8],
            nc: [0; 4],
            bc: [0; 4],
            mc: [0; 4],
            xmaxc: [0; 4],
            xmc: [0; 52],
        }
    }
}

/// WAV49: LSB zuerst, zwei Rahmen à 260 Bit hintereinander in 65 Byte.
struct BitWriter<'a> {
    out: &'a mut [u8],
    pos: usize,
}
impl BitWriter<'_> {
    fn put(&mut self, v: i16, bits: u32) {
        let v = v as u16 as u32;
        for b in 0..bits {
            let byte = self.pos / 8;
            let mask = 1u8 << (self.pos % 8);
            if (v >> b) & 1 != 0 {
                self.out[byte] |= mask;
            } else {
                self.out[byte] &= !mask;
            }
            self.pos += 1;
        }
    }
}
struct BitReader<'a> {
    inp: &'a [u8],
    pos: usize,
}
impl BitReader<'_> {
    fn get(&mut self, bits: u32) -> i16 {
        let mut v = 0u16;
        for b in 0..bits {
            if (self.inp[self.pos / 8] >> (self.pos % 8)) & 1 != 0 {
                v |= 1 << b;
            }
            self.pos += 1;
        }
        v as i16
    }
}

impl Params {
    fn write(&self, w: &mut BitWriter) {
        for (i, &b) in LAR_BITS.iter().enumerate() {
            w.put(self.larc[i], b);
        }
        for k in 0..4 {
            w.put(self.nc[k], 7);
            w.put(self.bc[k], 2);
            w.put(self.mc[k], 2);
            w.put(self.xmaxc[k], 6);
            for i in 0..13 {
                w.put(self.xmc[k * 13 + i], 3);
            }
        }
    }
    fn read(r: &mut BitReader) -> Self {
        let mut p = Params::default();
        for (i, &b) in LAR_BITS.iter().enumerate() {
            p.larc[i] = r.get(b);
        }
        for k in 0..4 {
            p.nc[k] = r.get(7);
            p.bc[k] = r.get(2);
            p.mc[k] = r.get(2);
            p.xmaxc[k] = r.get(6);
            for i in 0..13 {
                p.xmc[k * 13 + i] = r.get(3);
            }
        }
        p
    }
}

// ------------------------------------------------------------------------------------------------ Kurzzeit-Filter (gemeinsam)

fn decode_lar(larc: &[i16; 8], larpp: &mut [i16; 8]) {
    for i in 0..8 {
        let (b2, mic, inva) = LAR_D[i];
        let mut t = ((add(larc[i] as i32, mic) as i32) << 10) as i16;
        t = sub(t as i32, b2);
        t = mult_r(inva, t);
        larpp[i] = add(t as i32, t as i32);
    }
}

fn coeff(j1: &[i16; 8], j: &[i16; 8], part: u8) -> [i16; 8] {
    let mut p = [0i16; 8];
    for i in 0..8 {
        p[i] = match part {
            0 => {
                let t = add((j1[i] >> 2) as i32, (j[i] >> 2) as i32);
                add(t as i32, (j1[i] >> 1) as i32)
            }
            1 => add((j1[i] >> 1) as i32, (j[i] >> 1) as i32),
            2 => {
                let t = add((j1[i] >> 2) as i32, (j[i] >> 2) as i32);
                add(t as i32, (j[i] >> 1) as i32)
            }
            _ => j[i],
        };
    }
    // LARp → rp
    for x in p.iter_mut() {
        let neg = *x < 0;
        let t = if neg { abs(*x) } else { *x };
        let r = if t < 11059 {
            ((t as i32) << 1) as i16
        } else if t < 20070 {
            (t as i32 + 11059) as i16
        } else {
            // black_box: Der Xtensa-Backend von LLVM (esp-1.97) scheitert sonst an der zusammengefassten
            // Sättigungsgrenze („Cannot select: i32 = Constant<26624>“ in Encoder::coder).
            add((t >> 2) as i32, core::hint::black_box(26112))
        };
        *x = if neg { (-(r as i32)) as i16 } else { r };
    }
    p
}

/// Segmente der Kurzzeit-Filterung: (Anfang, Länge, Interpolation)
const SEGMENTS: [(usize, usize, u8); 4] = [(0, 13, 0), (13, 14, 1), (27, 13, 2), (40, 120, 3)];

// ------------------------------------------------------------------------------------------------ Kodierer

/// GSM-Kodierer mit eigenem Zustand (ein Durchgang = ein Kodierer).
#[derive(Clone)]
pub struct Encoder {
    dp0: [i16; 280],
    e: [i16; 50],
    z1: i16,
    l_z2: i32,
    mp: i16,
    u: [i16; 8],
    larpp: [[i16; 8]; 2],
    j: usize,
}

impl Default for Encoder {
    fn default() -> Self {
        Self::new()
    }
}

impl Encoder {
    pub fn new() -> Self {
        Self {
            dp0: [0; 280],
            e: [0; 50],
            z1: 0,
            l_z2: 0,
            mp: 0,
            u: [0; 8],
            larpp: [[0; 8]; 2],
            j: 0,
        }
    }

    /// 1600 Samples → 325 Byte (FRN-Paket)
    pub fn encode_packet(&mut self, pcm: &[i16; PACKET_SAMPLES], out: &mut [u8; PACKET_BYTES]) {
        for (pair, o) in out.as_chunks_mut::<PAIR_BYTES>().0.iter_mut().enumerate() {
            let s = &pcm[pair * 2 * FRAME_SAMPLES..(pair + 1) * 2 * FRAME_SAMPLES];
            self.encode_pair(s.try_into().unwrap(), o);
        }
    }

    /// 320 Samples → 65 Byte (WAV49-Rahmenpaar)
    pub fn encode_pair(&mut self, pcm: &[i16; 2 * FRAME_SAMPLES], out: &mut [u8; PAIR_BYTES]) {
        let a = self.coder(pcm[..FRAME_SAMPLES].try_into().unwrap());
        let b = self.coder(pcm[FRAME_SAMPLES..].try_into().unwrap());
        out.fill(0);
        let mut w = BitWriter { out, pos: 0 };
        a.write(&mut w);
        b.write(&mut w);
    }

    fn coder(&mut self, s: &[i16; FRAME_SAMPLES]) -> Params {
        let mut p = Params::default();
        let mut so = [0i16; FRAME_SAMPLES];
        self.preprocess(s, &mut so);
        lpc_analysis(&mut so, &mut p.larc);
        self.short_term_analysis(&p.larc, &mut so);
        for k in 0..4 {
            let dp = 120 + k * 40; // dp und dpp zeigen auf dieselbe Stelle
            let d: &[i16; 40] = so[k * 40..k * 40 + 40].try_into().unwrap();
            let (nc, bc) = ltp_parameters(d, &self.dp0, dp);
            p.nc[k] = nc;
            p.bc[k] = bc;
            // Long_term_analysis_filtering: dpp[k] und e[k]
            let bp = QLB[bc as usize];
            for i in 0..40 {
                let dpp = mult_r(bp, self.dp0[dp + i - nc as usize]);
                self.dp0[dp + i] = dpp;
                self.e[5 + i] = sub(d[i] as i32, dpp as i32);
            }
            let xmc: &mut [i16; 13] = (&mut p.xmc[k * 13..k * 13 + 13]).try_into().unwrap();
            let (xmaxc, mc) = rpe_encoding(&mut self.e, xmc);
            p.xmaxc[k] = xmaxc;
            p.mc[k] = mc;
            for i in 0..40 {
                self.dp0[dp + i] = add(self.e[5 + i] as i32, self.dp0[dp + i] as i32);
            }
        }
        self.dp0.copy_within(160..280, 0);
        p
    }

    fn preprocess(&mut self, s: &[i16; FRAME_SAMPLES], so: &mut [i16; FRAME_SAMPLES]) {
        let (mut z1, mut l_z2, mut mp) = (self.z1, self.l_z2, self.mp);
        for k in 0..FRAME_SAMPLES {
            let s_o = ((s[k] >> 3) as i32) << 2;
            let s1 = (s_o - z1 as i32) as i16;
            z1 = s_o as i16;
            let mut l_s2 = (s1 as i32) << 15;
            let msp = (l_z2 >> 15) as i16;
            let lsp = (l_z2.wrapping_sub((msp as i32) << 15)) as i16;
            l_s2 = l_s2.wrapping_add(mult_r(lsp, 32735) as i32);
            let l_temp = msp as i32 * 32735;
            l_z2 = l_add(l_temp, l_s2);
            let l_temp = l_add(l_z2, 16384);
            let msp = mult_r(mp, -28180);
            mp = (l_temp >> 15) as i16;
            so[k] = add(mp as i32, msp as i32);
        }
        self.z1 = z1;
        self.l_z2 = l_z2;
        self.mp = mp;
    }

    fn short_term_analysis(&mut self, larc: &[i16; 8], s: &mut [i16; FRAME_SAMPLES]) {
        let cur = self.j;
        self.j ^= 1;
        let prev = self.j;
        let mut larpp_j = [0i16; 8];
        decode_lar(larc, &mut larpp_j);
        self.larpp[cur] = larpp_j;
        let larpp_j1 = self.larpp[prev];
        for &(start, len, part) in &SEGMENTS {
            let rp = coeff(&larpp_j1, &larpp_j, part);
            for x in &mut s[start..start + len] {
                let mut di = *x;
                let mut sav = di;
                for i in 0..8 {
                    let ui = self.u[i];
                    let rpi = rp[i];
                    self.u[i] = sav;
                    let zzz = mult_r(rpi, di);
                    sav = add(ui as i32, zzz as i32);
                    let zzz = mult_r(rpi, ui);
                    di = add(di as i32, zzz as i32);
                }
                *x = di;
            }
        }
    }
}

fn lpc_analysis(s: &mut [i16; FRAME_SAMPLES], larc: &mut [i16; 8]) {
    let mut l_acf = [0i32; 9];
    autocorrelation(s, &mut l_acf);
    reflection_coefficients(&l_acf, larc);
    // Transformation_to_Log_Area_Ratios
    for r in larc.iter_mut() {
        let mut t = abs(*r);
        if t < 22118 {
            t >>= 1;
        } else if t < 31130 {
            t -= 11059;
        } else {
            // black_box: wie in coeff() – ohne LTO bildet LLVM hier sonst die Grenze
            // (32768 − 26112)·4 = 26624, an der das Xtensa-Backend scheitert.
            t -= core::hint::black_box(26112);
            t = ((t as i32) << 2) as i16;
        }
        *r = if *r < 0 { -t } else { t };
    }
    // Quantization_and_coding
    for (i, lar) in larc.iter_mut().enumerate() {
        let (a, b, mac, mic) = LAR_Q[i];
        let mut t = mult(a, *lar);
        t = add(t as i32, b);
        t = add(t as i32, 256);
        t >>= 9;
        *lar = if t > mac {
            mac - mic
        } else if t < mic {
            0
        } else {
            t - mic
        };
    }
}

fn autocorrelation(s: &mut [i16; FRAME_SAMPLES], l_acf: &mut [i32; 9]) {
    let smax = s.iter().map(|&x| abs(x)).max().unwrap_or(0);
    let scalauto = if smax == 0 {
        0
    } else {
        4 - norm((smax as i32) << 16)
    };
    if scalauto > 0 {
        let f = (16384 >> (scalauto - 1)) as i16;
        for x in s.iter_mut() {
            *x = mult_r(*x, f);
        }
    }
    for k in 0..9 {
        let mut acc = 0i32;
        for i in k..FRAME_SAMPLES {
            acc = acc.wrapping_add(s[i] as i32 * s[i - k] as i32);
        }
        l_acf[k] = acc.wrapping_shl(1);
    }
    if scalauto > 0 {
        for x in s.iter_mut() {
            *x = ((*x as i32) << scalauto) as i16;
        }
    }
}

fn reflection_coefficients(l_acf: &[i32; 9], r: &mut [i16; 8]) {
    if l_acf[0] == 0 {
        r.fill(0);
        return;
    }
    let temp = norm(l_acf[0]);
    let mut acf = [0i16; 9];
    for i in 0..9 {
        acf[i] = (l_acf[i].wrapping_shl(temp as u32) >> 16) as i16;
    }
    let mut k = [0i16; 9];
    let mut p = [0i16; 9];
    k[1..8].copy_from_slice(&acf[1..8]);
    p.copy_from_slice(&acf);
    for n in 1..=8usize {
        let t = abs(p[1]);
        if p[0] < t {
            for x in &mut r[n - 1..] {
                *x = 0;
            }
            return;
        }
        let mut rn = div(t, p[0]);
        if p[1] > 0 {
            rn = -rn;
        }
        r[n - 1] = rn;
        if n == 8 {
            return;
        }
        let t = mult_r(p[1], rn);
        p[0] = add(p[0] as i32, t as i32);
        for m in 1..=8 - n {
            let t = mult_r(k[m], rn);
            p[m] = add(p[m + 1] as i32, t as i32);
            let t = mult_r(p[m + 1], rn);
            k[m] = add(k[m] as i32, t as i32);
        }
    }
}

/// Calculation_of_the_LTP_parameters: (Nc, bc). `dp` = Index von d'[0] in dp0.
fn ltp_parameters(d: &[i16; 40], dp0: &[i16; 280], dp: usize) -> (i16, i16) {
    let dmax = d.iter().map(|&x| abs(x)).max().unwrap_or(0);
    let temp = if dmax == 0 {
        0
    } else {
        norm((dmax as i32) << 16)
    };
    let scal = if temp > 6 { 0 } else { 6 - temp };
    let mut wt = [0i16; 40];
    for k in 0..40 {
        wt[k] = d[k] >> scal;
    }
    let mut l_max = 0i32;
    let mut nc: i16 = 40;
    for lambda in 40..=120usize {
        let mut l_result = 0i32;
        for k in 0..40 {
            l_result = l_result.wrapping_add(wt[k] as i32 * dp0[dp + k - lambda] as i32);
        }
        if l_result > l_max {
            nc = lambda as i16;
            l_max = l_result;
        }
    }
    l_max = l_max.wrapping_shl(1);
    l_max >>= 6 - scal;
    let mut l_power = 0i32;
    for k in 0..40 {
        let t = (dp0[dp + k - nc as usize] >> 3) as i32;
        l_power = l_power.wrapping_add(t * t);
    }
    l_power = l_power.wrapping_shl(1);
    if l_max <= 0 {
        return (nc, 0);
    }
    if l_max >= l_power {
        return (nc, 3);
    }
    let temp = norm(l_power) as u32;
    let r = (l_max.wrapping_shl(temp) >> 16) as i16;
    let s = (l_power.wrapping_shl(temp) >> 16) as i16;
    let mut bc = 0i16;
    while bc <= 2 {
        if r <= mult_fn(s, DLB[bc as usize]) {
            break;
        }
        bc += 1;
    }
    (nc, bc)
}

/// Gsm_RPE_Encoding: e = S->e (Index 5 = e[0]); liefert (xmaxc, Mc), schreibt xMc und e'[0..39].
fn rpe_encoding(e: &mut [i16; 50], xmc: &mut [i16; 13]) -> (i16, i16) {
    // Weighting_filter
    let mut x = [0i16; 40];
    for k in 0..40 {
        let mut l: i32 = 4096;
        for i in 0..11 {
            l = l.wrapping_add(e[k + i] as i32 * H[i]);
        }
        x[k] = sat(l >> 13);
    }
    // RPE_grid_selection
    let energy = |m: usize| -> i32 {
        let mut l = 0i32;
        for i in 0..13 {
            let t = (x[m + 3 * i] >> 2) as i32;
            l = l.wrapping_add(t * t);
        }
        l.wrapping_shl(1)
    };
    let mut mc = 0i16;
    let mut em = energy(0);
    for m in 1..4 {
        let l = energy(m);
        if l > em {
            mc = m as i16;
            em = l;
        }
    }
    let mut xm = [0i16; 13];
    for i in 0..13 {
        xm[i] = x[mc as usize + 3 * i];
    }
    // APCM_quantization
    let xmax = xm.iter().map(|&v| abs(v)).max().unwrap_or(0);
    let mut exp: i16 = 0;
    let mut temp = xmax >> 9;
    let mut itest = false;
    for _ in 0..=5 {
        itest |= temp <= 0;
        temp >>= 1;
        if !itest {
            exp += 1;
        }
    }
    let temp = exp + 5;
    let xmaxc = add((xmax >> temp) as i32, (exp as i32) << 3);
    let (exp, mant) = xmaxc_to_exp_mant(xmaxc);
    let temp1 = 6 - exp;
    let temp2 = NRFAC[mant as usize];
    for i in 0..13 {
        let mut t = ((xm[i] as i32) << temp1) as i16;
        t = mult(t, temp2);
        t >>= 12;
        xmc[i] = t + 4;
    }
    // APCM_inverse_quantization + RPE_grid_positioning
    let xmp = apcm_inverse(xmc, mant, exp);
    let ep: &mut [i16; 40] = (&mut e[5..45]).try_into().unwrap();
    grid_positioning(mc, &xmp, ep);
    (xmaxc, mc)
}

fn xmaxc_to_exp_mant(xmaxc: i16) -> (i16, i16) {
    let mut exp: i16 = 0;
    if xmaxc > 15 {
        exp = (xmaxc >> 3) - 1;
    }
    let mut mant = xmaxc - (exp << 3);
    if mant == 0 {
        exp = -4;
        mant = 7;
    } else {
        while mant <= 7 {
            mant = mant << 1 | 1;
            exp -= 1;
        }
        mant -= 8;
    }
    (exp, mant)
}

fn apcm_inverse(xmc: &[i16; 13], mant: i16, exp: i16) -> [i16; 13] {
    let temp1 = FAC[(mant & 7) as usize];
    let temp2 = sub(6, exp as i32);
    let temp3 = asl(1, sub(temp2 as i32, 1) as i32);
    let mut out = [0i16; 13];
    for i in 0..13 {
        let mut t = (xmc[i] << 1) - 7;
        t = ((t as i32) << 12) as i16;
        t = mult_r(temp1, t);
        t = add(t as i32, temp3 as i32);
        out[i] = asr(t, temp2 as i32);
    }
    out
}

fn grid_positioning(mc: i16, xmp: &[i16; 13], ep: &mut [i16; 40]) {
    ep.fill(0);
    let mc = (mc & 3) as usize;
    for i in 0..13 {
        ep[mc + 3 * i] = xmp[i];
    }
}

// ------------------------------------------------------------------------------------------------ Dekodierer

/// GSM-Dekodierer mit eigenem Zustand (ein Durchgang = ein Dekodierer).
#[derive(Clone)]
pub struct Decoder {
    dp0: [i16; 280],
    larpp: [[i16; 8]; 2],
    j: usize,
    nrp: i16,
    v: [i16; 9],
    msr: i16,
}

impl Default for Decoder {
    fn default() -> Self {
        Self::new()
    }
}

impl Decoder {
    pub fn new() -> Self {
        Self {
            dp0: [0; 280],
            larpp: [[0; 8]; 2],
            j: 0,
            nrp: 40,
            v: [0; 9],
            msr: 0,
        }
    }

    /// 325 Byte → 1600 Samples. WAV49 hat keine Prüfsumme, jedes Paket lässt sich dekodieren.
    pub fn decode_packet(&mut self, inp: &[u8; PACKET_BYTES], pcm: &mut [i16; PACKET_SAMPLES]) {
        for (pair, i) in inp.as_chunks::<PAIR_BYTES>().0.iter().enumerate() {
            let o = &mut pcm[pair * 2 * FRAME_SAMPLES..(pair + 1) * 2 * FRAME_SAMPLES];
            self.decode_pair(i, o.try_into().unwrap());
        }
    }

    /// 65 Byte (WAV49-Rahmenpaar) → 320 Samples
    pub fn decode_pair(&mut self, inp: &[u8; PAIR_BYTES], pcm: &mut [i16; 2 * FRAME_SAMPLES]) {
        let mut r = BitReader { inp, pos: 0 };
        let a = Params::read(&mut r);
        let b = Params::read(&mut r);
        let (s0, s1) = pcm.split_at_mut(FRAME_SAMPLES);
        self.decoder(&a, s0.try_into().unwrap());
        self.decoder(&b, s1.try_into().unwrap());
    }

    fn decoder(&mut self, p: &Params, s: &mut [i16; FRAME_SAMPLES]) {
        let mut wt = [0i16; FRAME_SAMPLES];
        for j in 0..4 {
            let xmc: &[i16; 13] = p.xmc[j * 13..j * 13 + 13].try_into().unwrap();
            let (exp, mant) = xmaxc_to_exp_mant(p.xmaxc[j]);
            let xmp = apcm_inverse(xmc, mant, exp);
            let mut erp = [0i16; 40];
            grid_positioning(p.mc[j], &xmp, &mut erp);
            // Long_term_synthesis_filtering
            let ncr = p.nc[j];
            let nr = if !(40..=120).contains(&ncr) {
                self.nrp
            } else {
                ncr
            };
            self.nrp = nr;
            let brp = QLB[(p.bc[j] & 3) as usize];
            for k in 0..40 {
                let drpp = mult_r(brp, self.dp0[120 + k - nr as usize]);
                self.dp0[120 + k] = add(erp[k] as i32, drpp as i32);
            }
            wt[j * 40..j * 40 + 40].copy_from_slice(&self.dp0[120..160]);
            self.dp0.copy_within(40..160, 0);
        }
        self.short_term_synthesis(&p.larc, &wt, s);
        // Postprocessing
        let mut msr = self.msr;
        for x in s.iter_mut() {
            let tmp = mult_r(msr, 28180);
            msr = add(*x as i32, tmp as i32);
            *x = (add(msr as i32, msr as i32) as u16 & 0xFFF8) as i16;
        }
        self.msr = msr;
    }

    fn short_term_synthesis(
        &mut self,
        larc: &[i16; 8],
        wt: &[i16; FRAME_SAMPLES],
        s: &mut [i16; FRAME_SAMPLES],
    ) {
        let cur = self.j;
        self.j ^= 1;
        let prev = self.j;
        let mut larpp_j = [0i16; 8];
        decode_lar(larc, &mut larpp_j);
        self.larpp[cur] = larpp_j;
        let larpp_j1 = self.larpp[prev];
        for &(start, len, part) in &SEGMENTS {
            let rrp = coeff(&larpp_j1, &larpp_j, part);
            for k in start..start + len {
                let mut sri = wt[k];
                for i in (0..8).rev() {
                    let tmp1 = rrp[i];
                    let tmp2 = self.v[i];
                    let tmp2 = if tmp1 == i16::MIN && tmp2 == i16::MIN {
                        i16::MAX
                    } else {
                        mult_r(tmp1, tmp2)
                    };
                    sri = sub(sri as i32, tmp2 as i32);
                    let tmp1 = if tmp1 == i16::MIN && sri == i16::MIN {
                        i16::MAX
                    } else {
                        mult_r(tmp1, sri)
                    };
                    self.v[i + 1] = add(self.v[i] as i32, tmp1 as i32);
                }
                self.v[0] = sri;
                s[k] = sri;
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn arithmetic() {
        assert_eq!(norm(1), 30);
        assert_eq!(norm(0x4000_0000), 0);
        assert_eq!(norm(-1), 31);
        assert_eq!(div(1, 2), 16384);
        assert_eq!(add(30000, 30000), 32767);
        assert_eq!(sub(-30000, 30000), -32768);
    }

    #[test]
    fn bits_roundtrip() {
        let mut p = Params::default();
        for (i, v) in p.xmc.iter_mut().enumerate() {
            *v = (i % 8) as i16;
        }
        p.nc = [40, 77, 120, 99];
        p.larc = [63, 1, 31, 2, 15, 3, 7, 4];
        let mut buf = [0u8; PAIR_BYTES];
        let mut w = BitWriter {
            out: &mut buf,
            pos: 0,
        };
        p.write(&mut w);
        p.write(&mut w);
        assert_eq!(w.pos, 520);
        let mut r = BitReader { inp: &buf, pos: 0 };
        assert_eq!(Params::read(&mut r), p);
        assert_eq!(Params::read(&mut r), p);
    }
}
