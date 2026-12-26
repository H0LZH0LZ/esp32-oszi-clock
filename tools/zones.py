"""Zeitzonen aus zones.h als JSON für Einstellungsseite und Demo (tools/gen_s3page.py, tools/gen_demo.py).

zones.h ist in allen Projekten dieselbe Datei, erzeugt in esp32-DigitalRain-Matrix von tools/make_zones.py.
"""
import json
import re
from pathlib import Path

FILE = Path(__file__).resolve().parent.parent / "ESP32S3_TDisplayClock/zones.h"


def zones_json(rules=False):
    rows = re.findall(r'^  \{"([^"]+)", "([^"]+)", "([^"]+)", "([^"]+)", (-?\d+), (-?\d+)\}', FILE.read_text(encoding="utf-8"), re.M)
    out = []
    for i, (name, de, en, rule, january, july) in enumerate(rows):
        z = {"i": i, "id": name, "de": de, "en": en, "january": int(january), "july": int(july)}
        if rules:
            z["tz"] = rule
        out.append(z)
    return json.dumps(out, ensure_ascii=False, separators=(",", ":"))
