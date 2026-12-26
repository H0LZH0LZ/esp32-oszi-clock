#!/usr/bin/env bash
# Baut die Display-Uhr für den Browser nach docs/display/. Nach Änderungen an ESP32S3_TDisplayClock/ ausführen.
#   pip install ziglang==0.15.2
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p docs/display
${ZIG:-python3 -m ziglang} c++ -target wasm32-wasi -O2 -std=c++17 -fno-exceptions -fno-rtti -mexec-model=reactor \
  -Wl,--strip-all -I ESP32S3_TDisplayClock -o docs/display/s3.wasm tools/s3_emu.cpp
python3 tools/gen_s3page.py   # Einstellungsseite für Firmware und Demo
