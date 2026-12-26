/******************************************************************************

  ESP32 Oscilloscope Clock v2.0
  X/Y-Vektoruhr über die internen DACs, NTP-Zeit, Status-OLED

  Idee nach:   ESP32 Oscilloscope Clock von Mauro Pintus (Milano 2018)
               https://github.com/maurohh/ESP32_OscilloscopeClock
               Programm und Vektorgrafiken (DataTable.h, erzeugt mit
               tools/gen_vectors.py) sind eigenständig neu geschrieben.

  ---------------------------------------------------------------------------
  Funktionsprinzip
  ---------------------------------------------------------------------------
  Ein Oszilloskop im X/Y-Modus lenkt den Elektronenstrahl horizontal mit der
  Spannung an Kanal 1 (X) und vertikal mit der Spannung an Kanal 2 (Y) ab.
  Der ESP32 erzeugt beide Spannungen mit seinen zwei 8-Bit-DACs
  (GPIO25 = X, GPIO26 = Y, je 0…255 ≙ ca. 0…3,2 V) und "fährt" damit das
  Zifferblatt und die Zeiger Punkt für Punkt ab. Weil das Bild auf dem
  Schirm nur kurz nachleuchtet, muss es ohne Pause immer wieder neu
  gezeichnet werden (~205×/s) – sonst flimmert es oder es entstehen helle
  Punkte. Wie hell eine Linie leuchtet, hängt davon ab, wie lange der Strahl
  auf ihr verweilt; die Vektor-Engine sorgt deshalb für überall gleiche
  Strahlgeschwindigkeit.

  ---------------------------------------------------------------------------
  Aufgabenteilung auf die beiden Kerne (FreeRTOS)
  ---------------------------------------------------------------------------
    Core 1 │ scopeTask  │ zeichnet endlos Zeiger + Zifferblatt über die DACs
           │            │ (Vektor-Engine, Rundtour, s.u.)
    ───────┼────────────┼────────────────────────────────────────────────────
    Core 0 │ uiTask     │ Uhrzeit berechnen + an Core 1 übergeben (alle 10 ms),
           │            │ BOOT-Taster abfragen (10 ms), OLED (200 ms),
           │            │ Konsolen-Log (1 s)
           │            │ Webinterface + Setup-WLAN (handleClient alle 10 ms)
           │ wifiTask   │ WLAN-Verbindung aufbauen/halten (WiFiMulti)
           │ (System)   │ WLAN-Stack, SNTP (NTP-Client des ESP-IDF)

  Von Core 0 nach Core 1 gehen nur einzelne Werte, alle atomar lesbar (≤ 32 Bit):
  g_timePacked (Stunde/Minute/Sekunde, einmal pro Bild gelesen), g_scopeProfile,
  g_dialStyle, g_testPattern sowie die Einstellungen g_beamNs, g_handPct,
  g_tickPct, g_digitPct, g_jumpSpeed, g_zblank, g_zblankHigh, g_fixedFps, g_jumpSettleNs. Der Zeichenpfad
  muss nie warten; geänderte Werte übernimmt er spätestens zwischen zwei Bildern.

  ---------------------------------------------------------------------------
  Bedienung
  ---------------------------------------------------------------------------
  BOOT-Taster im Betrieb 3 s halten → Oszilloskop-Profil wechselt
  (DIGITAL ↔ ANALOG, siehe config.h: SCOPE_PROFILE). Das OLED zeigt dabei
  "DIGITAL > ANALOG" und einen Countdown 3, 2, 1; das Profil wird im Flash
  gespeichert. Weiter halten bis 10 s → Werkseinstellungen (alle Einstellungen
  und WLANs löschen, Neustart); ab 5 s zählt das OLED 5 … 1 herunter, Loslassen bricht ab.
  Das Oszilloskop zeigt währenddessen dasselbe (Ziel-Profil bzw. RESET und Countdown) –
  so sieht man den Wechsel auch ohne OLED oder bei ausgeschaltetem Display.
  Nicht beim Einschalten drücken (Download-Modus).

  Webinterface: http://scope-clock.local (oder IP-Adresse der Uhr) – Live-
  Vorschau, Status, Debug-Protokoll, WLAN-Einrichtung, Seitenmenü; für Handys
  optimiert, ohne Passwort. Wischen über die Vorschau wechselt das Zifferblatt
  (1–12 / 12-3-6-9 / Bahnhof / XII-III-VI-IX / römisch I–XII) – auch am
  Oszilloskop, wird gespeichert. Unter "Einstellungen" lassen sich alle Werte
  online ändern (sofort wirksam, gespeichert; config.h liefert nur die
  Startwerte). Ohne bekanntes WLAN öffnet die Uhr das offene Setup-WLAN
  "ScopeClock-Setup" (Einrichtung unter http://192.168.4.1).

  ---------------------------------------------------------------------------
  Dateien
  ---------------------------------------------------------------------------
    ESP32_OscilloscopeClock_v2.0.ino  Hauptdatei: Beschreibung, Includes, Typen,
                                      gemeinsamer Zustand, Protokoll
    a_bildausgabe.ino                 Kern 1: Vektor-Engine, Zifferblätter, Rundtour,
                                      Flimmerschutz, scopeTask
    b_zeit_rtc.ino                    Uhrzeit (NTP, von Hand), Echtzeituhr DS3231
    c_wlan.ino                        WLAN, mDNS, Setup-WLAN
    d_web.ino                         Webserver, JSON-Schnittstellen, Einstellungen
    e_oled.ino                        OLED, 7-Segment-Ziffern, BOOT-Taster
    f_ui_start.ino                    uiTask (Kern 0), setup(), loop()
      Die Arduino-IDE fügt alle .ino-Dateien zu einem Programm zusammen: zuerst
      diese Hauptdatei, dann die übrigen alphabetisch – daher a_ … f_.
    config.h                          Pins, Zeitzone, NTP, OLED, Strahl-
                                      geschwindigkeit, Oszilloskop-Profil
    DataTable.h                       Vektordaten: Zifferblatt, Ziffern, Zeiger, Testbild
    vectors.h                         dieselben Daten für die Vorschau der Webseite (gzip-JSON)
    webpage.h                         Webinterface (aus web/index.html, gzip)
    font.h, icon.h                    Schrift und App-Symbol des Webinterfaces
    ../HARDWARE.md                    Verdrahtung, Gehäuse, Oszilloskop-Einstellungen
    ../SOFTWARE.md                    Aufbau der Software, Tabellenformat, Tuning

  Benötigte Bibliothek (Arduino-Bibliotheksverwalter):  U8g2 by oliver
  Board-Paket: "esp32" by Espressif (3.x, getestet mit 3.3.12), Board "ESP32 Dev Module"

******************************************************************************/

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiMulti.h>        // mehrere WLANs, verbindet mit dem stärksten
#include <SPI.h>              // OLED über Hardware-SPI
#include <time.h>             // time(), localtime_r(), struct tm
#include <esp_sntp.h>         // NTP-Client des ESP-IDF (Sync-Callback, Intervall)
#include <soc/soc.h>          // SET_PERI_REG_BITS()
#include <soc/rtc_io_reg.h>   // Registeradressen der DAC-Pads
#include <soc/gpio_reg.h>     // GPIO-Setzen/Löschen für die optionale Dunkeltastung
#include <U8g2lib.h>          // OLED-Treiber
#include <Preferences.h>      // dauerhafte Einstellungen im Flash (NVS): Profil, WLANs
#include <WebServer.h>        // Webinterface (HTTP, Port 80)
#include <Wire.h>             // I²C für die optionale Echtzeituhr (DS3231)
#include <DNSServer.h>        // Setup-WLAN: alle Namen auf die Uhr umleiten (Captive Portal)
#include <ESPmDNS.h>          // Erreichbar als http://<WIFI_HOSTNAME>-<Nummer>.local
#include <mdns.h>             // ESP-IDF mDNS: zweiter Name <WIFI_HOSTNAME>.local (Übersicht aller Uhren)
#include <stdarg.h>
#include <esp_freertos_hooks.h>   // Leerlauf-Hook für die CPU-Last-Messung (Core 0)
#include <esp_timer.h>
#include <esp_system.h>           // esp_reset_reason()

