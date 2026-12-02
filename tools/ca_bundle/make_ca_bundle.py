#!/usr/bin/env python3
"""Baut src/ca_bundle.h – die vertrauenswürdigen Wurzelzertifikate für HTTPS mit Zertifikatsprüfung (Autoupdate).

Format wie das x509_crt_bundle von ESP-IDF / arduino-esp32 (WiFiClientSecure::setCACertBundle):
  2 Byte Anzahl, dann je Zertifikat 2 Byte Namenslänge, 2 Byte Schlüssellänge, Subject (DER), Public Key (DER),
  sortiert nach Subject – der ESP32 sucht darin binär nach dem Aussteller der obersten Kette.
Im Flash liegen ~60 KB, im RAM nur eine Zeigertabelle (4 Byte je Zertifikat).

Eingaben: mozilla.pem (Mozilla-Liste, wie sie ESP-IDF mitliefert – zum Auffrischen die aktuelle
cacrt_all.pem von esp-idf/components/mbedtls/esp_crt_bundle holen) und extra.pem.
Aufruf: python3 tools/ca_bundle/make_ca_bundle.py
"""
import re
import struct
import sys
import warnings
from pathlib import Path

from cryptography import x509
from cryptography.hazmat.primitives import serialization

HERE = Path(__file__).resolve().parent
OUT = HERE.parent.parent / "src" / "ca_bundle.h"


def certs(path):
    pem = path.read_text(encoding="utf-8")
    for m in re.findall(r"-----BEGIN CERTIFICATE-----.*?-----END CERTIFICATE-----", pem, re.S):
        with warnings.catch_warnings():
            warnings.simplefilter("ignore")
            yield x509.load_pem_x509_certificate(m.encode())


def main():
    seen, entries = set(), []
    for f in ("mozilla.pem", "extra.pem"):
        for c in certs(HERE / f):
            name = c.subject.public_bytes()
            key = c.public_key().public_bytes(serialization.Encoding.DER, serialization.PublicFormat.SubjectPublicKeyInfo)
            if (name, key) in seen:
                continue
            seen.add((name, key))
            entries.append((name, key))
    entries.sort(key=lambda e: e[0])
    blob = struct.pack(">H", len(entries)) + b"".join(struct.pack(">HH", len(n), len(k)) + n + k for n, k in entries)
    lines = [", ".join(f"0x{b:02x}" for b in blob[i:i + 20]) for i in range(0, len(blob), 20)]
    OUT.write_text(
        "// Erzeugt von tools/ca_bundle/make_ca_bundle.py – nicht von Hand ändern.\n"
        f"// {len(entries)} Wurzelzertifikate (Mozilla + tools/ca_bundle/extra.pem), {len(blob)} Bytes.\n"
        "#pragma once\n#include <stdint.h>\n\n"
        f"static const uint8_t n8_ca_bundle[{len(blob)}] = {{\n    " + ",\n    ".join(lines) + "\n};\n",
        encoding="utf-8")
    print(f"{OUT}: {len(entries)} Zertifikate, {len(blob)} Bytes")


if __name__ == "__main__":
    sys.exit(main())
