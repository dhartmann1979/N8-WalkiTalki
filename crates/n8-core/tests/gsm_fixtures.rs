//! Der GSM-Codec muss bit-genau dasselbe liefern wie libgsm im N8-Client und bei den anderen FRN-Clients.
//! Referenzdaten: test/fixtures (aus dem N8-Client, erzeugt mit libgsm, WAV49).

use n8_core::gsm::{Decoder, Encoder, PACKET_BYTES, PACKET_SAMPLES};

fn fixture(name: &str) -> Vec<u8> {
    let p = concat!(env!("CARGO_MANIFEST_DIR"), "/../../test/fixtures/");
    std::fs::read(format!("{p}{name}")).expect("Referenzdaten lesen")
}

fn samples(b: &[u8]) -> Vec<i16> {
    b.as_chunks::<2>()
        .0
        .iter()
        .map(|c| i16::from_le_bytes(*c))
        .collect()
}

#[test]
fn kodierer_gleich_libgsm() {
    let pcm = samples(&fixture("in.pcm"));
    let reference = fixture("libgsm_wav49.gsm");
    let packets = pcm.len() / PACKET_SAMPLES;
    assert_eq!(packets, 15);
    assert_eq!(reference.len(), packets * PACKET_BYTES);
    let mut enc = Encoder::new();
    for p in 0..packets {
        let mut out = [0u8; PACKET_BYTES];
        enc.encode_packet(
            pcm[p * PACKET_SAMPLES..][..PACKET_SAMPLES]
                .try_into()
                .unwrap(),
            &mut out,
        );
        assert_eq!(
            &out[..],
            &reference[p * PACKET_BYTES..][..PACKET_BYTES],
            "Paket {p}"
        );
    }
}

#[test]
fn dekodierer_gleich_libgsm() {
    let reference = fixture("libgsm_wav49.gsm");
    let expected = samples(&fixture("libgsm_decoded.pcm"));
    let mut dec = Decoder::new();
    for p in 0..15 {
        let mut pcm = [0i16; PACKET_SAMPLES];
        dec.decode_packet(
            reference[p * PACKET_BYTES..][..PACKET_BYTES]
                .try_into()
                .unwrap(),
            &mut pcm,
        );
        assert_eq!(
            &pcm[..],
            &expected[p * PACKET_SAMPLES..][..PACKET_SAMPLES],
            "Paket {p}"
        );
    }
}