#include "config.h"

//*****************************************************************************
// Datentypen
//*****************************************************************************
// Alle eigenen Typen stehen hier vor der ersten Funktion: Die Arduino-IDE
// erzeugt vor dem Kompilieren automatisch Prototypen aller Funktionen und
// setzt sie an diese Stelle – Typen, die erst weiter unten definiert sind,
// wären für diese Prototypen noch unbekannt.

// Ein Stroke ist ein zusammenhängender Linienzug in einer Tabelle aus
// DataTable.h: Punkte bei den Byte-Offsets a, a±2, …, b. Ist b < a, wird er
// rückwärts gezeichnet (Helligkeit ist richtungsunabhängig).
struct Stroke {
  const uint8_t *t;
  int16_t a, b;
};

// Ein im Webinterface eingetragenes WLAN (gespeichert im Flash/NVS).
struct StoredNet {
  char ssid[33];       // max. 32 Zeichen + Nullbyte
  char pw[65];         // max. 64 Zeichen + Nullbyte (leer = offenes Netz)
};

#include "DataTable.h"
#include "zones.h"            // Zeitzonen zur Auswahl, in allen Projekten dieselbe Datei
#include "webpage.h"          // Webinterface, gzip-komprimiert (aus web/index.html, tools/gen_webpage.py)
#include "font.h"             // Schrift des Webinterfaces (2 Schnitte WOFF2, PROGMEM, ca. 30 KB)
#include "icon.h"             // App-Symbol (SVG/PNG) und Manifest für den Startbildschirm
#include "vectors.h"          // Vorschau-Daten für das Webinterface (gzip, aus tools/gen_vectors.py --vectors)

