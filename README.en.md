# Oscilloscope Clock

🇩🇪 [Deutsch](README.md) · 🇬🇧 **English**

A vector clock for an oscilloscope in X/Y mode, based on an idea by Mauro Pintus (see [Origin](#origin-and-licenses)).
Adapted for an ESP32-WROOM-32U DevKitC V4 with external antenna, BNC outputs, ABS enclosure and an
optional 2.42" OLED.

<p align="center"><img src="docs/images/oszilloskop_uhr.png" alt="The clock on the oscilloscope" width="380"></p>

**[Project page with browser installation](https://h0lzh0lz.github.io/esp32-oszi-clock/?lang=en)** · **[Demo](https://h0lzh0lz.github.io/esp32-oszi-clock/demo/?lang=en)**

> **Status:** tested on real hardware.

## Documents

- **[Install firmware](https://h0lzh0lz.github.io/esp32-oszi-clock/#kap6)** – write it to the ESP32 straight from the browser (Chrome/Edge on a PC), no Arduino software needed · [Sketch as ZIP](docs/firmware/ESP32_OscilloscopeClock_v2.0.zip) for the Arduino Cloud Editor
- **[Documentation (PDF)](docs/ESP32_Oscilloscope_Clock_Documentation.pdf)** – assembly guide, 1:1 drilling template, operation · [German](docs/ESP32_Oscilloscope_Clock_Dokumentation.pdf)
- **[Hardware](HARDWARE.en.md)** – parts list with links, wiring, enclosure
- **[Software](SOFTWARE.en.md)** – firmware design
- **[Original](https://github.com/maurohh/ESP32_OscilloscopeClock)** – ESP32 Oscilloscope Clock by Mauro Pintus

Web interface, OLED and log can be switched between German and English („Sprache“ / “Language”).
This documentation quotes the German labels and adds the English label in parentheses, e.g.
„Einstellungen“ (Settings).

## Features

- **Core 1** does nothing but generate the X/Y signals (GPIO25/26) – no pauses, no locks.
- **Core 0** handles Wi-Fi, NTP and the OLED. Wi-Fi and the display bus are initialised there so
  that their interrupts never disturb the drawing path.
- NTP via the ESP32's built-in SNTP client (no `NTPtimeESP` library). 35 time zones to choose from (or that of the browser) with automatic
  daylight saving time, re-sync every hour.
- New drawing engine with constant beam speed: all lines and hands are equally bright, including
  diagonals. The speed is chosen for older CRT oscilloscopes (approx. 205 frames/s, adjustable). A flicker guard keeps
  the frame rate above 75 frames/s even with long dwell times.
- Hardly visible retrace lines: optimised drawing order, fast braked jumps, second hand drawn out
  and back.
- Optional OLED (fitted in the prototype; the clock also runs without it) as a pure text display: time (24 h) in 7-segment style, calendar week and date with small 7-segment digits, network name
  and signal strength (dBm), all centred, with pixel shifting against burn-in.
- Every NTP sync is reported with date and time on the serial console (115200 baud), as is a
  warning if syncs stop.
- Works without internet too: the time can be set by hand in the web interface (or taken over
  from the phone with one tap), optionally with summer or winter time fixed. Without any time source
  the clock counts from a fixed start time.
- **Optional [DS3231 real-time clock](https://www.amazon.de/dp/B01H5NAFUY)** (I²C, GPIO21/22): keeps date and time with its coin cell even after a
  power failure without internet. Switch on in the web interface, off by default.
- Several Wi-Fi networks: the clock automatically connects to the strongest known network.
- **Image shift against burn-in:** every minute the oscilloscope picture moves on by up to 2 steps so that the phosphor
  of a CRT does not wear at the same spots (on by default).
- **Change dial automatically:** the next dial every minute, every 5/15 minutes or every hour; continues after
  power-on (off by default).
- **12- or 24-hour format** for OLED and web interface (12 h with AM/PM), switchable in the web interface.
- **German or English** for the web interface, OLED display and log, switchable in the web
  interface (side menu) and saved. Start value `UI_LANG` in `config.h`.
- **Web interface** at `http://scope-clock.local`, optimised for phones, no password, also as an app on the
  home screen. Light/dark/automatic appearance, clock colour in shades of green or grey, log with filter, reset with “Undo”.
  At the top it shows a live preview of the oscilloscope picture (transparent background in the
  light theme), below that the status (time sync, Wi-Fi, signal strength, profile, frame rate,
  uptime, memory, CPU load, reason for the last restart) and the log („Protokoll“). It is also used
  to add Wi-Fi networks. A collapsible side menu (☰) jumps to the sections and highlights the current one in green; a thin bar at the top shows the scroll position. **Swiping left or right
  over the preview changes the dial**: 1–12, only 12/3/6/9, station clock (hour bars instead of numbers), only Roman XII/III/VI/IX or Roman I–XII. This
  also applies to the oscilloscope and is saved. Under „Einstellungen“ (settings) you can change
  the oscilloscope profile, dial, beam dwell time, brightness of hands, tick marks and numerals, retrace speed, time zone, time
  server (NTP) and OLED (brightness 0–100 %, seconds, pixel shift, 180° rotation) online. In addition there is a **test pattern** for adjusting the oscilloscope, the **device name** and **back up/load settings** (as a file). Changes apply immediately
  and are saved. The web interface is always reachable as soon as the clock is on Wi-Fi. Without
  a known network the clock opens the setup network **“ScopeClock-Setup”**, and the phone shows
  the setup page automatically.
- One firmware for all oscilloscopes: the profile DIGITAL (default) or ANALOG is switched at run
  time with the BOOT button and saved. To be tested with Tektronix TDS3012, HP 54200A and Digilent
  Analog Discovery 2.
- **New: display clock for the LILYGO T-Display-S3** ([`ESP32S3_TDisplayClock/`](ESP32S3_TDisplayClock/)): the same clock without an
  oscilloscope on the 1.9″ display of the ESP32-S3 – three views (landscape, landscape with month calendar, portrait) and five
  glow colours, switched with the two buttons, installed in the browser (documentation section 6.5). With a settings page in the browser ([demo](https://h0lzh0lz.github.io/esp32-oszi-clock/display/?lang=en)).

## Pictures

The oscilloscope and OLED pictures were generated on a PC from the real firmware data, the web interface
pictures are screenshots of the page. Photos of the finished device will follow.

**The five dials and the test pattern** – switch by swiping over the preview in the web interface; tapping shows the clock full screen

<img src="docs/images/oszilloskop_zifferblaetter_en.png" alt="Dials" width="100%">

**Web interface on a phone** – start view light and dark, side menu

<img src="docs/images/web_uebersicht_en.png" alt="Web interface on a phone" width="100%">

**Wiring** – all wires go into the screw terminals of the breakout board, the real-time clock is optional

<img src="docs/images/verdrahtung_en.svg" alt="Wiring" width="100%">

**Division of the firmware between the two cores**

<img src="docs/images/software_en.svg" alt="Software" width="560">

## Installation

**Quick start for the display clock (T-Display-S3):** two pages for printing, [English](docs/Quick-start.pdf) and [German](docs/Schnellstart.pdf)

The easiest way needs no Arduino software: [Install firmware](https://h0lzh0lz.github.io/esp32-oszi-clock/#kap6) writes the ready-made firmware straight from the browser to the ESP32 (Chrome/Edge on a PC). The Arduino IDE is only needed if you want to change the firmware yourself:

1. Boards manager: install **esp32 by Espressif** (2.0.x or 3.x), board **ESP32 Dev Module**.
   Under **Tools → Partition Scheme** choose one of the two variants:

   | Variant | Partition Scheme | Program memory |
   |---|---|---|
   | **A – Huge APP** (recommended) | “Huge APP (3MB No OTA/1MB SPIFFS)” | 39 %, about 1.9 MB spare |
   | **B – Standard** | “Default 4MB with spiffs (1.2MB APP/1.5MB SPIFFS)” (the default) | 95 %, only about 64 KB spare |

   Both work the same; the clock uses neither OTA updates nor SPIFFS. Saved networks and settings are
   kept when switching. If the IDE reports “Sketch too big”, switch to variant A.
2. Library manager: install **U8g2** (by oliver).
3. Open `ESP32_OscilloscopeClock_v2.0.ino` and upload. Set the serial monitor to 115200 baud.
4. Enter your Wi-Fi: select the network **“ScopeClock-Setup”** on your phone. The setup page opens
   automatically, otherwise open `http://192.168.4.1`. Enter your network under „Einstellungen“ → „WLAN“ (Settings → Wi-Fi)
   (up to 10 networks). Credentials are never stored in the source code.
   The clock automatically connects to the strongest known network in range.
5. Switch the oscilloscope to X/Y mode, 0.5 V/div, DC coupling. On digital oscilloscopes set the
   time base to approx. 1 ms/div and the trigger to Auto (details in HARDWARE.en.md).
6. **Oscilloscope profile via BOOT button:** the default profile is DIGITAL (digital
   oscilloscopes). For an analogue CRT oscilloscope hold the BOOT button for 3 s while running; the
   OLED shows “DIGITAL > ANALOG” with a countdown 3, 2, 1, the oscilloscope the target profile and the countdown
   (also without an OLED). The setting is saved, no new upload is
   needed. (Do not press the button while powering up, otherwise the ESP32 starts in download mode.)

With PlatformIO: `pio run -t upload` (variant A, Huge APP) or `pio run -e standard -t upload` (variant B). Display clock for the T-Display-S3: `pio run -d ESP32S3_TDisplayClock -t upload`.

The start values of all settings (time zone, pins, dial, beam dwell time, oscilloscope profile)
are in `ESP32_OscilloscopeClock_v2.0/config.h`. At run time it is easier to change them in the web
interface.

## Operation

| Task | How |
|---|---|
| Open the web interface | `http://scope-clock.local` or the IP address from the OLED/log; without a known network via the setup network “ScopeClock-Setup” (`http://192.168.4.1`) |
| Change the dial | short press of the BOOT button (under 1 s), swipe left/right over the preview (on a PC: arrow keys), or „Einstellungen“ → „Zifferblatt“ (dial) |
| Oscilloscope profile DIGITAL/ANALOG | hold the BOOT button for 3 s, or „Einstellungen“ → „Oszilloskop-Profil“ |
| DS3231 real-time clock (optional) | „Einstellungen“ → „Uhrzeit“ → „Echtzeituhr (RTC)“ (real-time clock) |
| Factory reset (erase all settings and networks) | hold the BOOT button for 10 s – from 5 s the OLED counts down 5 … 1, releasing cancels |
| Z blanking via the Z input (optional, third wire to GPIO27) | „Einstellungen“ → „Oszilloskop“ → „Dunkeltastung (Z-Eingang)“ (Z blanking) |
| Set the time without internet | „Einstellungen“ → „Uhrzeit stellen“ (Set time; only shown while no time server has been reached); summer/winter time automatic or fixed |
| 12/24-hour format | „Einstellungen“ → „Zeitformat“ (Time format) |
| Language German/English | side menu (☰) → „Sprache“ (Language, drop-down list) |
| Add/delete Wi-Fi networks | „Einstellungen“ → „WLAN“ (Settings → Wi-Fi, also directly via the side menu) |
| Adjust the oscilloscope | „Einstellungen“ → „Oszilloskop“ → „Testbild“ (test pattern: frame, circle, centre cross; not saved). After power-on it appears automatically for 10 s |
| Device name, backup, reset everything | „Einstellungen“ → „System“ |
| Clear the log | „Protokoll“ section → „Leeren“ (Clear) |
| Troubleshooting | „Protokoll“ (log) section of the web interface, or the serial monitor (115200 baud) |

## Status and tests

**Real build** with Arduino CLI 1.6.0, board “ESP32 Dev Module”, default partition scheme
(1.25 MB program), all warnings enabled. It builds without errors and without warnings:

| Board package | Program memory | Global variables (RAM) |
|---|---|---|
| esp32 3.3.12 | 1,269,282 bytes (96 %) | 76,348 bytes (23 %) |
| esp32 2.0.17 | 866,053 bytes (66 %) | 61,048 bytes (18 %) – state before the menu and dial switching |

The configuration variants (profile ANALOG/DIGITAL, Z blanking, dial 0/1/2, `USE_FAST_DAC 0`,
EXCEL mode) were also built without warnings before the web interface was added. With the
recommended partition scheme **Huge APP** the same firmware uses 1,269,282 of 3,145,728
bytes (**40 %**), with “Minimal SPIFFS” 62 %.

Also simulated on a PC: beam path (brightness, retrace lines, frame rate), OLED content, BOOT
button, calendar week, memory accesses (AddressSanitizer). The web page was tested in Chromium at
iPhone screen size against mocked clock interfaces: no JavaScript errors, no horizontal
scrolling, light and dark theme.
**Tested on real hardware, the clock works.** Typical adjustments for the first start-up are described in
[HARDWARE.en.md](HARDWARE.en.md) and [SOFTWARE.en.md](SOFTWARE.en.md).

### Version

The first digit shows the status: `0` not yet tested on the board, `1` tested, `2` tested and based on someone else’s project. The middle one counts larger changes, the last one smaller ones. It counts by itself: every commit that changes code or web pages raises it by one, pure text and documentation changes do not. For a larger change, set the base version `FW_VERSION` in `ESP32_OscilloscopeClock_v2.0/ESP32_OscilloscopeClock_v2.0.ino` by hand, for example to `1.3.0`. `python3 tools/version.py` shows the current number. On the device it is listed under “Status” on the settings page and on the small display after power-on.

## Origin and licenses

The idea comes from the **ESP32 Oscilloscope Clock by Mauro Pintus** (Milan 2018):
https://github.com/maurohh/ESP32_OscilloscopeClock – many thanks!

This version is an independent rewrite: firmware, web interface and all vector graphics (dial,
digits, hands – generated with `tools/gen_vectors.py`). No files of the original are included
any more.

The web interface font is a reduced version of **Raleway** (Copyright 2010 The Raleway Project
Authors, SIL Open Font License 1.1 – licence text in [fonts/OFL.txt](fonts/OFL.txt)). Because the
OFL requires a different name for modified versions, it is called “ScopeClock Sans” here.

MIT License, © 2026 Christian Holz – see [LICENSE](LICENSE) (English text with a German translation). Use, modification and redistribution are
allowed as long as the copyright notice is kept. The font (fonts/) and ESP Web Tools (docs/ewt/) have their
own licenses (SIL OFL 1.1 and Apache 2.0).
