// =============================================================================
// ESP32S3 T-Display Clock – Startwerte und Pins (LILYGO T-Display-S3, 1,9" ST7789, 170 × 320)
// Ansicht, Farbe, Zifferblatt, Drehung, Helligkeit, Sprache und Zeitzone stellt man an der Uhr oder auf ihrer
// Einstellungsseite um, sie liegen im Flash (NVS); die Werte hier gelten nur für den ersten Start.
// =============================================================================
#pragma once

#define FW_VERSION "1.1.0"
// Grundversion, die letzte Stelle zählt der Bau selbst hoch: tools/version.py
#ifdef BUILD_VERSION
#define VERSION_TEXT_(x) #x
#define VERSION_TEXT(x) VERSION_TEXT_(x)
#undef FW_VERSION
#define FW_VERSION VERSION_TEXT(BUILD_VERSION)
#endif

// ---- Uhrzeit -----------------------------------------------------------------
#define START_ZONE   0                              // Zeitzone, Nummer in zones.h (0 = Mitteleuropa), auf der Seite einstellbar
#define NTP_SERVER_1 "de.pool.ntp.org"
#define NTP_SERVER_2 "pool.ntp.org"
#define NTP_SERVER_3 "time.nist.gov"
#define UI_LANG      0                              // 0 = Deutsch, 1 = Englisch

// ---- Startwerte der Anzeige ----------------------------------------------------
#define START_LAYOUT 0      // 0 = quer, 1 = quer mit Monatskalender, 2 = hoch
#define START_TINT   0      // 0 = Grün, 1 = Smaragd, 2 = Mint, 3 = Grau, 4 = Neon
#define START_DIAL   0      // 0 = 1–12, 1 = 12/3/6/9, 2 = römisch, 3 = römisch XII/III/VI/IX, 4 = Bahnhof
#define BACKLIGHT    180    // Hintergrundbeleuchtung 0–255

// ---- Taster (beide low-aktiv) -------------------------------------------------------
#define KEY_VIEW_PIN   14   // rechter Taster (KEY): kurz = nächste Ansicht, lang = nächstes Zifferblatt
#define KEY_COLOR_PIN   0   // linker Taster (BOOT): kurz = nächste Farbe, lang = Bild um 180° drehen
#define KEY_LONG_MS   800   // ab dieser Haltedauer gilt ein Druck als lang
#define KEY_RESET_MS 5000   // beide Taster so lange halten: gespeichertes WLAN löschen, Neustart

// ---- Display (8-Bit-Parallelbus) ----------------------------------------------
#define LCD_POWER_ON 15     // muss high sein, sonst bleibt das Display im Akkubetrieb dunkel
#define LCD_BL       38
#define LCD_RST       5
#define LCD_CS        6
#define LCD_DC        7
#define LCD_WR        8
#define LCD_RD        9
#define LCD_D0       39
#define LCD_D1       40
#define LCD_D2       41
#define LCD_D3       42
#define LCD_D4       45
#define LCD_D5       46
#define LCD_D6       47
#define LCD_D7       48
#define ROT_PORTRAIT  0     // Drehung für das Hochformat (USB unten), 0–3
#define ROT_LANDSCAPE 1     // Drehung für das Querformat, 0–3

// ---- WLAN ------------------------------------------------------------------------
#define SETUP_AP_SSID "ScopeClock-S3-Setup"    // Setup-WLAN, wenn kein bekanntes Netz erreichbar ist (Passwort auf der Seite einstellbar)
#define WIFI_HOSTNAME "scope-clock-s3"         // Name im Netz, auf der Seite änderbar: http://scope-clock-s3.local
