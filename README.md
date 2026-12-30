# Oszilloskop-Uhr

🇩🇪 **Deutsch** · 🇬🇧 [English](README.en.md)

Vektoruhr für das Oszilloskop im X/Y-Modus, nach einer Idee von Mauro Pintus (siehe [Herkunft](#herkunft-und-lizenzen)).
Angepasst für einen ESP32-WROOM-32U DevKitC V4 mit externer Antenne, BNC-Ausgängen, ABS-Gehäuse und
optionalem 2,42"-OLED.

<p align="center"><img src="docs/images/oszilloskop_uhr.png" alt="Die Uhr auf dem Oszilloskop" width="380"></p>

**[Projektseite mit Installation im Browser](https://h0lzh0lz.github.io/esp32-oszi-clock/?lang=de)** · **[Demo](https://h0lzh0lz.github.io/esp32-oszi-clock/demo/?lang=de)**

> **Stand:** auf echter Hardware getestet.

## Dokumente

- **[Firmware installieren](https://h0lzh0lz.github.io/esp32-oszi-clock/#kap6)** – direkt im Browser auf den ESP32 schreiben (Chrome/Edge am PC), ohne Arduino-Software · [Sketch als ZIP](docs/firmware/ESP32_OscilloscopeClock_v2.0.zip) für den Arduino Cloud Editor
- **[Dokumentation (PDF)](docs/ESP32_Oscilloscope_Clock_Dokumentation.pdf)** – Aufbauanleitung, Bohrplan 1:1, Bedienung · [English](docs/ESP32_Oscilloscope_Clock_Documentation.pdf)
- **[Hardware](HARDWARE.md)** – Teileliste mit Links, Verdrahtung, Gehäuse
- **[Software](SOFTWARE.md)** – Aufbau der Firmware
- **[Original](https://github.com/maurohh/ESP32_OscilloscopeClock)** – ESP32 Oscilloscope Clock von Mauro Pintus

## Funktionen

- **Core 1** erzeugt ausschließlich die X/Y-Signale (GPIO25/26) – ohne Pausen, ohne Locks.
- **Core 0** übernimmt WLAN, NTP und das OLED. WLAN und der Display-Bus werden dort initialisiert, damit ihre
  Interrupts den Zeichenpfad nicht stören.
- NTP über das eingebaute SNTP des ESP32. Die `NTPtimeESP`-Bibliothek entfällt.
  35 Zeitzonen zur Auswahl (oder die des Browsers) mit automatischer Sommer-/Winterzeit, stündliches Nachsynchronisieren.
- Neue Zeichenroutine mit konstanter Strahlgeschwindigkeit: Alle Linien und Zeiger sind gleich hell, auch schräge. Die Geschwindigkeit ist für ältere Röhrenoszilloskope ausgelegt (ca. 205 Bilder/s, einstellbar). Ein Flimmerschutz hält die Bildrate auch bei langen Verweilzeiten über 75 Bilder/s.
- Kaum sichtbare Rücklaufspuren: optimierte Zeichenreihenfolge, schnelle gebremste Sprünge, Sekundenzeiger als Hin- und Rückweg.
- Optionales OLED (im Prototyp verbaut; die Uhr läuft auch ohne) als reine Textanzeige: Uhrzeit (24h) im 7-Segment-Stil, Kalenderwoche und Datum mit kleinen 7-Segment-Ziffern, Netzwerkname und Signalstärke (dBm), alles horizontal und vertikal zentriert, mit Pixel-Shift gegen Einbrennen.
- Jede NTP-Synchronisierung wird mit Datum und Uhrzeit auf der seriellen Konsole (115200 Baud) gemeldet, ebenso eine Warnung, falls sie ausbleibt.
- Ohne Internet läuft die Uhr trotzdem: Die Uhrzeit lässt sich im Webinterface von Hand stellen
  (oder mit einem Fingertipp vom Handy übernehmen), wahlweise mit fester Sommer- oder Winterzeit.
  Ohne Zeitquelle zählt sie ab einer festen Startzeit hoch.
- **Optional [Echtzeituhr DS3231](https://www.amazon.de/dp/B01H5NAFUY)** (I²C, GPIO21/22): hält Datum und Uhrzeit mit Knopfzelle auch nach einem
  Stromausfall ohne Internet. Im Webinterface einschaltbar, standardmäßig aus.
- Mehrere WLANs: Die Uhr verbindet sich automatisch mit dem stärksten bekannten Netz.
- **Bildverschiebung gegen Einbrennen:** Das Oszilloskop-Bild wandert jede Minute um bis zu 2 Stufen weiter,
  damit sich die Leuchtschicht einer Röhre nicht an denselben Stellen abnutzt (standardmäßig an).
- **Zifferblatt automatisch wechseln:** jede Minute, alle 5/15 Minuten oder stündlich das nächste Zifferblatt; läuft nach dem
  Einschalten weiter (standardmäßig aus).
- **12- oder 24-Stunden-Format** für OLED und Webinterface (12 h mit AM/PM), umschaltbar im Webinterface.
- **Sprache Deutsch oder Englisch** für Webinterface, OLED-Anzeige und Protokoll, umschaltbar im
  Webinterface (Seitenmenü) und gespeichert. Startwert `UI_LANG` in `config.h`.
- **Webinterface** unter `http://scope-clock.local`, für Handys optimiert und ohne Passwort, auch als App auf den
  Startbildschirm. Darstellung hell/dunkel/automatisch, Farbe der Uhr in Grüntönen oder Grau, Protokoll mit Filter (Auswahlliste), Zurücksetzen mit „Rückgängig“.
  Oben zeigt es eine Live-Vorschau des Oszilloskop-Bildes (im hellen Design ohne Hintergrund),
  darunter den Status (Zeitabgleich, WLAN, Signalstärke, Profil, Bildrate, Laufzeit, Arbeitsspeicher,
  Prozessorlast, Grund des letzten Neustarts) und das Protokoll. Außerdem dient es zum Eintragen von
  WLANs. Ein einklappbares Seitenmenü (☰) springt in die Abschnitte und markiert den aktuellen Abschnitt grün, ein schmaler Balken oben zeigt die Scrollposition. **Wischen über die Vorschau
  (nach links oder rechts) wechselt das Zifferblatt**: 1–12, nur 12/3/6/9, Bahnhof (Stundenbalken statt Zahlen), römisch XII/III/VI/IX oder römisch I–XII. Das gilt auch am Oszilloskop und bleibt
  gespeichert. Unter **Einstellungen** lassen sich Oszilloskop-Profil, Zifferblatt,
  Verweilzeit des Strahls, Helligkeit von Zeigern, Minutenstrichen und Ziffern, Rücklauf-Tempo, Zeitzone, Zeitserver (NTP) und OLED
  (Helligkeit 0–100 %, Sekunden, Pixelverschiebung, Drehung um 180°) online ändern. Dazu kommen ein **Testbild** zum Einstellen des Oszilloskops, der **Gerätename** und **Einstellungen sichern/laden** (als Datei). Die Änderungen wirken sofort und bleiben gespeichert. Das Webinterface ist immer
  erreichbar, sobald die Uhr im WLAN ist. Ohne bekanntes WLAN öffnet die Uhr das Setup-WLAN
  **„ScopeClock-Setup“**, das Handy zeigt dann automatisch die Einrichtungsseite.
- Eine Firmware für alle Oszilloskope: Das Profil DIGITAL (Standard) bzw. ANALOG wird im Betrieb
  per BOOT-Taster umgeschaltet und bleibt gespeichert. Getestet werden soll an Tektronix TDS3012,
  HP 54200A und Digilent Analog Discovery 2.
- **Neu: Display-Uhr für das LILYGO T-Display-S3** ([`ESP32S3_TDisplayClock/`](ESP32S3_TDisplayClock/)): dieselbe Uhr ohne Oszilloskop auf dem
  1,9″-Display des ESP32-S3 – drei Ansichten (quer, quer mit Monatskalender, hoch) und fünf Leuchtfarben, umschaltbar mit den
  beiden Tastern, Installation im Browser (Doku Abschnitt 6.5). Mit Einstellungsseite im Browser ([Demo](https://h0lzh0lz.github.io/esp32-oszi-clock/display/?lang=de)).

## Bilder

Die Bilder von Oszilloskop und OLED sind am PC aus den echten Firmware-Daten erzeugt, die Webinterface-Bilder
sind Screenshots der Seite. Fotos des fertigen Geräts folgen.

**Die fünf Zifferblätter und das Testbild** – Wechsel per Wischen über die Vorschau im Webinterface; Antippen zeigt die Uhr im Vollbild

<img src="docs/images/oszilloskop_zifferblaetter.png" alt="Zifferblätter" width="100%">

**Webinterface auf dem Handy** – Startansicht hell und dunkel, Seitenmenü

<img src="docs/images/web_uebersicht.png" alt="Webinterface auf dem Handy" width="100%">

**Verdrahtung** – alle Leitungen gehen in die Schraubklemmen des Breakout-Boards, die Echtzeituhr ist optional

<img src="docs/images/verdrahtung.svg" alt="Verdrahtung" width="100%">

**Aufteilung der Firmware auf die beiden Kerne**

<img src="docs/images/software.svg" alt="Software" width="560">

## Installation

**Schnellstart für die Display-Uhr (T-Display-S3):** zwei Seiten zum Ausdrucken, [Deutsch](docs/Schnellstart.pdf) und [Englisch](docs/Quick-start.pdf)

Am einfachsten geht es ohne Arduino-Software: [Firmware installieren](https://h0lzh0lz.github.io/esp32-oszi-clock/#kap6) schreibt die fertige Firmware direkt im Browser auf den ESP32 (Chrome/Edge am PC). Die Arduino IDE braucht man nur, wenn man die Firmware selbst ändern will:

1. Boardverwalter: **esp32 by Espressif** (2.0.x oder 3.x) installieren, Board **ESP32 Dev Module**.
   Unter **Werkzeuge → Partition Scheme** eine der beiden Varianten wählen:

   | Variante | Partition Scheme | Programmspeicher |
   |---|---|---|
   | **A – Huge APP** (empfohlen) | „Huge APP (3MB No OTA/1MB SPIFFS)“ | 39 %, rund 1,9 MB Reserve |
   | **B – Standard** | „Default 4MB with spiffs (1.2MB APP/1.5MB SPIFFS)“ (Voreinstellung) | 95 %, nur etwa 64 KB Reserve |

   Beide laufen gleich; die Uhr nutzt weder OTA-Updates noch SPIFFS. Gespeicherte WLANs und Einstellungen
   bleiben beim Wechsel erhalten. Meldet die IDE „Sketch too big“, auf Variante A umstellen.
2. Bibliotheksverwalter: **U8g2** (by oliver) installieren.
3. `ESP32_OscilloscopeClock_v2.0.ino` öffnen und hochladen. Seriellen Monitor auf 115200 Baud stellen.
4. WLAN eintragen: Mit dem Handy das WLAN **„ScopeClock-Setup“** wählen. Die Einrichtungsseite
   öffnet sich automatisch, sonst `http://192.168.4.1` aufrufen. Dort unter Einstellungen → WLAN das Netz
   eintragen (bis zu 10 Netze). Zugangsdaten stehen nie im Quelltext.
   Die Uhr verbindet sich automatisch mit dem stärksten bekannten Netz in Reichweite.
5. Oszilloskop in den X/Y-Modus schalten, 0,5 V/Div, DC-Kopplung. Bei digitalen Oszilloskopen die Zeitbasis
   auf ca. 1 ms/Div und den Trigger auf Auto stellen (Details in HARDWARE.md).
6. **Oszilloskop-Profil per BOOT-Taster:** Standardmäßig ist das Profil DIGITAL eingestellt (digitale
   Oszilloskope). Für ein analoges Röhren-Oszilloskop den BOOT-Taster im Betrieb 3 s halten, das
   OLED zeigt dabei „DIGITAL > ANALOG“ mit Countdown 3, 2, 1, das Oszilloskop das Ziel-Profil und den Countdown
   (auch ohne OLED). Die Einstellung bleibt gespeichert,
   es ist kein neues Hochladen nötig.
   (Den Taster nicht beim Einschalten drücken, sonst startet der ESP32 im Download-Modus.)

Mit PlatformIO: `pio run -t upload` (Variante A, Huge APP) oder `pio run -e standard -t upload` (Variante B). Display-Uhr für das T-Display-S3: `pio run -d ESP32S3_TDisplayClock -t upload`.

Die Startwerte aller Einstellungen (Zeitzone, Pins, Zifferblatt, Verweilzeit des Strahls, Oszilloskop-Profil)
stehen in `ESP32_OscilloscopeClock_v2.0/config.h`. Im Betrieb ändert man sie bequemer im Webinterface.

## Bedienung

| Was | Wie |
|---|---|
| Webinterface öffnen | `http://scope-clock.local` oder die IP-Adresse vom OLED/Log; ohne bekanntes WLAN über das Setup-WLAN „ScopeClock-Setup“ (`http://192.168.4.1`) |
| Zifferblatt wechseln | BOOT-Taster kurz drücken (unter 1 s), im Webinterface über die Vorschau nach links/rechts wischen (am PC: Pfeiltasten), oder Einstellungen → Zifferblatt |
| Oszilloskop-Profil DIGITAL/ANALOG | BOOT-Taster 3 s halten, oder Einstellungen → Oszilloskop-Profil |
| Echtzeituhr DS3231 (optional) | Einstellungen → Uhrzeit → „Echtzeituhr (RTC)“ |
| Werkseinstellungen (alle Einstellungen und WLANs löschen) | BOOT-Taster 10 s halten – ab 5 s zählt das OLED 5 … 1 herunter, Loslassen bricht ab |
| Dunkeltastung über den Z-Eingang (optional, drittes Kabel an GPIO27) | Einstellungen → Oszilloskop → „Dunkeltastung (Z-Eingang)“ |
| Uhrzeit ohne Internet stellen | Einstellungen → „Uhrzeit stellen“ (erscheint nur, solange kein Zeitserver erreichbar ist); Sommer-/Winterzeit automatisch oder fest |
| 12/24-Stunden-Format | Einstellungen → „Zeitformat“ |
| Sprache Deutsch/English | Seitenmenü (☰) → „Sprache“ (Auswahlliste) |
| WLAN hinzufügen/löschen | Einstellungen → WLAN (auch direkt über das Seitenmenü) |
| Oszilloskop einstellen | Einstellungen → Oszilloskop → „Testbild“ (Rahmen, Kreis, Mittelkreuz; wird nicht gespeichert). Nach dem Einschalten erscheint es automatisch 10 s lang |
| Gerätename, Sicherung, alles zurücksetzen | Einstellungen → System |
| Protokoll leeren | Abschnitt Protokoll → „Leeren“ |
| Fehlersuche | Abschnitt Protokoll im Webinterface, oder serieller Monitor (115200 Baud) |

## Stand und Tests

**Echter Build** mit Arduino-CLI 1.6.0, Board „ESP32 Dev Module“, Standard-Partitionsschema
(1,25 MB Programm), alle Warnungen eingeschaltet. Er läuft ohne Fehler und ohne Warnungen durch:

| Board-Paket | Programmspeicher | Globale Variablen (RAM) |
|---|---|---|
| esp32 3.3.12 | 1.269.282 Byte (96 %) | 76.348 Byte (23 %) |
| esp32 2.0.17 | 866.053 Byte (66 %) | 61.048 Byte (18 %) – Stand vor Menü und Zifferblatt-Umschaltung |

Die Konfigurationsvarianten (Profil ANALOG/DIGITAL, Z-Dunkeltastung, Zifferblatt 0/1/2,
`USE_FAST_DAC 0`, EXCEL-Modus) wurden vor dem Webinterface ebenfalls ohne Warnungen gebaut.
Mit dem empfohlenen Partitionsschema **Huge APP** belegt dieselbe Firmware 1.269.282 von 3.145.728 Byte
(**40 %**), mit „Minimal SPIFFS“ 62 %.

Zusätzlich auf dem PC simuliert: Strahlverlauf (Helligkeit, Rücklaufspuren, Bildrate),
OLED-Inhalt, BOOT-Taster, Kalenderwoche, Speicherzugriffe (AddressSanitizer). Die Webseite
wurde in Chromium mit iPhone-Bildschirmgröße gegen nachgebildete Schnittstellen der Uhr
getestet: ohne JavaScript-Fehler, ohne seitliches Scrollen, im hellen und im dunklen Design.
**Auf echter Hardware getestet, die Uhr läuft.** Typische Stellschrauben für die Inbetriebnahme stehen in
[HARDWARE.md](HARDWARE.md) und [SOFTWARE.md](SOFTWARE.md).

### Version

Die erste Stelle zeigt den Stand: `0` noch nicht am Board getestet, `1` getestet, `2` getestet und auf einem fremden Projekt aufgebaut. Die mittlere zählt größere Änderungen, die letzte kleinere. Diese zählt von selbst: Jeder Commit mit einer Änderung an Code oder Webseite erhöht sie um eins, reine Text- und Doku-Änderungen nicht. Für eine größere Änderung setzt man die Grundversion `FW_VERSION` in `ESP32_OscilloscopeClock_v2.0/ESP32_OscilloscopeClock_v2.0.ino` von Hand, zum Beispiel auf `1.3.0`. `python3 tools/version.py` zeigt die aktuelle Nummer. Auf dem Gerät steht sie unter „Status“ auf der Einstellungsseite und beim Einschalten auf dem kleinen Display.

## Herkunft und Lizenzen

Die Idee stammt von der **ESP32 Oscilloscope Clock von Mauro Pintus** (Milano 2018):
https://github.com/maurohh/ESP32_OscilloscopeClock – vielen Dank dafür!

Diese Version ist eigenständig neu geschrieben: Firmware, Webinterface und alle Vektorgrafiken
(Zifferblatt, Ziffern, Zeiger – erzeugt mit `tools/gen_vectors.py`). Dateien des Originals sind
nicht mehr enthalten.

Die Schrift des Webinterfaces ist eine verkleinerte Fassung von **Raleway** (Copyright 2010 The
Raleway Project Authors, SIL Open Font License 1.1 – Lizenztext in [fonts/OFL.txt](fonts/OFL.txt)).
Weil die OFL für veränderte Fassungen einen eigenen Namen verlangt, heißt sie hier „ScopeClock Sans“.

MIT-Lizenz, © 2026 Christian Holz – siehe [LICENSE](LICENSE) (englischer Text mit deutscher Übersetzung). Nutzen, ändern und weitergeben ist erlaubt,
der Copyright-Hinweis muss erhalten bleiben. Schrift (fonts/) und ESP Web Tools (docs/ewt/) haben eigene
Lizenzen (SIL OFL 1.1 bzw. Apache 2.0).
