#!/usr/bin/env python3
"""
check_docs.py – prüft Doku, Projektseite und README auf typische Fehler. Läuft bei jedem Build
auf GitHub (.github/workflows/firmware.yml) und lokal:  python3 tools/check_docs.py

Geprüft wird:
  1. Verweise auf eigene Dateien (href/src in HTML, Links und Bilder in Markdown) – gibt es die Datei?
  2. Sprungziele (#…) auf der Projektseite und in der Doku – gibt es die ID genau einmal?
  3. Abbildungen: fortlaufend nummeriert, Verweise „Abb. n“ / „Fig. n“ zeigen auf vorhandene Abbildungen
  4. Deutsch und Englisch gleich aufgebaut: gleich viele Kapitel, Unterkapitel, Abbildungen, Tabellen
  5. Firmwaregröße überall gleich (Stand tools/build_sizes.json, siehe tools/update_sizes.py)
Fehler werden aufgelistet; der Rückgabewert ist dann 1 (der Build schlägt fehl).
"""
import json
import os
import re
import sys
from collections import Counter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DE, EN = 'docs/dokumentation.html', 'docs/documentation.en.html'
HTML = [DE, EN, 'docs/index.html']
MD = ['README.md', 'README.en.md', 'HARDWARE.md', 'HARDWARE.en.md', 'SOFTWARE.md', 'SOFTWARE.en.md']
errors = []


def read(p):
    return open(os.path.join(ROOT, p), encoding='utf-8').read()


def local_target(base, url):
    """Pfad einer eigenen Datei zu einem Link, oder None für externe Links und Sprungmarken."""
    url = url.split('#')[0].split('?')[0]
    if not url or re.match(r'^[a-z]+:', url) or url.startswith('//'):
        return None
    return os.path.normpath(os.path.join(ROOT, os.path.dirname(base), url))


def strip_svg(s):
    return re.sub(r'<svg.*?</svg>', '', s, flags=re.S)       # eingebettete Grafiken: keine Datei-Links


# 1. Dateiverweise
for f in HTML:
    s = strip_svg(read(f))
    for url in re.findall(r'(?:href|src)="([^"]+)"', s):
        t = local_target(f, url)
        if t and not os.path.exists(t):
            errors.append(f'{f}: Datei fehlt: {url}')
for f in MD:
    s = read(f)
    for url in re.findall(r'\]\(([^)\s]+)\)', s) + re.findall(r'<img src="([^"]+)"', s):
        t = local_target(f, url)
        if t and not os.path.exists(t):
            errors.append(f'{f}: Datei fehlt: {url}')

# 2. Sprungziele
for f in HTML:
    s = strip_svg(read(f))
    ids = Counter(re.findall(r'\sid="([^"]+)"', s))
    for i, n in ids.items():
        if n > 1:
            errors.append(f'{f}: ID doppelt: {i} ({n}×)')
    for a in set(re.findall(r'href="#([^"]+)"', s)):
        if a not in ids:
            errors.append(f'{f}: Sprungziel fehlt: #{a}')

# 3. Abbildungen
for f, word in ((DE, 'Abb.'), (EN, 'Fig.')):
    s = read(f)
    nums = [int(n) for n in re.findall(r'<figcaption>' + re.escape(word) + r' (\d+) –', s)]
    if nums != list(range(1, len(nums) + 1)):
        errors.append(f'{f}: Abbildungen nicht fortlaufend nummeriert: {nums}')
    text = re.sub(r'<figcaption>.*?</figcaption>', '', s, flags=re.S)
    for a, b in re.findall(re.escape(word) + r' (\d+)(?: (?:und|and) (\d+))?', text, flags=re.I):
        for n in (a, b):
            if n and int(n) > len(nums):
                errors.append(f'{f}: Verweis auf {word} {n}, es gibt nur {len(nums)}')

# 4. Deutsch und Englisch gleich aufgebaut
def shape(s):
    s = strip_svg(s)
    return {'Kapitel': len(re.findall(r'<h2>', s)), 'Unterkapitel': len(re.findall(r'<h3[ >]', s)),
            'Abbildungen': len(re.findall(r'<figure', s)), 'Tabellen': len(re.findall(r'<table', s)),
            'Schritte': len(re.findall(r'class="step"', s))}
sd, se = shape(read(DE)), shape(read(EN))
for k in sd:
    if sd[k] != se[k]:
        errors.append(f'Deutsch/Englisch verschieden: {k} {sd[k]} gegenüber {se[k]}')

# 5. Firmwaregröße
state = json.load(open(os.path.join(ROOT, 'tools', 'build_sizes.json')))
want = {f'{state["flash"]:,}'.replace(',', '.'), f'{state["flash"]:,}'}
for f in ['README.md', 'README.en.md', DE, EN]:
    found = set(re.findall(r'\b1[.,]\d{3}[.,]\d{3}\b(?= (?:Byte|bytes|von|of))', read(f)))
    for x in found - want - {'1.310.720', '1,310,720'}:
        errors.append(f'{f}: veraltete Firmwaregröße {x} (aktuell {state["flash"]})')

# 6. T-Display-S3-Uhr: gleiche Vektordaten wie die Oszilloskop-Uhr
a = os.path.join(ROOT, 'ESP32_OscilloscopeClock_v2.0', 'DataTable.h')
b = os.path.join(ROOT, 'ESP32S3_TDisplayClock', 'DataTable.h')
if os.path.exists(b) and open(a, 'rb').read() != open(b, 'rb').read():
    errors.append('ESP32S3_TDisplayClock/DataTable.h weicht ab – nach gen_vectors.py neu kopieren')

# 7. Zeitzonen: in beiden Sketchen dieselbe Datei
z1, z2 = (open(os.path.join(ROOT, d, 'zones.h'), 'rb').read() for d in ('ESP32_OscilloscopeClock_v2.0', 'ESP32S3_TDisplayClock'))
if z1 != z2:
    errors.append('zones.h ist in den beiden Sketchen verschieden')

if errors:
    print('\n'.join(errors))
    print(f'check_docs.py: {len(errors)} Fehler')
    sys.exit(1)
print('check_docs.py: alles in Ordnung')
