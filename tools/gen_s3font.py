#!/usr/bin/env python3
"""Erzeugt ESP32S3_TDisplayClock/s3font.h – Raleway als Bitmap-Schrift für das T-Display-S3.

Die Schrift ist dieselbe wie im Webinterface (fonts/Raleway-VF.ttf, Schnitt Light 300, Raleways
Original-Ziffern). Jede Größe wird mit 8 Bit Graustufen (Kantenglättung) als Tabelle abgelegt.
Ziffern bekommen eine gemeinsame Breite, damit die Uhrzeit beim Sekundenwechsel nicht wackelt.

Aufruf:   python3 tools/gen_s3font.py > ESP32S3_TDisplayClock/s3font.h
Benötigt: Pillow (pip install pillow)
"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / 'fonts' / 'Raleway-VF.ttf'
WEIGHT = 300

DIGITS = '0123456789: '
FULL = (''.join(chr(i) for i in range(0x20, 0x7F)) + 'äöüÄÖÜß–·…°×„“‘’')
# Name, Pixelgröße, Zeichenvorrat (große Größen nur für die Uhrzeit)
SIZES = [('F34', 34, DIGITS), ('F30', 30, DIGITS), ('F22', 22, DIGITS),
         ('F15', 15, FULL), ('F12', 12, FULL), ('F9', 9, FULL)]


def build(name, px, chars):
    f = ImageFont.truetype(str(SRC), px)
    try:
        f.set_variation_by_axes([WEIGHT])
    except Exception:
        pass
    glyphs = []
    dig_adv = max(f.getlength(c) for c in '0123456789')
    for ch in sorted(set(chars), key=ord):
        adv = f.getlength(ch)
        l, t, r, b = f.getbbox(ch, anchor='ls')
        w, h = max(0, r - l), max(0, b - t)
        data = b''
        if w and h:
            im = Image.new('L', (w, h), 0)
            ImageDraw.Draw(im).text((-l, -t), ch, font=f, fill=255, anchor='ls')
            data = im.tobytes()
        xo = l
        if ch.isdigit():                       # gemeinsame Breite, Ziffer mittig in der Zelle
            xo += round((dig_adv - adv) / 2)
            adv = dig_adv
        glyphs.append((ord(ch), w, h, xo, t, round(adv), data))
    asc = -f.getbbox('H', anchor='ls')[1]
    return glyphs, asc


def main():
    out = ['// ERZEUGT mit tools/gen_s3font.py – nicht von Hand ändern.',
           '// Raleway (SIL Open Font License 1.1, fonts/OFL.txt), Schnitt Light, 8 Bit Graustufen.',
           '#pragma once', '#include <stdint.h>', '',
           'struct S3Glyph { uint16_t cp; uint8_t w, h; int8_t xo, yo; uint8_t adv; uint32_t off; };',
           'struct S3Font  { const S3Glyph *g; uint16_t n; const uint8_t *bits; uint8_t asc; uint8_t px; };', '']
    for name, px, chars in SIZES:
        glyphs, asc = build(name, px, chars)
        bits = b''
        rows = []
        for cp, w, h, xo, yo, adv, data in glyphs:
            rows.append(f'  {{0x{cp:04x},{w},{h},{xo},{yo},{adv},{len(bits)}}},')
            bits += data
        out.append(f'static const uint8_t {name}_bits[] = {{')
        for i in range(0, len(bits), 32):
            out.append('  ' + ','.join(str(x) for x in bits[i:i + 32]) + ',')
        out.append('};')
        out.append(f'static const S3Glyph {name}_g[] = {{')
        out += rows
        out.append('};')
        out.append(f'static const S3Font {name} = {{ {name}_g, {len(glyphs)}, {name}_bits, {asc}, {px} }};')
        out.append('')
    print('\n'.join(out))


if __name__ == '__main__':
    main()
