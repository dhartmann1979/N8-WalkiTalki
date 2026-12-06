# n8-core

Kern von N8-WalkiTalki in Rust, ohne Plattform-Code (`no_std` + `alloc`). Schritt R1 des
[Rust-Umbaus](../../docs/rust/plan.md).

- `frn` – FreeRadioNetwork-Client: Anmeldung, Räume, Stationen, Text, Empfang und Senden.
  Die Plattform reicht empfangene Bytes an `Client::feed` weiter und verschickt, was über `Host::send` kommt.
- `gsm` – GSM 06.10 im WAV49-Format (FRN-Sprachpaket 325 Byte = 1600 Samples), Rust-Fassung von libgsm,
  Bit für Bit gleich (Referenzdaten in `test/fixtures`).
- `text` – Latin-1/UTF-8 und Hilfen für die FRN-Tags.

```sh
cd crates/n8-core
cargo test            # Protokoll- und Codec-Tests
cargo build --target riscv32imc-unknown-none-elf   # Probe ohne std
```
