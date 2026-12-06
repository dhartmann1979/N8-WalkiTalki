//! N8-WalkiTalki – Firmware in Rust (ESP-IDF). Schritt R2 des Rust-Umbaus, siehe docs/rust/plan.md.

mod settings;

use esp_idf_svc::log::EspLogger;
use esp_idf_svc::nvs::EspDefaultNvsPartition;
use log::info;

/// Version aus der CI (z. B. „v0.5.0“), lokal „dev“
pub const VERSION: &str = match option_env!("N8_VERSION") {
    Some(v) => v,
    None => "dev",
};
/// Gerät (Release-Dateien n8-walkitalki-<env>.bin)
pub const ENV: &str = match option_env!("N8_ENV") {
    Some(v) => v,
    None => {
        if cfg!(feature = "tdeck-plus") {
            "tdeck-plus"
        } else {
            "tdeck"
        }
    }
};

fn main() -> anyhow::Result<()> {
    esp_idf_svc::sys::link_patches();
    EspLogger::initialize_default();
    info!("N8-WalkiTalki {VERSION} ({ENV}, Rust)");

    let nvs = EspDefaultNvsPartition::take()?;
    let store = settings::Store::open(nvs)?;
    let s = store.load();
    info!(
        "Einstellungen: WLAN „{}“, Server {}:{}, Rufzeichen {}, Raum „{}“",
        s.account.wifi_ssid,
        s.account.login.host,
        s.account.login.port,
        s.account.login.callsign,
        s.account.login.room
    );

    // Kern-Probe: ein Sprachpaket kodieren und wieder dekodieren (zeigt, dass n8-core auf dem Gerät läuft)
    let t = std::time::Instant::now();
    let mut pcm = [0i16; n8_core::gsm::PACKET_SAMPLES];
    for (i, s) in pcm.iter_mut().enumerate() {
        *s = if i % 16 < 8 { 6000 } else { -6000 };
    }
    let mut pkt = [0u8; n8_core::gsm::PACKET_BYTES];
    n8_core::gsm::Encoder::new().encode_packet(&pcm, &mut pkt);
    n8_core::gsm::Decoder::new().decode_packet(&pkt, &mut pcm);
    info!(
        "GSM: 200 ms Sprache kodiert und dekodiert in {} µs",
        t.elapsed().as_micros()
    );

    loop {
        std::thread::sleep(std::time::Duration::from_secs(1));
    }
}