// Nur der klassische ESP32 hat DACs an GPIO25/26 (S2 hat andere Pins und nur
// einen Kern; S3/C3/C6 haben gar keine DACs).
#if !defined(CONFIG_IDF_TARGET_ESP32)
  #error "Dieses Projekt benötigt einen klassischen ESP32 (mit DAC an GPIO25/26). Board: 'ESP32 Dev Module'."
#endif

#define FW_VERSION "2.1.0"
// Grundversion, die letzte Stelle zählt der Bau selbst hoch: tools/version.py
#ifdef BUILD_VERSION
#define VERSION_TEXT_(x) #x
#define VERSION_TEXT(x) VERSION_TEXT_(x)
#undef FW_VERSION
#define FW_VERSION VERSION_TEXT(BUILD_VERSION)
#endif

//*****************************************************************************
// Gemeinsamer Zustand zwischen den Tasks / Kernen
//*****************************************************************************

// Aktuelle Uhrzeit als ein 32-Bit-Wort:
//   Bits 23..16 = Stunde (0-23), 15..8 = Minute (0-59), 7..0 = Sekunde (0-59)
// Schreiber: uiTask (Core 0), Leser: scopeTask (Core 1).
// Ausgerichtete 32-Bit-Zugriffe sind auf dem ESP32 atomar, also kann der Leser
// nie eine "halbe" Uhrzeit sehen – ganz ohne Mutex, der Core 1 bremsen würde.
static volatile uint32_t g_timePacked = 0;

// Stunde, Minute, Sekunde in ein 32-Bit-Wort packen (h<<16 | m<<8 | s)
static inline uint32_t packTime(int h, int m, int s) {
  return ((uint32_t)h << 16) | ((uint32_t)m << 8) | (uint32_t)s;
}

