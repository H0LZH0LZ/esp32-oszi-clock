#!/usr/bin/env python3
"""Einstellungsseite der Display-Uhr (T-Display-S3) aus web/display/ erzeugen.

  gen_s3page.py          ESP32S3_TDisplayClock/webpage.h (gzip und Schrift, liefert die Uhr aus) und docs/display/ (Demo)
"""
import gzip
import re
import shutil
from pathlib import Path

from zones import zones_json

ROOT = Path(__file__).resolve().parent.parent
WEB, OUT = ROOT / "web/display", ROOT / "docs/display"
DEMO = ('<div class="demo"><span data-i="demo"><b>Demo:</b> Das ist die Seite, die dein Board ausliefert. Die Uhr läuft mit dem Code der Firmware, '
        'alles andere ist simuliert.</span></div>')


def c_array(name, data):
    rows = (",".join(map(str, data[i:i + 32])) for i in range(0, len(data), 32))
    return f"static const uint8_t {name}[] PROGMEM = {{\n" + ",\n".join(rows) + f"\n}};\nstatic const size_t {name}_LEN = {len(data)};\n"


page = (WEB / "index.html").read_text(encoding="utf-8")
assert "/*ZONES*/[]" in page
page = page.replace("/*ZONES*/[]", zones_json())
device = page.replace("<script>/*CLOCK*/</script>\n", "").replace("<script>/*MOCK*/</script>\n", "")
device = re.sub(r"<!--.*?-->\n?", "", device, flags=re.S)
gz = gzip.compress(device.encode(), 9, mtime=0)
(ROOT / "ESP32S3_TDisplayClock/webpage.h").write_text(
    "// ERZEUGT von tools/gen_s3page.py aus web/display/, nicht von Hand ändern. Schrift: Raleway, SIL Open Font License.\n"
    "#pragma once\n#include <Arduino.h>\n\n" + c_array("PAGE_GZ", gz) + c_array("FONT_WOFF2", (WEB / "font.woff2").read_bytes()), encoding="utf-8")

OUT.mkdir(parents=True, exist_ok=True)
demo = page.replace("<script>/*CLOCK*/</script>\n", "").replace("/*MOCK*/", (WEB / "mock.js").read_text(encoding="utf-8")).replace("<!--DEMO-->", DEMO)
demo = demo.replace("<title>Oszi-Uhr</title>", "<title>Oszi-Uhr – Demo der Display-Uhr</title>")
demo = demo.replace("</head>", "<style>\n" + (WEB / "board.css").read_text(encoding="utf-8") + "</style></head>", 1)
demo = demo.replace("</body>", "<script src=\"tasten.js\"></script>\n<script>boardKeys.demo('.pcb','#kBoot','#kKey')</script>\n</body>", 1)
(OUT / "index.html").write_text(demo, encoding="utf-8")
shutil.copy(WEB / "tasten.js", OUT / "tasten.js")   # Tasten am gezeichneten Board
shutil.copy(WEB / "font.woff2", OUT / "font.woff2")
print(f"webpage.h (S3): {len(device.encode())} Bytes, komprimiert {len(gz)}")
