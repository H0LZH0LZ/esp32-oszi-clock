# CLAUDE.md – esp32-oszi-clock

Analoge Uhr auf dem Oszilloskop, dazu eine Display-Uhr für das LILYGO T-Display-S3. Aufbau, Bedienung und Technik stehen in [`README.md`](README.md).

## Zusammenarbeit
- Antworte auf Deutsch und eher knapp. Commit-Texte auf Deutsch.
- Jede inhaltliche Änderung in beiden Sprachen: `README.md` und `README.en.md`, Projektseite, Demo.
- Schreibe nie „am Gerät getestet“, bevor der Nutzer es bestätigt hat.

## Projektseite (gilt für alle ESP-Projekte)
- **Links & Dokumente** in fester Reihenfolge: Demo, GitHub, Schnellstart (PDF), „Installieren“ (Im Browser, Arduino IDE, PlatformIO), „Vorbilder und Quellen“. Die Demo steht nur dort als Kachel, kein eigener Knopf.
- **Schnellstart:** zweiseitige PDFs `docs/Schnellstart.pdf` und `docs/Quick-start.pdf`, Quelle `docs/schnellstart/`, Schrift Raleway. Ändern sich Bedienung oder Einstellungen: Texte dort anpassen und `node tools/make_schnellstart.js` laufen lassen.
- **Querformat ist Standard** (Wunsch des Nutzers): Grundeinstellung, Demo, Bilder und Anleitungen zeigen das Display quer, USB-Buchse rechts, KEY oben, BOOT unten.
- **Einstellungsseite der Display-Uhr** (`web/display/`, Demo `docs/display/`): Menü wie in allen anderen Projekten: Sprache, Darstellung, dann „Abschnitte“ mit dem Eigenen, danach WLAN, Status, Protokoll, Zurücksetzen, zuletzt „Hilfe“. Die Oszilloskop-Uhr selbst behält ihr eigenes Menü (Wunsch des Nutzers).
- **WLAN in allen Projekten gleich:** bis zu 8 Netze (Oszilloskop-Uhr 10), das stärkste zuerst; ist keins erreichbar, öffnet sich das Setup-WLAN von selbst (Passwort einstellbar, das Display zeigt es). Kein Neustart nach Änderungen.
- **Mehrere Boards im selben Netz nummerieren sich** (Wunsch des Nutzers). `names.h/.cpp` ist in allen Projekten dieselbe Datei (hier in `ESP32S3_TDisplayClock/`; die Oszilloskop-Uhr hat ihr eigenes, gleichwertiges Verfahren in `c_wlan.ino`): `<Name>-1.local`, `-2.local` …, auf `<Name>.local` hört das erste. Änderungen daran in alle Projekte übernehmen; der Test liegt in `esp32-DigitalRain-Matrix/tests/names/`.
- **Zeitzonen:** `zones.h` ist in allen Projekten dieselbe Datei (hier in beiden Sketchen). Neue Zonen in `esp32-DigitalRain-Matrix/tools/make_zones.py` nur hinten anfügen, dort erzeugen und testen (`tests/test_zones.py`), dann kopieren.
- **Display-Uhr im Browser:** `bash tools/build_s3_demo.sh` baut `docs/display/` und `ESP32S3_TDisplayClock/webpage.h` aus `web/display/` und dem Code der Firmware, die Übersichtsseite bindet es ein. Nach Änderungen an `ESP32S3_TDisplayClock/` ausführen.
- **Board zeichnen:** T-Display-S3 wie auf den Produktfotos: Platine schwarz, blau ist nur der Streifen am Display. Die Zeichnung steckt als SVG in `docs/schnellstart/*.html` und als CSS-Hintergrund der Anzeige auf der Projektseite, von dort kopieren.
- **Tasten am gezeichneten Board** (Wunsch des Nutzers): Auf Projektseite und Demo bedient man BOOT und KEY direkt am gemalten Board, darunter stehen nur zwei Textzeilen und keine Knöpfe. Das macht `tasten.js`, in allen Projekten dieselbe Datei; Änderungen in alle übernehmen. Auf dem Gerät selbst bleiben die Knöpfe, dort ist kein Board gezeichnet.
- **Schnellstart ohne Installationswege:** Schritt 1 verweist nur auf die Links der Projektseite.
- **Links**, die von der Seite wegführen, öffnen einen neuen Tab, Sprünge innerhalb der Seite nicht.
- **Drei Lademöglichkeiten** immer anbieten, in README und Projektseite: im Browser, Arduino IDE, PlatformIO.
- Die Display-Uhr hat eine eigene Grundversion `FW_VERSION` in `ESP32S3_TDisplayClock/config.h`.
- GitHub Actions baut `docs/` nach jedem Push neu und committet das Ergebnis, vor dem nächsten Push also erst holen.

## Version (gilt für alle ESP-Projekte)
- **Vorne:** `0` = noch nie am Board getestet. Nach dem Test `1` = eigenes Projekt oder `2` = baut auf einem fremden Projekt auf. Umstellen nur, wenn der Nutzer den Test bestätigt hat, die beiden anderen Stellen bleiben dabei. Die Zahl fällt nie zurück, auch wenn später Ungetestetes dazukommt. **Dieses Projekt: `2`** (baut auf einem fremden Projekt auf).
- **Mitte:** größere Änderung, also etwas Neues, das man bemerkt (neuer Stil, neue Ansicht, neue Einstellung). Dafür in der Grundversion `FW_VERSION` in `ESP32_OscilloscopeClock_v2.0/ESP32_OscilloscopeClock_v2.0.ino` die mittlere Stelle um eins erhöhen und die letzte auf `0` setzen. Mehrere Neuerungen, die zusammen hochgeladen werden, zählen einmal.
- **Hinten:** kleinere Änderung (Fehler, Aussehen, Texte). `tools/version.py` zählt sie mit jedem Commit an Code oder Webseite selbst hoch. **Nicht von Hand erhöhen.**
- Im Zweifel ist es eine kleinere Änderung.
- **Nummer sichtbar** (Wunsch des Nutzers): Jede Firmware zeigt ihre Nummer an, auf der Webseite des Geräts unter „Status“ und auf dem Display in der WLAN-Info oder beim Einschalten. Immer `FW_VERSION` benutzen, nie eine Zahl von Hand eintragen.
- Commits des automatischen Baus enthalten „neu gebaut“ und zählen nicht. Diese Worte sonst in keiner Commit-Nachricht verwenden.