// Oszilloskop-Profil: 0 = analoges Röhren-Oszilloskop, 1 = digitales Oszilloskop.
// Startwert aus dem Flash (NVS), im Betrieb per BOOT-Taster umschaltbar.
// Schreiber: uiTask (Core 0), Leser: beamJump (Core 1). 1 Byte = atomar.
static volatile uint8_t g_scopeProfile = SCOPE_PROFILE;

// Zifferblatt: 0 = Ziffern 1–12, 1 = nur 12/3/6/9, 2 = römisch I–XII,
// 3 = nur XII/III/VI/IX, 4 = Bahnhof (siehe dialDigits). Startwert aus dem
// Flash (NVS), im Betrieb über das Webinterface umschaltbar (Wischen über die
// Vorschau). Schreiber: uiTask, Leser: scopeTask (baut dann die Rundtour neu).
static volatile uint8_t g_dialStyle = DIAL_STYLE;
static volatile bool    g_dialQuiet = false;
// Wächter der Bildausgabe: überlebt einen Software-Neustart (RTC-Speicher, nicht initialisiert)
static const uint32_t STALL_MAGIC = 0x5C0FE11u;
RTC_NOINIT_ATTR static uint32_t s_stallMagic;   // nächster Zifferblattwechsel kommt vom automatischen Wechsel: ohne Protokollzeilen

// Weitere Laufzeit-Einstellungen für die Strahlausgabe (Webinterface →
// "Einstellungen", gespeichert im Flash; config.h liefert nur die Startwerte).
// Schreiber: uiTask, Leser: scopeTask – je ≤ 16 Bit, atomar.
static volatile uint16_t g_beamNs    = BEAM_NS_PER_UNIT;   // Strahlgeschwindigkeit (ns pro Schritt)
static volatile uint8_t  g_handPct   = HAND_BRIGHT_PCT;    // Helligkeit Stunden-/Minutenzeiger (%)
static volatile uint8_t  g_tickPct   = TICK_BRIGHT_PCT;    // Helligkeit Minutenstriche (%)
static volatile uint8_t  g_digitPct  = DIGIT_BRIGHT_PCT;   // Helligkeit Ziffern (%)
static volatile uint8_t  g_jumpSpeed = JUMP_SPEED;         // Rücklauf-Tempo (Profil ANALOG), 0 = hart
static bool              s_wifiPs    = WIFI_PS_DEFAULT;    // WLAN-Modem-Sleep an (nur über /api/settings)
static volatile bool     g_fixedFps  = FIXED_FPS_ENABLE;   // feste Bildrate für Messgeräte (nur Profil DIGITAL)
static volatile uint16_t g_jumpSettleNs = JUMP_SETTLE_NS; // Verweilen am Sprungziel in ns (nur Profil DIGITAL)
static volatile bool     g_zblank    = ZBLANK_ENABLE;      // Dunkeltastung über den Z-Eingang an (GPIO ZBLANK_PIN)
static volatile bool     g_zblankHigh = ZBLANK_ACTIVE_HIGH; // true = High-Pegel macht dunkel, false = Low-Pegel
// Bildverschiebung gegen Einbrennen: Versatz des ganzen Bildes in DAC-Stufen.
// Schreiber: uiTask (alle SCOPE_SHIFT_EVERY_S s), Leser: scopeTask einmal pro Bild.
static volatile int8_t   g_shiftX = 0, g_shiftY = 0;
static bool              s_scopeShift = SCOPE_SHIFT;          // Einstellung (nur Core 0)
static uint8_t           s_dialAutoMin = DIAL_AUTO_MIN;       // Zifferblatt-Wechsel alle n min, 0 = aus (nur Core 0)

