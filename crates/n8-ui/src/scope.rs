//! Oszilloskop: sprachähnliche Kurve (wie n8_scope.c) oder echte Samples, als SVG-Pfad für Slint.

use core::fmt::Write;

/// Punkte der Kurve
pub const PTS: usize = 64;

#[derive(Clone, Copy, PartialEq, Eq, Debug, Default)]
pub enum State {
    #[default]
    Idle,
    Rx,
    Tx,
}

/// Kurvenpunkte -100 … 100 (positiv = oben)
pub fn synth(state: State, level: u8, t_ms: u32) -> [i8; PTS] {
    let mut pts = [0i8; PTS];
    if state == State::Idle {
        return pts;
    }
    // Zwei Töne und etwas „Rauheit“, Hüllkurve aus dem Pegel
    let amp = f32::from(level) / 100.0 * 0.85;
    let ph = t_ms as f32 / 1000.0;
    use core::f32::consts::TAU;
    for (i, p) in pts.iter_mut().enumerate() {
        let x = i as f32 / PTS as f32;
        let env = 0.75 + 0.25 * (TAU * (x * 0.7 + ph * 0.9)).sin();
        let v = 0.62 * (TAU * (x * 3.0 - ph * 2.1)).sin()
            + 0.28 * (TAU * (x * 7.3 - ph * 3.7)).sin()
            + 0.10 * (TAU * (x * 17.0 + ph * 5.3)).sin();
        *p = ((v * env * amp * 100.0) as i32).clamp(-100, 100) as i8;
    }
    pts
}

/// Echte Samples (PCM) auf die Kurve abbilden, etwas verstärkt
pub fn from_pcm(pcm: &[i16]) -> [i8; PTS] {
    let mut pts = [0i8; PTS];
    if pcm.is_empty() {
        return pts;
    }
    for (i, p) in pts.iter_mut().enumerate() {
        let s = i32::from(pcm[i * pcm.len() / PTS]) * 250 / 32768;
        *p = s.clamp(-100, 100) as i8;
    }
    pts
}

/// SVG-Pfad im Bereich 0..100 × -100..100 (y nach unten wie in SVG)
pub fn path(pts: &[i8; PTS]) -> String {
    let mut s = String::with_capacity(PTS * 12);
    for (i, &p) in pts.iter().enumerate() {
        let x = i as f32 * 100.0 / (PTS - 1) as f32;
        let _ = write!(
            s,
            "{}{:.1} {}",
            if i == 0 { "M" } else { " L" },
            x,
            -i32::from(p)
        );
    }
    s
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn idle_is_flat() {
        assert!(synth(State::Idle, 80, 1234).iter().all(|&p| p == 0));
        assert!(path(&[0; PTS]).starts_with("M0.0 0 L1.6 0"));
    }

    #[test]
    fn rx_moves_within_range() {
        let a = synth(State::Rx, 100, 0);
        assert!(a.iter().any(|&p| p != 0));
        assert!(a.iter().all(|&p| (-100..=100).contains(&p)));
    }
}
