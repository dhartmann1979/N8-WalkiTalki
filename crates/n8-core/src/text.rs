//! Text-Hilfen für das FRN-Protokoll: Der Server spricht Latin-1, die Oberfläche UTF-8.

use alloc::string::String;
use alloc::vec::Vec;

/// Latin-1-Bytes nach UTF-8.
pub fn latin1_to_utf8(b: &[u8]) -> String {
    b.iter().map(|&c| c as char).collect()
}

/// UTF-8 nach Latin-1. Zeichen außerhalb werden zu `?`. Mit `clean` werden `<` und `>` sowie CR/LF zu
/// Leerzeichen (sie würden das Protokoll stören), ohne `clean` fallen CR/LF weg.
pub fn utf8_to_latin1(s: &str, clean: bool) -> Vec<u8> {
    let mut out = Vec::with_capacity(s.len());
    for ch in s.chars() {
        let mut cp = ch as u32;
        if clean && (ch == '<' || ch == '>') {
            cp = b' ' as u32;
        }
        if ch == '\r' || ch == '\n' {
            if clean {
                cp = b' ' as u32;
            } else {
                continue;
            }
        }
        out.push(if cp <= 0xFF { cp as u8 } else { b'?' });
    }
    out
}

fn find(hay: &[u8], needle: &[u8]) -> Option<usize> {
    if needle.is_empty() || hay.len() < needle.len() {
        return None;
    }
    hay.windows(needle.len()).position(|w| w == needle)
}

/// Inhalt von `<tag>…</tag>` in einer Zeile (Bytes, unverändert).
pub fn tag<'a>(line: &'a [u8], name: &str) -> Option<&'a [u8]> {
    let mut open = Vec::with_capacity(name.len() + 2);
    open.push(b'<');
    open.extend_from_slice(name.as_bytes());
    open.push(b'>');
    let mut close = Vec::with_capacity(name.len() + 3);
    close.extend_from_slice(b"</");
    close.extend_from_slice(name.as_bytes());
    close.push(b'>');
    let a = find(line, &open)? + open.len();
    let b = find(&line[a..], &close)?;
    Some(&line[a..a + b])
}

/// Latin-1-Feld lesen und als UTF-8 liefern (leer, wenn es fehlt).
pub fn tag_utf8(line: &[u8], name: &str) -> String {
    tag(line, name).map(latin1_to_utf8).unwrap_or_default()
}

/// Feld als ASCII/UTF-8 ohne Umwandlung (IDs, Zahlen).
pub fn tag_str(line: &[u8], name: &str) -> String {
    tag(line, name)
        .map(|b| String::from_utf8_lossy(b).into_owned())
        .unwrap_or_default()
}

/// HTML-Tags entfernen (`<br>` wird zum Zeilenumbruch), Leerraum vorne und hinten weg.
/// Ein `<` ohne `>` schneidet den Rest ab.
pub fn strip_html(s: &str) -> String {
    let b = s.as_bytes();
    let mut out = String::with_capacity(s.len());
    let mut i = 0;
    while i < b.len() {
        if b[i] == b'<' {
            if b.len() > i + 2
                && b[i + 1].eq_ignore_ascii_case(&b'b')
                && b[i + 2].eq_ignore_ascii_case(&b'r')
            {
                out.push('\n');
            }
            match s[i..].find('>') {
                Some(e) => i += e + 1,
                None => break,
            }
        } else {
            let ch = s[i..].chars().next().unwrap();
            out.push(ch);
            i += ch.len_utf8();
        }
    }
    out.trim_matches(|c: char| c.is_ascii_whitespace() || c == '\x0b')
        .into()
}

/// Nur Leerzeichen vorne und hinten entfernen.
pub fn trim_spaces(s: &str) -> &str {
    s.trim_matches(' ')
}

/// Wie [`trim_spaces`] für Bytes.
pub fn trim_spaces_bytes(mut b: &[u8]) -> &[u8] {
    while let [b' ', rest @ ..] = b {
        b = rest;
    }
    while let [rest @ .., b' '] = b {
        b = rest;
    }
    b
}

/// Ganzzahl am Anfang wie `atoi` (führender Leerraum, Vorzeichen, Ziffern; sonst 0).
pub fn atoi(b: &[u8]) -> i64 {
    let mut i = 0;
    while i < b.len() && (b[i] == b' ' || (b'\t'..=b'\r').contains(&b[i])) {
        i += 1;
    }
    let mut neg = false;
    if i < b.len() && (b[i] == b'-' || b[i] == b'+') {
        neg = b[i] == b'-';
        i += 1;
    }
    let mut v: i64 = 0;
    while i < b.len() && b[i].is_ascii_digit() {
        v = v.saturating_mul(10).saturating_add((b[i] - b'0') as i64);
        i += 1;
    }
    if neg {
        -v
    } else {
        v
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn latin1() {
        assert_eq!(latin1_to_utf8(b"J\xFCrgen"), "Jürgen");
        assert_eq!(
            utf8_to_latin1("Grüße <an> alle\r\n€", true),
            b"Gr\xFC\xDFe  an  alle  ?"
        );
        assert_eq!(utf8_to_latin1("a\r\nb", false), b"ab");
    }

    #[test]
    fn tags_and_html() {
        assert_eq!(tag(b"<A>x</A><B>yz</B>", "B"), Some(&b"yz"[..]));
        assert_eq!(tag(b"<A>x", "A"), None);
        assert_eq!(
            strip_html("  Hallo <b>Runde</b><br>zwei  "),
            "Hallo Runde\nzwei"
        );
        assert_eq!(strip_html("a <kaputt"), "a");
        assert_eq!(atoi(b" 12x"), 12);
    }
}