// Einstellungen, die nur Core 0 nutzt (Zeit, OLED)
static char    s_tz[48]        = TZ_INFO;                  // POSIX-Zeitzone
static char    s_ntpServer[64] = NTP_SERVER_1;             // erster NTP-Server (muss dauerhaft gültig bleiben)
static uint8_t s_oledPct       = OLED_BRIGHT_PCT;          // OLED-Helligkeit 0–100 % (0 = aus)
static uint8_t s_oledPre = OLED_PRECHARGE, s_oledClk = OLED_CLOCK, s_oledVcomh = OLED_VCOMH;   // SSD1309-Register (config.h, gespeichert)
static bool    s_oledSec       = OLED_SECONDS;             // Uhrzeit mit Sekunden
static char    s_host[33]      = WIFI_HOSTNAME;            // Gerätename (Router, http://<name>.local)
// Meldung am Oszilloskop, solange der BOOT-Taster gehalten wird (wie am OLED – auch ohne OLED):
// 0 = keine, 1 = Wechsel zu ANALOG, 2 = Wechsel zu DIGITAL, 3 = Werkseinstellungen; dazu der Countdown
static volatile uint8_t g_scopeMsg = 0, g_scopeMsgDigit = 0;
static volatile bool g_testPattern = BOOT_TEST_S > 0;    // Testbild statt Uhr (nicht gespeichert); beim Start BOOT_TEST_S Sekunden an
static bool s_bootTest = BOOT_TEST_S > 0;                 // Start-Testbild läuft noch (endet automatisch)
static bool    s_oledShift     = OLED_SHIFT_EVERY_S > 0;
static bool    s_oledFlip      = OLED_FLIP;                // Anzeige um 180° gedreht
static bool    s_h12           = CLOCK_12H;                // Uhrzeit im 12-Stunden-Format (AM/PM)
static uint8_t s_lang          = UI_LANG;                  // Sprache: 0 = Deutsch, 1 = English

// Text in der eingestellten Sprache (Webinterface-Meldungen, OLED, Protokoll)
static inline const char *tr(const char *de, const char *en) { return s_lang ? en : de; }

// NTP-Status. Schreiber: SNTP-Callback (läuft im lwIP-Task auf Core 0),
// Leser: uiTask. time_t ist auf aktuellen ESP32-Cores 64 Bit breit und damit
// NICHT atomar – daher der Spinlock für den Zeitstempel.
static volatile bool g_ntpSynced     = false;  // true nach dem ersten erfolgreichen Sync
static volatile bool g_timeManual    = false;  // true, wenn die Zeit im Webinterface gestellt wurde
static volatile bool g_timeRtc       = false;  // true, wenn die Zeit beim Start aus der Echtzeituhr (RTC) kam
static int8_t        s_dstForced     = -1;     // von Hand gewählt: -1 = automatisch, 0 = Winterzeit, 1 = Sommerzeit
static time_t        g_lastSyncEpoch = 0;      // Unix-Zeit der letzten Synchronisierung

// Gültige Uhrzeit mit Datum: per NTP, von Hand gestellt (ohne Internet) oder aus der RTC.
static inline bool timeValid() { return g_ntpSynced || g_timeManual || g_timeRtc; }
static portMUX_TYPE  g_syncMux       = portMUX_INITIALIZER_UNLOCKED;

// Zeitpunkt der letzten NTP-Synchronisierung lesen (unter Spinlock, da 64 Bit)
static time_t lastSyncEpoch()
{
  portENTER_CRITICAL(&g_syncMux);
  const time_t e = g_lastSyncEpoch;
  portEXIT_CRITICAL(&g_syncMux);
  return e;
}

// Bildzähler: scopeTask erhöht ihn pro Bild (32 Bit, atomar), der uiTask
// berechnet daraus die Bildrate für das Webinterface.
static volatile uint32_t g_frameCount = 0;
static volatile uint32_t g_pauseUntilUs = 0; // feste Bildrate: Ende der laufenden Bildpause (micros(), 0 = keine Pause) – OLED nur dann auffrischen
static volatile uint32_t g_drawUs = 0;      // Zeichendauer des letzten Bildes ohne Wartezeit (µs), für die Schätzung im Webinterface

