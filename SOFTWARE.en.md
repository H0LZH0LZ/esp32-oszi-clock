# Software – ESP32 Oscilloscope Clock v2.0

🇩🇪 [Deutsch](SOFTWARE.md) · 🇬🇧 **English**

This document describes how the firmware is structured. For wiring and enclosure see
[HARDWARE.en.md](HARDWARE.en.md), for the quick start the [README](README.en.md).
Web interface, OLED and log can be switched between German and English. Labels are quoted in
German with the English label in parentheses. Code comments are in German.

## Files

| File | Content |
|---|---|
| `ESP32_OscilloscopeClock_v2.0/ESP32_OscilloscopeClock_v2.0.ino` | firmware, main file: description, includes, types, shared state, log |
| `…/a_bildausgabe.ino` | picture output on core 1: vector engine, polylines, dials, round trip, flicker guard, `scopeTask` |
| `…/b_zeit_rtc.ino` | time (NTP, by hand) and DS3231 real-time clock |
| `…/c_wlan.ino` | Wi-Fi, connection log, mDNS with number (`-1`, `-2` …), overview name, clock discovery, setup network |
| `…/d_web.ino` | web server, JSON interfaces, settings (NVS) |
| `…/e_oled.ino` | OLED, 7-segment digits, BOOT button |
| `…/f_ui_start.ino` | `uiTask` (core 0), `setup()`, `loop()` – the letters set the order in which the Arduino IDE joins the files |
| `ESP32_OscilloscopeClock_v2.0/config.h` | All settings: time zone, NTP, pins, OLED, beam dwell time, oscilloscope profile, dial |
| `ESP32_OscilloscopeClock_v2.0/zones.h`, `ESP32S3_TDisplayClock/zones.h` | 35 time zones with daylight saving rule, the same file twice. Generated in `esp32-DigitalRain-Matrix` by `tools/make_zones.py` |
| `ESP32_OscilloscopeClock_v2.0/DataTable.h` | Vector data for dial, digits and hands – generated with `tools/gen_vectors.py` |
| `tools/gen_vectors.py` | Generates `DataTable.h` and, with `--vectors`, the preview data `vectors.h` (Python 3, no extra packages) |
| `ESP32_OscilloscopeClock_v2.0/vectors.h` | Preview data for `/api/vectors`: the same tables as gzip-compressed JSON (approx. 2 KB), generated with `python3 tools/gen_vectors.py --vectors` |
| `ESP32_OscilloscopeClock_v2.0/webpage.h` | Web interface: one page (HTML, CSS, JavaScript) in flash |
| `web/index.html` | Source of the web page – after changes run `python3 tools/gen_webpage.py` (generates `webpage.h`, gzip) |
| `tools/gen_firmware.py`, `.github/workflows/firmware.yml` | GitHub builds the firmware after every change to the sketch (esp32 3.3.12, U8g2, default partition scheme, no warnings) and stores it in `docs/firmware/`: four parts + `manifest.json` for the “Install firmware” button on the project page (ESP Web Tools – the parts separately so that NVS with Wi-Fi networks and settings is kept on an update) and the sketch as a ZIP for the Arduino Cloud Editor |
| `tools/update_sizes.py`, `tools/check_docs.py` | During the build on GitHub: enter program size and memory in README and docs; check links, anchors, figure numbers, DE/EN structure and firmware size (locally: `python3 tools/check_docs.py`). The workflow also builds the test page, PDFs and project page. |
| `tools/gen_ewt.py` | Stores ESP Web Tools 10.4.0 (“Install firmware” button) in `docs/ewt/` with the dialogs translated into German – the language follows the project page (`ewtT()`) |
| `docs/index.html` (chapter 11.3) | Serial console in the browser: Web Serial at 115200 baud, shown with `<ewt-console>` from `docs/ewt/console.js`; restart, download, disconnect |
| `tools/number_docs.py` | Numbers the subsections of the documentation (6.1, 6.2 …) and builds the two-level table of contents – runs automatically with `node tools/gen_pdf.js` |
| `tools/gen_site.py` | Inserts chapters 1–11 of the documentation (from `docs/dokumentation.html` and `docs/documentation.en.html`) as collapsible sections into the project page `docs/index.html` |
| `docs/index.html`, `docs/demo/index.html` | Project page and test page for GitHub Pages (source: folder `docs/`, online at https://h0lzh0lz.github.io/esp32-oszi-clock/). Test page: the same web page with simulated interfaces, runs in a browser without an ESP32 – generated with `python3 tools/gen_demo.py` from `webpage.h`, `font.h` and `web/demo/mock-api.js`, `mock-settings.js`, `demo-ui.js` |
| `ESP32_OscilloscopeClock_v2.0/font.h` | Web interface font (“ScopeClock Sans” = reduced Raleway, two static styles Light (300) for text and SemiBold (600) for headings/buttons, WOFF2, approx. 30 KB in total), served at `/font.woff2` and `/font-600.woff2` – generated with `tools/gen_font.py` |
| `tools/gen_font.py` | Generates `font.h` from `fonts/Raleway-VF.ttf` with a fixed character set – the same input always gives the same file (needs `pip install fonttools brotli`) |
| `fonts/Raleway-VF.ttf` | Font source (Raleway, variable font), also used by the PDF documentation |
| `fonts/OFL.txt` | Font licence (SIL Open Font License 1.1) |
| `ESP32_OscilloscopeClock_v2.0/icon.h` | App icon (`/icon.svg`, `/icon.png` 192 px) and `/manifest.json` for “Add to home screen” – generated with `tools/gen_icon.py` (needs Pillow) |
| `ESP32S3_TDisplayClock/` | Display clock for the LILYGO T-Display-S3 (ESP32-S3, 1.9″, 170 × 320): `ESP32S3_TDisplayClock.ino` (display via LovyanGFX, buttons, Wi-Fi with setup network, NTP, NVS), `render.h` (drawing without hardware: brightness buffer, lines with glow, text, calendar, three views), `config.h` (pins, start values), `keys.h`, `s3font.h` (Raleway as bitmap) and `DataTable.h` (copy, `check_docs.py` checks they are identical) |
| `tools/gen_s3font.py` | Generates `ESP32S3_TDisplayClock/s3font.h` from `fonts/Raleway-VF.ttf` (Light, 8-bit greyscale, digits with equal width) – needs Pillow |
| `tools/s3_preview.cpp` | Compiles `render.h` on a PC and writes the views as images: `g++ -O2 -std=c++17 -I ESP32S3_TDisplayClock tools/s3_preview.cpp -o s3_preview` |
| `platformio.ini` | Alternative to the Arduino IDE |

## Division of work between the two cores

```
            Core 1                                   Core 0
 ┌──────────────────────────┐          ┌────────────────────────────────────────┐
 │ scopeTask                │          │ uiTask (every 10 ms)                   │
 │  forever:                │  g_time  │  publishTime()  → g_timePacked         │
 │   read time   ◄──────────┼──Packed──┤  buttonPoll()   → g_scopeProfile       │
 │   hour, minute hand      │ (32 bit) │  oledUpdate()   every 200 ms (SPI)     │
 │   second hand out        │          │  wifiLogChanges() every second         │
 │   dial round trip        │ g_scope- │  webLoop()      web server             │
 │   second hand back       │◄─Profile─┤                                        │
 │   → DAC GPIO25 / GPIO26  │ (1 byte) ├────────────────────────────────────────┤
 └──────────────────────────┘          │ wifiTask: WiFiMulti, keep connection   │
                                       │ system:   Wi-Fi stack, SNTP client     │
                                       └────────────────────────────────────────┘
```

- **Core 1** draws without any pause so that the picture on the oscilloscope does not flicker.
  The task never waits for a lock, never calls `vTaskDelay()` and reads exactly one 32-bit value
  per frame. The idle watchdog of core 1 is therefore disabled (`disableCore1WDT()`); instead the uiTask checks `g_frameCount` every second and restarts after 10 s of standstill (reason kept in RTC memory, logged after the start).
- **Core 0** handles everything else. Wi-Fi and the display bus (SPI) are initialised in the
  `uiTask` so that their interrupts run on core 0.
- The functions of the drawing path (`beamPoint`, `beamMove`, `PlotTable`, DAC access) are placed
  in internal RAM with `IRAM_ATTR`, as are the tables in `DataTable.h`. There are therefore no
  flash cache misses that would make the timing – and thus the brightness – uneven.

### Shared data

| Variable | Writer | Reader | Protection |
|---|---|---|---|
| `g_timePacked` (h/min/s) | uiTask | scopeTask | 32-bit access is atomic |
| `g_scopeProfile` (ANALOG/DIGITAL) | uiTask (BOOT button, web), `setup()` | scopeTask (`beamJump`) | 1 byte, atomic |
| `g_dialStyle` (dial 0–3) | uiTask (web interface), `setup()` | scopeTask (rebuilds the round trip) | 1 byte, atomic |
| `g_frameCount` (frame counter) | scopeTask | uiTask (frame rate) | 32-bit access is atomic |
| Log ring buffer | `logMsg()` on both cores | web interface | spinlock |
| `g_ntpSynced` | SNTP callback | uiTask | `bool`, atomic |
| `g_timeManual` | web interface (`POST /api/time`) | uiTask | `bool`, atomic |
| `s_lang` (language), `s_dstForced` (summer/winter time set by hand) | uiTask (web interface) | uiTask | core 0 only |
| `g_lastSyncEpoch` | SNTP callback | uiTask | spinlock (`time_t` is 64 bit) |

## Time and NTP

- `configTzTime()` starts the built-in SNTP client of ESP-IDF and sets the time zone (`TZ_INFO`,
  incl. daylight saving rule). It waits by itself until Wi-Fi is up and then re-syncs every
  `NTP_SYNC_INTERVAL_MS` (default: 1 h).
- After every sync it calls `onNtpSync()`. The function only records the timestamp; console
  output is done by `wifiLogChanges()`.
- Before the first sync `currentTime()` counts up from `FALLBACK_H:M:S`. Date and calendar week are
  unknown then. After the first sync the ESP32 system clock keeps running by itself, even without
  Wi-Fi.
- **Without internet** the time can be set in the web interface (`POST /api/time`): either as
  Unix time from the phone (`epoch`, „Uhrzeit dieses Geräts übernehmen“ – take over this device's
  time) or as date and time from the input fields (`local`, interpreted in the configured time zone,
  converted with `mktime()`). `settimeofday()` sets the system clock, `g_timeManual` marks it as
  valid (`timeValid()`). A later NTP sync overwrites it. The ESP32 has no battery-backed real-time
  clock: after a restart the time has to be set again.
- **Summer/winter time for manual input:** „Automatisch“ (Automatic, rules of the time zone),
  „Sommerzeit“ (Summer time) or „Winterzeit“ (Winter time) (`dst` = -1/1/0). When fixed,
  `applyDstOverride()` sets a time zone without switching rule, e.g. `CEST-2:00` instead of
  `CET-1CEST,M3.5.0,M10.5.0/3` (`tzPart()` reads name and offset from the POSIX time zone). With the
  next NTP sync or a time zone change the normal time zone applies again. The choice is only shown
  for time zones with daylight saving time.

## DS3231 real-time clock (optional)

On by default (`RTC_ENABLE 1`), can be switched off under Settings → Time (NVS key `rtc`). The DS3231 is connected
via I²C (`RTC_SDA_PIN` 21, `RTC_SCL_PIN` 22, 100 kHz, address 0x68) and runs in **UTC**. The firmware talks
to it directly via `Wire` (no extra library); all accesses run in the `uiTask`.

- **Start / switching on** (`rtcApply`): if the system time is already valid (NTP or set by hand), it is
  written to the RTC; otherwise the system time is set from the RTC (`g_timeRtc` – counts as a valid time with date).
- **NTP sync** (hourly) and **time set by hand**: update the RTC (`rtcSetFromSystem`, clears the OSF bit).
- **Without NTP:** every 10 min the system clock is corrected from the RTC (`rtcToSystem`) – more accurate than the ESP32 clock.
- The RTC time is **invalid** if the OSF bit is set (oscillator stopped, e.g. battery empty or new) or the date
  is implausible. It is then not used.
- **Status:** `/api/status` → `rtc{enabled,found,valid}` and `ntp.rtc`
  (time currently comes from the RTC). The “Set time” group then does not expand automatically.

## Language (German/English)

- `s_lang` (NVS key `lang`, start value `UI_LANG`) applies to web interface messages, the OLED and
  the log. `tr("german", "english")` picks the text. Log lines keep the language they were written
  in; `loadSettings()` therefore runs before the first output in `setup()`.
- OLED in English: `WiFi …`, `Week 46 - 2026-11-15` (ISO date), “Oscilloscope profile”.
- Web page: written in German, the table `EN` in the script translates. `applyLang()` translates all
  fixed texts (text nodes, `aria-label`) – and back via the reverse table –, `t()` the texts from the
  script. Switch in the side menu with the drop-down list „Sprache“ (Language); the page changes immediately and
  stores the language on the clock (`POST /api/settings`, `lang`). A change from another device is
  picked up with the next status request.

## Wi-Fi

- Wi-Fi networks are only entered in the web interface (no credentials in the source code). At
  start-up `webNetsLoad()` loads the saved networks; **only the `wifiTask`** registers them with
  `WiFiMulti` (`s_multiCount`), newly added ones too. `WiFiMulti` is not thread-safe – an `addAP()`
  from the web server during `run()` could crash.
- `wifiTask` checks the connection every 2 s. If it is lost, `WiFiMulti::run()` scans and connects
  to the **strongest known** network. The scan blocks for a few seconds, which is why it runs in its
  own task and the OLED keeps running.
- While the web page searches for networks (“Search for networks in range”), the `wifiTask` pauses for
  up to 15 s (`s_webScanUntil`); otherwise its own scan would delete the results.
- While someone is connected to the setup network, the `wifiTask` only tries to reach a known network
  every 60 s: every attempt briefly changes the radio channel and could drop the phone from the setup network.
- New password for a saved network: `WiFiMulti` cannot change entries, so the clock restarts afterwards
  (as when deleting).

## Web interface

Reachable at `http://scope-clock-1.local` (number see OLED/log), `http://scope-clock.local` or the clock's IP address. **Several clocks:** each clock announces the service `_scopeclock._tcp` (TXT `n`, `base`, `fw`) and queries it every 30 s (`mdnsRefresh()`). The clock with the lowest number also announces `scope-clock.local` (`mdns_delegate_hostname_add`); if a request arrives via this name and several clocks are on the network, `/` shows the overview with links to all clocks (`sendClockList()`, also directly at `/uhren`). Duplicate number → the clock with the higher IP picks a new one. Without a
password. This applies whenever the clock is connected to a network, not only in the setup
network. The `WebServer` runs in the `uiTask` on core 0 (`webLoop()` every 10 ms) and does not
affect the beam output on core 1.

**Page (`webpage.h`):** one page with a **collapsible side menu** (☰ top left, stays visible while
scrolling): at the top language and appearance, below them „Uhr“ (clock), Status, „Einstellungen“ (settings)
with the sub-entries „Oszilloskop“, „Uhrzeit“, „Display“, „WLAN“ and „System“ (jump directly to that group of
the settings) and Debug. The section in the middle of the screen is highlighted in green in the menu (scroll spy, `spy()`;
for a settings group „Einstellungen“ is green as well), and a 3 px green bar at the top edge shows how far the page
is scrolled. The settings are split into five groups: **„Oszilloskop“** (Oscilloscope: profile first, dial,
test pattern in second place, dwell time, brightness, retrace speed), **„Uhrzeit“** (Time: “Set time” if shown, time format,
time zone, time server), **„Display“** (OLED brightness, seconds, rotation, pixel shift)
and **„WLAN“** (Wi-Fi: saved networks, network scan, add network, reconnect, reset Wi-Fi) and **„System“** (device name, back up/load settings).
The top section (title, preview, time, date) is centred. The title bar “ESP32 Oscilloscope Clock”
always stays at the top next to the menu button, the section headings directly below it
(`position: sticky`). Each section heading is only pinned within its section (`.grp`), so the
next one pushes the previous one out. `scroll-margin-top` makes jump targets from the menu land
below the title bar. Tapping a menu entry scrolls there smoothly and closes the menu again, as does
tapping beside it or Esc. At the very top there is a **live preview of the oscilloscope picture**
(canvas with an 8×8 grid as on the oscilloscope). In the **dark theme** this is a black screen
with glowing green lines, in the **light theme** the background is transparent with dark green
lines and a faint grid. The colours are CSS variables `--scope-*`; the canvas reads them on every
redraw, so a theme change takes effect immediately. For this the page loads the vector data once
from `/api/vectors` – the same tables the `scopeTask` draws – and positions the hands itself
according to the time (hour = `(h%12)*5 + m/12`, as in the firmware). Between status requests the
time keeps running in the browser to the second.

**Changing the dial:** swiping over the preview cycles through four dials – left for the next,
right for the previous one (pointer events, at least 40 px horizontally; vertical swiping still
scrolls the page, `touch-action: pan-y`). On a PC the arrow keys work too when the preview has
focus. A **tap** (movement under 10 px) or ⛶ opens **full screen**; a vertical swipe (touch only in full screen, mouse always) or ↑/↓ changes the clock colour (`nextTint()`) (`fullscreen()`: Fullscreen API on `#uhr`, class `fs`, canvas 1024 px, direct link `#vollbild`/`#fullscreen` (`fsFromHash()`, first tap → real full screen), in landscape a month calendar `#cal` from the clock's date (`renderCal()`, ISO week; date (measured by its ink) and calendar scaled by `fitFs()` to the visible width of the time), wake lock against the screen switching off; without the Fullscreen API only page-filling). Order when swiping and in the drop-down list:
numbers 1–12 → numbers 12 · 3 · 6 · 9 → station clock → Roman XII · III · VI · IX → Roman I–XII (style 0, 1, 4, 3, 2 – “station clock” sits in the middle):

| Style | Digits | Table |
|---|---|---|
| 0 | 1–12, 7-segment style | `DialDigits12` |
| 1 | only 12, 3, 6, 9, 7-segment style | `DialDigitsMin` |
| 2 | Roman I–XII, sans serif, 4 as IV | `DialDigitsRoman` |
| 3 | only XII, III, VI, IX | `DialDigitsRoman4` |
| 4 | station clock: no numbers, 12 hour bars (outline, radius 90–124, width 6) instead of the hour marks | `DialStation` |

The 48 minute marks (`DialData`, radius 116–124) are the same on every dial. Styles 0–3 add the
12 hour marks from `DialHours` (from radius 111, quarter hours from 108), style 4 adds the hour bars
from `DialStation` instead. All marks end on the outside at radius 124.


The preview shows the new style immediately. `POST /api/dial` sets
`g_dialStyle`. The `scopeTask` detects the change before the next frame and recomputes the round
trip. This takes a few tens of milliseconds, during which the beam stands still (short bright
dot). The choice is stored in NVS (key `dial`); `DIAL_STYLE` in `config.h` is only the start
value. All digit sets and the station-clock marks are therefore kept in RAM (approx. 1 KB in total).

Below follow three sections. Every setting and every button has a short description:
- **Status:** large time, calendar week and date, Wi-Fi, signal
  strength, network address, below it time sync (NTP) with last sync, OLED display (on with brightness, or off in orange), uptime, below it the reason for the last restart, memory (free/total, below it the minimum since restart and the
  largest free block), CPU usage of core 0 and core 1 (one row each with a short note; core 1 draws
  all the time and always shows 100 %), firmware version. Updated every 2 s. Oscilloscope
  profile and frame rate are not duplicated in the status but only shown in the settings (profile
  selection, frame rate under „Verweilzeit des Strahls“ – beam dwell time).
  Only problems are highlighted in colour: orange = warning (NTP waiting or overdue, Wi-Fi
  searching, signal below −80 dBm, setup network active, minimum below 20 KB, largest block below
  8 KB, core 0 above 85 %, restart after crash, watchdog or brown-out), red = error (no answer from
  the clock, rejected input). Normal states and confirmations use the normal text colour.
- **„Einstellungen“ (settings):** see [Settings in the web interface](#settings-in-the-web-interface).
  As long as no time server has been reached, „Uhrzeit stellen“ (set time) appears at the top
  (see [Time and NTP](#time-and-ntp)).
- **„WLAN“ (Wi-Fi, group in the settings):** saved networks (up to 10, each with “Delete”), network
  scan (strongest network first, bars and dBm, the connected network is marked; tapping a network takes over its name), form „Netz hinzufügen“ (add network; collapsed at first – open while no network is saved and when tapping a found network), „Neu verbinden“ (reconnect), „WLAN zurücksetzen“ (reset Wi-Fi: delete all networks).
- **„Protokoll“ (log):** the last `LOG_BUFFER_SIZE` bytes (8 KB, approx. 120 lines), refreshed every
  5 s while „Automatisch aktualisieren“ (auto refresh) is on („Aktualisieren“ – refresh –
  loads immediately). The field has a fixed height (max. 60 % of the screen) with its own scroll
  bar. Swiping inside the field only scrolls the log, not the page. If you are at the bottom, new
  lines follow automatically. If you are reading further up, the position is kept on refresh.
  The line count is shown below. „Herunterladen“ (download) saves the whole log (unfiltered) as a text
  file `<device-name>-log-YYYYMMDD-HHMM.txt`. „Leeren“ (clear) empties the clock's ring buffer after a confirmation
  (`POST /api/log/clear`); the first new line is “log cleared”.
- **„System“ (group in the settings):** device name (`host`, a–z, 0–9, hyphen, max. 32; applies at once
  to mDNS `http://<name>.local` – the clock is called `<name>-1`, `-2` … (first free number, stored as `mdnsn`; `mdnsTask()`) and to the router on the next connection), back up
  settings (JSON file with all settings except Wi-Fi networks) and load them (sent to
  `POST /api/settings`), „Alle Einstellungen zurücksetzen“ (reset all settings: all groups, language and
  device name to `config.h`, test pattern off; Wi-Fi networks are kept; “Undo” for 8 s).
- **Status** and **„Protokoll“** are collapsible (V arrow): status starts open, log closed (on every visit: status open, everything else closed – nothing is saved; a jump from the menu opens them).

**Usability aids of the page:**
- **Dots below the preview** show the active dial; tapping a dot or the arrows ‹ › changes it (in addition to swiping).
  No name is shown when switching.
- **Settings groups** are collapsed (V arrow) and open by tapping the heading (closed again on every visit, nothing is saved). Menu sub-entries
  open their group; when “Set time” appears, the time group opens by itself and closes again once the time server is reached again.
- **“✓ Saved”** briefly appears right at the changed setting (errors in red).
- **Preview while dragging:** the dwell time changes the preview brightness and shows the estimated frame rate (~);
  in profile ANALOG the retrace speed shows the retrace lines in the preview (fainter the faster).
- **Resetting** a group needs no confirmation; instead “Undo” is offered for 8 s (sends the previous values).
  “Reset Wi-Fi” still asks (restart, cannot be undone).
- **Signal strength** in the status with bars.
- **Appearance** in the side menu: automatic, light or dark (saved only in the browser, `data-theme`).
- **Log filter** (drop-down list): all, Wi-Fi, time, web, oscilloscope, warnings.
- **As an app:** manifest and icon allow “Add to home screen”; the page then opens without browser bar.
- **Preview:** redrawn once per second; the second hand steps from second to second like on the oscilloscope.
  Larger on tablet/PC (up to 460 or 560 px); on a phone in landscape, preview and time sit side by side.
- **Font:** Raleway Light/SemiBold with Raleway's original old-style figures, text in black.

Optimised for phones: one column, buttons at least 44 px high, input fields with 16 px text (iOS
zooms otherwise), light/dark theme following the system setting, margins for notch and home bar,
no external files – even the font comes from the clock (works in the setup network without
internet). Requests pause while the page is in the background. Text from the clock is always
inserted as text (`textContent`), never as HTML.

**Interfaces:**

| Method and path | Function |
|---|---|
| `GET /` | the page |
| `GET /manifest.json`, `/icon.svg`, `/icon.png` | app manifest and icon for the home screen |
| `GET /font.woff2`, `GET /font-600.woff2` | font of the page, Light and SemiBold (from `font.h`), cached by the browser for one year. Two static styles instead of a variable font, because some Android browsers otherwise show bold text of a variable font in the system font |
| `GET /uhren` | HTML overview of all clocks on the network (name and IP, sorted by number), same font and colours as the web interface |
| `GET /api/status` | JSON: `time`, `date`, `kw`, `ntp{synced,overdue,manual,dst,last,server}`, `wifi{configured,connected,ssid,rssi,ip,host}`, `ap{active,ssid,ip}`, `profile`, `dial`, `fps`, `beamMax` (flicker guard: longest flicker-free dwell time in ns), `heap`, `heapTotal`, `heapMin`, `heapBlock`, `cpu0`, `reset`, `uptime`, `fw`, `lang`, `h12`, `oled` (brightness in %, 0 = off), `test` (test pattern on) |
| `GET /api/log` | log as text, oldest line first |
| `POST /api/log/clear` | empty the log ring buffer (serial output unaffected) |
| `GET /api/networks` | saved networks `[{ssid, source:"web"}]`, never passwords |
| `GET /api/vectors` | vector data for the preview (the preview does not show the test pattern, only the oscilloscope does) (approx. 9 KB): `dial`, `digits` (all dials, index = style), `hr`, `min`, `sec` (60 positions each). Polylines as `[x0,y0,x1,y1,…]`, 0–255, y upwards |
| `GET /api/scan` | network scan in the background: first `{"running":true}`, then `{"networks":[{ssid,rssi,open}]}` |
| `POST /api/wifi` | save `ssid`, `pw` or change the password (SSID 1–32, password empty or 8–63 characters; password change → restart) |
| `POST /api/wifi/delete` | delete `ssid`, then restart (WiFiMulti cannot forget networks) |
| `POST /api/wifi/reset` | delete all saved networks, then restart (the setup network opens) |
| `POST /api/reconnect` | disconnect, `wifiTask` connects to the strongest network |
| `GET /api/settings` | current settings, default values (`defaults`) and time zone list |
| `POST /api/settings` | any of the fields `profile`, `dial`, `beamNs`, `handPct`, `tickPct`, `digitPct`, `jumpSpeed`, `tz`, `ntp`, `oledPct`, `oledSec`, `oledShift`, `oledFlip`, `lang` (`de`/`en`), `h12` (0/1), `host` (device name), `test` (0/1, test pattern, not saved): validate, apply immediately, save. Answer `{ok, msg, settings}` |
| `POST /api/settings/reset` | `group` = `scope` (oscilloscope), `time` or `display`: reset only this group to the values from `config.h`; without `group` everything incl. language and device name, test pattern off. Wi-Fi networks are always kept |
| `POST /api/dial` | `style` 0 = 1–12, 1 = 12/3/6/9, 2 = Roman I–XII, 3 = Roman XII/III/VI/IX, 4 = station clock (hour bars instead of numerals): change the dial (oscilloscope and preview), saved |
| `POST /api/time` | `epoch` (Unix seconds, UTC) **or** `local` (`YYYY-MM-DDTHH:MM[:SS]`, local time), optional `dst` (-1 automatic, 1 summer time, 0 winter time): set the time by hand, 2024–2099. The answer `msg` contains the time that was set; the page shows it with ✓ right below the pressed button |

Messages returned by the interfaces (`msg`) are in the selected language.

**Saved networks:** up to `WEB_MAX_NETWORKS` (10) networks in NVS (namespace `scopeclock`, keys
`netn`, `net_s0…`, `net_p0…`). They survive a firmware update.

**Setup network (captive portal):** if no network is configured or no connection has been possible
for `WEB_SETUP_AP_AFTER_S` (60 s), `webApManage()` opens the open network `WEB_SETUP_AP_SSID`
(“ScopeClock-Setup”) in AP+STA mode. A `DNSServer` answers every name with 192.168.4.1, unknown
addresses are redirected to the start page. This makes phones open the setup page automatically.
Once the connection to a known network has been stable for 30 s, the setup network closes again.
During this time the OLED shows “WiFi ScopeClock-Setup” and “http://192.168.4.1”.

**Log:** `logMsg()` replaces direct `Serial` output. Every line gets a timestamp (`hh:mm:ss` once
the time is valid – via NTP or set by hand –, before that `+<s>s` since start) and goes to the
console and into a ring buffer (`LOG_BUFFER_SIZE`, 8 KB). A spinlock protects the buffer because
both cores can write. Log lines avoid umlauts because they also go to the serial console.

**Frame rate:** `scopeTask` counts frames (`g_frameCount`), the `uiTask` calculates the frame rate
for the status display every second.

**CPU load core 0:** an idle hook (`esp_register_freertos_idle_hook_for_cpu`) adds up the time in
which the idle task of core 0 runs. If two calls follow closely (< 200 µs), the core was free in
between. Load = 100 % minus idle share, recalculated every second. Core 1 is intentionally always
100 % busy with the beam output.

**Memory and restart reason:** `ESP.getFreeHeap()`, `getHeapSize()`, `getMinFreeHeap()`,
`getMaxAllocHeap()` and `esp_reset_reason()`. The restart reason is also written to the log at
start-up.

## Settings in the web interface

The „Einstellungen“ (settings) section changes values at run time. Every change takes effect
immediately and is stored in NVS. Sliders send when released, so that flash is not written on every
movement. `config.h` only provides the start values. Each group (oscilloscope, time, display) has its own
button „Auf Standardwerte zurücksetzen“ (Reset to defaults): it deletes only the stored values of
that group; Wi-Fi networks are kept.

| Setting (German label) | NVS key | Range | Effect |
|---|---|---|---|
| Oscilloscope profile („Oszilloskop-Profil“) | `profile` | DIGITAL / ANALOG | `g_scopeProfile`, also via BOOT button |
| Dial („Zifferblatt“) | `dial` | 5 styles | `g_dialStyle`, in sync with swiping over the preview |
| Beam dwell time („Verweilzeit des Strahls“) | `beam` | 1,000–10,000 ns per step | `g_beamNs`, `scopeTask` recalculates the timing between two frames (`beamTiming()`). Flicker guard: drawing uses at most `g_beamMaxNs` (`flickerLimitNs()`, at least `FLICKER_MIN_FPS` frames/s) |
| Hour/minute hand brightness („Helligkeit Stunden-/Minutenzeiger“) | `hand` | 0–100 % (0 = off) | `g_handPct` |
| Tick mark brightness („Helligkeit Minutenstriche“) | `tick` | 0–100 % (0 = off) | `g_tickPct`: dwell time of the marks (tables `DialData`, `DialHours`, `DialStation`) in the round trip, in percent of the normal dwell time |
| Numeral brightness („Helligkeit Ziffern“) | `digit` | 0–100 % (0 = off) | `g_digitPct`: dwell time of the numerals in the round trip |
| Z blanking („Dunkeltastung (Z-Eingang)“) | `zbl`, `zhi` | on/off; high or low = dark | `g_zblank`, `g_zblankHigh`: `zblankApply()` switches GPIO `ZBLANK_PIN` (27) to output or high impedance; `beamJump()` then jumps in the dark. Only with a third wire to the Z input |
| Dwell after jumps („Verweilen nach Sprüngen“) | `jset` | 0–20000 ns | `g_jumpSettleNs`: profile DIGITAL without Z blanking only; `beamJump()` holds the beam at the jump target this long |
| Wi-Fi power saving | `wps` | `wifiPs` 0/1 | `s_wifiPs`: 0 = no modem sleep (default, `WIFI_PS_DEFAULT`), 1 = modem sleep (`WiFi.setSleep`), takes effect immediately. Only via `/api/settings` – for measuring Wi-Fi effects on the DAC voltages |
| mDNS number | `mdnsn` | – | number N of `<name>-N` (1–9), chosen automatically and stored |
| OLED registers | `opre`, `oclk`, `ovcm` | `oledPre`, `oledClk`, `oledVcomh` (decimal or 0x..) | SSD1309 pre-charge (0xD9), clock (0xD5), VCOMH (0xDB); default 0x11/0xF0/0x00 (`OLED_PRECHARGE`/`OLED_CLOCK`/`OLED_VCOMH` in `config.h`), `oledTune()`. Shorter OLED current pulses → calmer DAC voltages. Only via `/api/settings`, not in the web interface; “Reset to defaults” leaves them unchanged |
| Fixed frame rate („Feste Bildrate für Messgeräte“) | `ffps` | on/off | `g_fixedFps`: effective only in profile DIGITAL; `frameDone()` waits at the end of the frame until 1/`FIXED_FPS` (50) s has passed since the frame began; the flicker guard then works with 50 instead of 75 frames/s; the OLED is only refreshed during the frame pause (`g_pauseUntilUs`, `oledSlotFree()`) |
| Retrace speed („Rücklauf-Tempo“) | `jump` | 0 (instant jump) – 48 (× drawing speed) | `g_jumpSpeed`, only effective in profile ANALOG. With DIGITAL the slider shows a greyed-out 0 (instant jump); the ANALOG value stays saved and reappears when switching back |
| Time zone („Zeitzone“) | `tz` | rule from `ZONES[]` in `zones.h` (or `TZ_INFO`) | `configTzTime()` again |
| Real-time clock („Echtzeituhr (RTC)“) | `rtc` | on/off | `rtcApply()`: use the DS3231 on I²C GPIO21/22 (see section real-time clock) |
| Time server („Zeitserver (NTP)“) | `ntp` | host name, max. 63 characters | first server, `configTzTime()` again |
| OLED brightness („OLED-Helligkeit“) | `oledp` | 0–100 % (0 = off) | `oledApplyBrightness()`: 0 % = `setPowerSave(1)`, otherwise contrast 1–255. An old value `oled` (contrast) is converted on first start |
| Show seconds („Sekunden anzeigen“) | `osec` | on/off | OLED time HH:MM:SS or HH:MM |
| OLED pixel shift („OLED-Pixelverschiebung“) | `shift` | on/off | offset against burn-in |
| Rotate OLED by 180° („OLED um 180° drehen“) | `flip` | on/off | `u8g2.setDisplayRotation(U8G2_R2)`, for a display mounted upside down |
| Device name („Gerätename“) | `host` | a–z, 0–9, hyphen, max. 32 | `WiFi.setHostname()`, `mdnsStart()`: `<name>-1` … `-9`, the lowest number also announces `<name>.local` |
| Test pattern („Testbild“) | – | on/off | `g_testPattern`: `scopeTask` draws `TestData` instead of the clock; not saved |
| Language („Sprache“) | `lang` | Deutsch / English | `s_lang`: web interface, OLED, log |
| Time format („Zeitformat“) | `h12` | 24 hours / 12 hours (AM/PM) | `s_h12`: time on OLED and web page (log stays 24 h) |

The firmware validates every value (`handleSettingsPost()`) and reports invalid input with a
reason. `loadSettings()` reads all values in `setup()` before the tasks start.


## BOOT button: oscilloscope profile and factory reset

**Test pattern at start-up:** `g_testPattern` starts as `BOOT_TEST_S > 0`; the `uiTask` switches it off
after `BOOT_TEST_S` seconds (log “start-up test pattern finished”) unless it was switched by hand in the
web interface before.

`buttonPoll()` in the `uiTask` polls the BOOT button (GPIO0, pressed = LOW) every 10 ms. After
holding it for `BUTTON_LONG_MS` (3 s), `g_scopeProfile` is switched. It is one byte and therefore
atomic; `beamJump()` on core 1 reads it at the next jump. The profile is then stored in NVS
(`Preferences`, namespace `scopeclock`, key `profile`). Each press switches only once, even if the
button is held longer. Releasing earlier cancels. `setup()` loads the profile before the
`scopeTask` starts. If nothing is stored yet, `SCOPE_PROFILE` from `config.h` applies.

While the button is held (from 0.3 s), `oledProfileOverlay()` replaces the normal display:

```
 Oszilloskop-Profil       font 6x10
  DIGITAL > ANALOG        font 7x14 bold: current > new profile
         3                countdown 3, 2, 1 as a 7-segment digit (9×16 px, drawSegDigit)
```

A “1” consists only of the right-hand segments and is therefore moved towards the centre in the
countdown. After switching, the normal display returns immediately.

**Factory reset:** if the button is held longer, `oledFactoryOverlay()` counts down 5 … 1 from 5 s.
At `BUTTON_FACTORY_MS` (10 s) `factoryReset()` erases the whole NVS namespace `scopeclock` (all
settings and networks) as well as the credentials remembered by the Wi-Fi driver and restarts after 2 s.
Afterwards the values from `config.h` apply; without a network the clock opens the setup network.
Releasing earlier cancels (the profile has already been switched by then).

```
 Factory reset            font 7x14 bold
         5                time remaining 5 … 1, then 0 until the restart (7-segment 11×20 px)
```

## Console output (115200 baud) and log in the web interface

Both show the same lines, with a timestamp (`+<s>s` until the time is valid):

```
+0s ESP32 Oscilloscope Clock v2.0 (Idee nach Mauro Pintus 2018)
+0s CPU: 240 MHz · © Christian Holz
+0s Letzter Neustart: Einschalten
+0s [Scope] Profil: DIGITAL – BOOT-Taster 3 s halten zum Umschalten
+0s [UI] laeuft auf Core 0
+0s [Scope] laeuft auf Core 1
+0s [Scope] Rundtour: 122 Linienzuege, Spruenge gesamt 1348 DAC-Einheiten
+0s [WiFi] bekanntes Netz: "Gastzugang"
+0s [WiFi] bekanntes Netz: "Werkstatt"
+0s [Web] Webserver gestartet (Port 80)
+3s [WiFi] verbunden mit "Gastzugang", IP 192.168.1.23, RSSI -61 dBm
+3s [Web] erreichbar unter http://scope-clock-1.local und http://192.168.1.23
21:15:06 [NTP] Sync 15.11.2026 21:15:06
21:40:12 [WiFi] Verbindung verloren (Grund 200: BEACON_TIMEOUT) – versuche erneut
21:41:12 [Web] Setup-WLAN "ScopeClock-Setup" aktiv – Einrichtung unter http://192.168.4.1
22:02:30 [Web] WLAN "Werkstatt" gespeichert
22:05:10 [Zeit] von Hand gestellt (vom Handy): 15.11.2026 22:05:10
23:15:06 [NTP] Warnung: letzter Sync liegt mehr als 2 Intervalle zurueck
23:20:00 [Scope] Profil umgeschaltet: ANALOG, gespeichert
```

(Shown in German here; with the language set to English the lines read e.g. “[WiFi] connected to …”,
“[WiFi] connection lost (reason 200: BEACON_TIMEOUT) – retrying”, “[Time] set by hand …”.)
Passwords are never printed.

## OLED display

```
      22:15:06            7-segment, digits 11×20 px (drawn by the firmware); 12 h: "10:15:06 PM" without leading zero, AM/PM small (font 5x8)
 KW 46 - 15.11.2026       digits, dots, hyphens as small 7-segment digits 5×9 px (open corners), "KW" font 6x10; calendar week (KW) according to ISO 8601
WLAN Gastzugang           font 5x8, max. 25 characters (otherwise shortened with "..")
   Signal -61 dBm         font 5x8
```

In the setup network the two lower lines show “WiFi ScopeClock-Setup” and “http://192.168.4.1”.

- **7-segment digits:** the ready-made 7-segment fonts of U8g2 are too wide for `HH:MM:SS` on
  128 px. `drawSegDigit()` therefore assembles each digit from up to 7 rectangles. Which segments
  are lit is defined in `SEG_MAP`. The date line uses the same digits in small size (5×9 px,
  1 px segments): `drawSegTextCentered()` draws digits, `.` and `-` as segments and all other
  characters (“KW”, “Week”) in font 6x10. Without NTP time the line shows normal text.
- **Calendar week:** `isoWeek()` calculates it according to ISO 8601: the week starts on Monday,
  week 1 contains 4 January. Checked against `strftime("%V")` for every day from 2000 to 2040.
- **Pixel shift:** every `OLED_SHIFT_EVERY_S` seconds the whole picture moves by 0–3 px
  horizontally and 0–1 px vertically. This prevents burn-in of static content.
- **Adjusting positions:** `Y_TIME`, `Y_DATE`, `Y_SSID`, `Y_RSSI` at the beginning of
  `oledUpdate()`. U8g2 positions text at the **baseline**, not the top edge.

## Vector engine: equal brightness for all lines

How bright a trace glows on the screen depends on how long the beam dwells per distance. The
drawing routine of v1.0 (Bresenham, same time per raster point) therefore showed visible
brightness differences. v2.0 replaces it with a vector engine with constant beam speed:

| Rule | Implementation | Original v1.0 |
|---|---|---|
| Equal distances | Every line split into steps of exactly 1 DAC unit **length** (Euclidean) | Bresenham: only 0.71 points per unit at 45°, diagonal lines darker |
| Equal dwell time | Every step exactly `BEAM_NS_PER_UNIT`, using the CPU cycle counter. If a step is delayed by an interrupt, the following ones are shorter | time per point depending on the driver call |
| Corners | End point of one line = start point of the next, output only **once** | twice, bright dots at corners |
| Short lines | The rounding remainder is passed on to the next line, a polyline gets exactly its length in time | each line rounded on its own |
| Oscilloscope profile | DIGITAL: instant jumps, otherwise a sampling oscilloscope shows intermediate points; then dwell at the target (`JUMP_SETTLE_NS`, web interface 0–20 µs), optional fixed frame rate (`FIXED_FPS`, `frameDone()`). ANALOG: braked jumps (see next row). Switched at run time via BOOT button (3 s) or web interface, stored in NVS (`Preferences`, namespace `scopeclock`) | – |
| Jumps (ANALOG) | in 1-unit steps at 24× speed (`JUMP_SPEED`), braking over the last 4 units (`JUMP_LANDING`, `JUMP_RAMP`). The retrace line has approx. 1/24 of the line brightness, old amplifiers still land accurately | instant jump |
| Order | Dial and digits are sorted once at start-up into a round trip with minimal jumps (nearest neighbour + 2-opt), entered where the second hand ends | table order |
| Second hand | drawn out and back (centre ↔ tip) at half brightness each, which removes the long jump from the edge to the centre | – |
| Direction | every polyline is drawn from the nearer end | always from the start of the table |
| Blanking | optional via the oscilloscope's Z input (third wire to `ZBLANK_PIN` = GPIO27, switch on in the web interface), then there is no retrace line at all | – |
| Needle hands | hour and minute hands at `HAND_BRIGHT_PCT` (55 %), because their two closely spaced edges merge | twice as bright |
| Table bounds | always checked | reads past the end of the table if an end marker is missing |

Simulation result (trace with approx. 2.4 units beam diameter, brightness relative to the dial
ticks, several times; measured with the earlier vector data and 67 % hand brightness – not yet
repeated for the new graphics):

| | Original v1.0 | v2.0 |
|---|---|---|
| Second hand | 0.80 – 1.00 | 0.92 – 1.07 |
| Minute hand | 1.23 – 1.65 | 0.95 – 1.07 |
| Hour hand | 1.25 – 1.71 | 0.99 – 1.19 |
| Dwell time per length, second hand in all 60 positions | 0.73 – 1.00 | 0.98 – 1.00 |
| Retrace energy per frame (step equivalents, without Z blanking) | – (instant jump) | 56 (previously with simple jumps: 190) |

Where two hands lie exactly on top of each other, the spot is naturally brighter.

**Speed and old CRTs:** one frame takes approx. 1,600 step times; at 3 µs per step that is about
205 frames/s (Roman approx. 180). While writing, the beam moves at approx. 4 mV/µs, during jumps
at up to approx. 100 mV/µs, when arriving at approx. 33 mV/µs. In addition there is a full step
(3 µs) of dwell time at the start of each line in which the beam can settle. This is sufficient
for oscilloscopes from about 0.5 MHz X/Y bandwidth. For very old devices lower `JUMP_SPEED` to 12,
and if needed increase `BEAM_NS_PER_UNIT` (brighter trace, fewer frames/s).

## Oscilloscope picture: table format (`DataTable.h`)

- A point consists of 2 bytes `(x, y)`, range 0–255 = DAC value. `(0x80, 0x80)` is the centre,
  y grows upwards.
- Consecutive points are connected with lines (`beamMove()`, see vector engine).
- `0x00` separates two polylines in dial and digit tables, so `x = 0` never occurs as a
  coordinate there. `0xFF` ends a hand position.
- Hands: 60 precomputed positions each, starting at 12 o'clock, clockwise. Second hand 5 bytes per
  position (tip, centre), minute and hour hand 9 bytes (narrow needle of 4 points). The offset
  `position × length` selects the position. The hour hand advances one step every 12 minutes:
  `hpos = (h % 12) * 5 + m / 12`.
- Dial: `DialData` (48 minute marks, all dials) plus `DialHours` (hour marks, styles 0–3) or
  `DialStation` (hour bars, style 4). A bar is a closed polyline of 5 points.
- Messages while the BOOT button is held: `MsgAnalog`, `MsgDigital`, `MsgReset` and `MsgDigit0`–`MsgDigit9`
  (letters in 7-segment style). The `uiTask` sets `g_scopeMsg`/`g_scopeMsgDigit` (`scopeMsgUpdate()`), the
  `scopeTask` then draws the target profile or RESET and the countdown instead of the clock – also without an OLED.
- All tables are generated by `tools/gen_vectors.py`: dial, digits (font selectable with
  `--font segment|kante|raleway`, default 7-segment) and hands. To change shapes, edit the script
  and run `python3 tools/gen_vectors.py > ESP32_OscilloscopeClock_v2.0/DataTable.h`.
- Your own graphics can be added as another table in the same format and drawn in the `scopeTask`
  with `PlotTable(table, sizeof(table), 0x00, 0)`. For checking without an oscilloscope there is
  the `EXCEL` mode in `config.h`: it prints all points to the serial port, and the list can be
  plotted as an XY chart.

## Fine tuning

| Symptom | Adjustment (`config.h` or web interface) |
|---|---|
| Picture flickers | decrease `BEAM_NS_PER_UNIT` (e.g. 2000) or increase `FLICKER_MIN_FPS` |
| Lines too dark | increase `BEAM_NS_PER_UNIT` (e.g. 5000) or increase intensity on the oscilloscope |
| Rounded corners, blurred digits (oscilloscope too slow) | increase `BEAM_NS_PER_UNIT` |
| Small “hooks” at the start of lines | decrease `JUMP_SPEED` (e.g. 12) or `JUMP_LANDING` (e.g. 4) |
| Retrace lines visible between lines | increase `JUMP_SPEED` (32), `0` (instant jump, for fast oscilloscopes) or use Z blanking (third wire to GPIO27, Settings → Oscilloscope) |
| Hands brighter/darker than the dial | adjust `HAND_BRIGHT_PCT` |
| Time wrong by whole hours | check the time zone in the web interface or `TZ_INFO` |
| No internet, time runs from 10:08:37 (start time `FALLBACK_H:M:S`) | web interface → „Einstellungen“ → „Uhrzeit stellen“ (set time) |
| OLED picture shifted by 2 px | in the `.ino` `NONAME0` → `NONAME2` |
| OLED stays dark | check “OLED display” in the status: “Off” means brightness 0 %. If it says “On”, check the wiring (the clock cannot detect over SPI whether a display is connected): CLK GPIO18, DIN GPIO23, CS GPIO5, DC GPIO17, RST GPIO4, VCC to 3V3 (see HARDWARE.en.md) |