//*****************************************************************************
// Log: serielle Konsole + Ringpuffer für das Webinterface
//*****************************************************************************
// logMsg() schreibt eine Zeile mit Zeitstempel auf die Konsole und in einen
// Ringpuffer (LOG_BUFFER_SIZE Byte, die ältesten Zeilen werden überschrieben).
// Das Webinterface zeigt den Puffer unter /api/log an.
// Zeitstempel: hh:mm:ss nach dem ersten NTP-Sync, davor "+<Sekunden seit Start>s".
// Aufrufbar von beiden Kernen; der Spinlock schützt nur das kurze Kopieren.
static char         s_logBuf[LOG_BUFFER_SIZE];
static size_t       s_logHead    = 0;       // nächste Schreibposition
static bool         s_logWrapped = false;   // Puffer schon einmal voll gelaufen
static portMUX_TYPE s_logMux     = portMUX_INITIALIZER_UNLOCKED;

static void logMsg(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void logMsg(const char *fmt, ...)
{
  char line[192];
  int n;
  if (timeValid()) {
    const time_t now = time(nullptr);
    struct tm t;
    localtime_r(&now, &t);
    n = snprintf(line, sizeof(line), "%02d:%02d:%02d ", t.tm_hour, t.tm_min, t.tm_sec);
  } else {
    n = snprintf(line, sizeof(line), "+%lus ", (unsigned long)(millis() / 1000UL));
  }
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(line + n, sizeof(line) - n, fmt, ap);
  va_end(ap);
  size_t len = strlen(line);
  if (len == 0 || line[len - 1] != '\n') {             // jede Meldung endet mit Zeilenumbruch
    if (len < sizeof(line) - 1) { line[len++] = '\n'; line[len] = 0; }
    else line[len - 1] = '\n';
  }
  Serial.print(line);

  portENTER_CRITICAL(&s_logMux);
  for (size_t i = 0; i < len; i++) {
    s_logBuf[s_logHead] = line[i];
    if (++s_logHead >= sizeof(s_logBuf)) { s_logHead = 0; s_logWrapped = true; }
  }
  portEXIT_CRITICAL(&s_logMux);
}

// Leert den Ringpuffer (POST /api/log/clear). Die serielle Ausgabe bleibt davon unberührt.
static void logClear()
{
  portENTER_CRITICAL(&s_logMux);
  s_logHead = 0; s_logWrapped = false;
  memset(s_logBuf, 0, sizeof(s_logBuf));
  portEXIT_CRITICAL(&s_logMux);
}

// Momentaufnahme des Logs in zeitlicher Reihenfolge (älteste Zeile zuerst), als zwei
// Teilstücke im statischen Puffer – ohne String und ohne zusätzlichen Heap.
// Nach einem Überlauf wird die angeschnittene erste Zeile weggelassen.
static void logSnapshot(const char *&a, size_t &alen, const char *&b, size_t &blen)
{
  static char copy[LOG_BUFFER_SIZE];
  size_t head; bool wrapped;
  portENTER_CRITICAL(&s_logMux);
  memcpy(copy, s_logBuf, sizeof(copy));
  head = s_logHead; wrapped = s_logWrapped;
  portEXIT_CRITICAL(&s_logMux);
  a = copy; alen = 0;
  if (wrapped) {
    size_t start = head;
    while (start < sizeof(copy) && copy[start] != '\n') start++;   // angeschnittene Zeile überspringen
    if (start + 1 < sizeof(copy)) { a = copy + start + 1; alen = sizeof(copy) - start - 1; }
  }
  b = copy; blen = head;
}

static TaskHandle_t scopeTaskHandle = nullptr;
static TaskHandle_t uiTaskHandle    = nullptr;
static TaskHandle_t wifiTaskHandle  = nullptr;
static WiFiMulti    wifiMulti;
