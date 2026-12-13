// =============================================================================
// ESP32S3 T-Display Clock v1.0 – die Uhr der ESP32 Oscilloscope Clock als
// Display-Uhr für das LILYGO T-Display-S3 (ESP32-S3, 1,9" IPS, ST7789, 170 × 320)
//
// Drei Ansichten wie das Vollbild des Webinterfaces:
//   0 = quer: Zifferblatt, Uhrzeit, Kalenderwoche und Datum
//   1 = quer mit Monatskalender
//   2 = hoch: Zifferblatt oben, Uhrzeit und Datum darunter (USB unten)
// Zifferblätter, Ziffern und Zeiger sind dieselben Vektordaten wie am Oszilloskop
// (DataTable.h), die Leuchtfarben dieselben wie im Webinterface.
//
// Taster:  rechts (KEY, GPIO14):  kurz = nächste Ansicht,  lang = nächstes Zifferblatt
//          links  (BOOT, GPIO0):  kurz = nächste Farbe,    lang = Bild um 180° drehen
//          beide 5 s halten:      gespeichertes WLAN löschen und neu starten
// WLAN: Beim ersten Start (oder wenn das Netz 20 s nicht erreichbar ist) öffnet die Uhr das
// Setup-WLAN „ScopeClock-S3-Setup“; dort unter http://192.168.4.1 Netz und Passwort eintragen.
//
// Board: „LilyGo T-Display-S3“ (esp32 by Espressif 3.x), Bibliothek: LovyanGFX
// (c) 2026 Christian Holz – MIT-Lizenz, Idee: ESP32 Oscilloscope Clock von Mauro Pintus (2018)
// =============================================================================
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <time.h>
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "config.h"
#include "render.h"
#include "keys.h"

// ---- Display: ST7789 an 8-Bit-Parallelbus --------------------------------------------
class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7789  _panel;
  lgfx::Bus_Parallel8 _bus;
  lgfx::Light_PWM     _light;
public:
  LGFX()
  {
    { auto c = _bus.config();
      c.freq_write = 20000000;
      c.pin_wr = LCD_WR; c.pin_rd = LCD_RD; c.pin_rs = LCD_DC;
      c.pin_d0 = LCD_D0; c.pin_d1 = LCD_D1; c.pin_d2 = LCD_D2; c.pin_d3 = LCD_D3;
      c.pin_d4 = LCD_D4; c.pin_d5 = LCD_D5; c.pin_d6 = LCD_D6; c.pin_d7 = LCD_D7;
      _bus.config(c); _panel.setBus(&_bus); }
    { auto c = _panel.config();
      c.pin_cs = LCD_CS; c.pin_rst = LCD_RST; c.pin_busy = -1;
      c.memory_width = 240; c.memory_height = 320;      // Controller-Speicher 240 × 320, sichtbar 170 × 320
      c.panel_width = 170;  c.panel_height = 320;
      c.offset_x = 35; c.offset_y = 0; c.offset_rotation = 0;
      c.readable = false; c.invert = true; c.rgb_order = false; c.dlen_16bit = false; c.bus_shared = false;
      _panel.config(c); }
    { auto c = _light.config();
      c.pin_bl = LCD_BL; c.invert = false; c.freq = 12000; c.pwm_channel = 0;
      _light.config(c); _panel.setLight(&_light); }
    setPanel(&_panel);
  }
};
static LGFX lcd;

// ---- Zustand ---------------------------------------------------------------------------
static Preferences prefs;
static s3::View view{START_LAYOUT, START_DIAL, START_TINT, UI_LANG};
static bool flip = false;               // Bild um 180° gedreht
static char ssid[33] = "", pass[65] = "";
static bool portal = false, everConnected = false;
static uint32_t wifiStart = 0;
static WebServer server(80);
static DNSServer dns;
static char note[48] = "";              // kurzer Hinweis nach einem Tastendruck
static uint32_t noteUntil = 0;
static bool dirty = true;

static const char *tr(const char *de, const char *en) { return view.lang ? en : de; }

static void saveView()
{
  prefs.putUChar("lay", view.layout); prefs.putUChar("tint", view.tint);
  prefs.putUChar("dial", view.dial);  prefs.putBool("flip", flip);
}

static void showNote(const char *fmt, const char *arg)
{
  snprintf(note, sizeof note, fmt, arg);
  noteUntil = millis() + 1600;
  dirty = true;
}

// ---- Anzeige senden: Helligkeit → Farbe (LUT) Zeile für Zeile ----------------------------
static void present()
{
  static int lastRot = -1;
  const int rot = ((view.layout == 2 ? ROT_PORTRAIT : ROT_LANDSCAPE) + (flip ? 2 : 0)) & 3;
  if (rot != lastRot) { lcd.setRotation(rot); lastRot = rot; }
  static uint16_t row[320];
  lcd.startWrite();
  lcd.setAddrWindow(0, 0, s3::W, s3::H);
  for (int y = 0; y < s3::H; y++) {
    const uint8_t *src = s3::I + y * s3::W;
    for (int x = 0; x < s3::W; x++) row[x] = s3::LUT[src[x]];
    lcd.writePixels(row, s3::W, true);
  }
  lcd.endWrite();
}

// ---- Taster ---------------------------------------------------------------------------
static Key keyView{KEY_VIEW_PIN, 0, false}, keyColor{KEY_COLOR_PIN, 0, false};

static void onShort(Key &k)
{
  if (&k == &keyView) {
    view.layout = (view.layout + 1) % 3;
    static const char *const LD[] = {"Ansicht: quer", "Ansicht: quer mit Kalender", "Ansicht: hoch"};
    static const char *const LE[] = {"View: landscape", "View: landscape with calendar", "View: portrait"};
    showNote("%s", view.lang ? LE[view.layout] : LD[view.layout]);
  } else {
    view.tint = (view.tint + 1) % s3::TINT_COUNT;
    s3::buildLut(view.tint);
    showNote(tr("Farbe: %s", "Colour: %s"), view.lang ? s3::TINTS[view.tint].en : s3::TINTS[view.tint].de);
  }
  saveView();
}

static void onLong(Key &k)
{
  if (&k == &keyView) {
    view.dial = (view.dial + 1) % s3::DIAL_COUNT;
    showNote("%s", view.lang ? s3::DIAL_EN[view.dial] : s3::DIAL_DE[view.dial]);
  } else {
    flip = !flip;
    showNote("%s", tr("Bild gedreht", "Display rotated"));
  }
  saveView();
}

static void pollKey(Key &k, bool otherDown)
{
  const bool down = digitalRead(k.pin) == LOW;
  const uint32_t now = millis();
  if (down && !k.down) { k.down = now | 1; k.longDone = false; }
  else if (down && !otherDown && !k.longDone && now - k.down >= KEY_LONG_MS) { k.longDone = true; onLong(k); }
  else if (!down && k.down) { if (!k.longDone && now - k.down >= 30) onShort(k); k.down = 0; }
}

static void pollKeys()
{
  const bool v = digitalRead(KEY_VIEW_PIN) == LOW, c = digitalRead(KEY_COLOR_PIN) == LOW;
  static uint32_t both = 0;
  if (v && c) {                                     // beide gehalten: WLAN löschen
    if (!both) both = millis() | 1;
    keyView.longDone = keyColor.longDone = true;    // kein Einzel-Ereignis beim Loslassen
    if (millis() - both >= KEY_RESET_MS) {
      prefs.remove("ssid"); prefs.remove("pass");
      const char *l[] = {tr("WLAN gelöscht", "Wi-Fi erased"), tr("Neustart …", "Restarting …")};
      s3::renderMessage(view, l, 2); present();
      delay(1500); ESP.restart();
    }
    return;
  }
  both = 0;
  pollKey(keyView, c);
  pollKey(keyColor, v);
}

// ---- Setup-WLAN mit Einrichtungsseite -----------------------------------------------------
static String htmlEsc(const String &s)
{
  String o; o.reserve(s.length() + 8);
  for (char ch : s) { if (ch == '<') o += "&lt;"; else if (ch == '>') o += "&gt;"; else if (ch == '&') o += "&amp;"; else if (ch == '"') o += "&quot;"; else o += ch; }
  return o;
}

static void handleRoot()
{
  const int n = WiFi.scanNetworks();
  String o = F("<!doctype html><html><meta charset=utf-8><meta name=viewport content=\"width=device-width,initial-scale=1\">"
               "<title>Scope Clock S3</title><style>body{font:16px system-ui,sans-serif;background:#050805;color:#b6ffc4;max-width:420px;margin:auto;padding:20px}"
               "input,button{width:100%;box-sizing:border-box;font-size:17px;padding:10px;margin:6px 0 14px;border-radius:8px;border:1px solid #3dff6a;background:#0c140c;color:#e4fff0}"
               "button{background:#3dff6a;color:#050805;font-weight:600}</style><h2>Scope Clock S3</h2><form method=post action=/save>");
  o += tr("<label>WLAN-Name</label>", "<label>Wi-Fi name</label>");
  o += F("<input name=ssid list=nets required maxlength=32><datalist id=nets>");
  for (int i = 0; i < n; i++) { o += F("<option value=\""); o += htmlEsc(WiFi.SSID(i)); o += F("\">"); }
  o += F("</datalist>");
  o += tr("<label>Passwort</label>", "<label>Password</label>");
  o += F("<input name=pass type=password maxlength=63><button>");
  o += tr("Speichern und verbinden", "Save and connect");
  o += F("</button></form></html>");
  server.send(200, "text/html; charset=utf-8", o);
}

static void handleSave()
{
  const String s = server.arg("ssid"), p = server.arg("pass");
  if (s.isEmpty() || s.length() > 32 || p.length() > 63 || (p.length() > 0 && p.length() < 8)) {
    server.send(400, "text/plain; charset=utf-8", tr("Ungültige Eingabe (Passwort leer oder 8–63 Zeichen)", "Invalid input (password empty or 8–63 characters)"));
    return;
  }
  prefs.putString("ssid", s); prefs.putString("pass", p);
  server.send(200, "text/html; charset=utf-8", tr("<meta charset=utf-8><p>Gespeichert – die Uhr startet neu und verbindet sich.</p>",
                                                    "<meta charset=utf-8><p>Saved – the clock restarts and connects.</p>"));
  delay(800);
  ESP.restart();
}

static void startPortal()
{
  if (portal) return;
  WiFi.mode(ssid[0] ? WIFI_AP_STA : WIFI_AP);       // mit gespeichertem Netz: weiter im Hintergrund verbinden
  WiFi.softAP(SETUP_AP_SSID);
  dns.start(53, "*", WiFi.softAPIP());              // jede Adresse zeigt auf die Uhr (Handy öffnet die Seite selbst)
  server.on("/", HTTP_GET, handleRoot);
  server.on("/save", HTTP_POST, handleSave);
  server.onNotFound([] { server.sendHeader("Location", "http://192.168.4.1/"); server.send(302, "text/plain", ""); });
  server.begin();
  portal = true; dirty = true;
}

static void stopPortal()
{
  if (!portal) return;
  server.stop(); dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  portal = false;
}

// ---- Start ----------------------------------------------------------------------------------
void setup()
{
  pinMode(LCD_POWER_ON, OUTPUT); digitalWrite(LCD_POWER_ON, HIGH);   // Display-Versorgung (Akkubetrieb)
  pinMode(KEY_VIEW_PIN, INPUT_PULLUP); pinMode(KEY_COLOR_PIN, INPUT_PULLUP);
  Serial.begin(115200);

  prefs.begin("s3clock", false);
  view.layout = prefs.getUChar("lay", START_LAYOUT) % 3;
  view.tint   = prefs.getUChar("tint", START_TINT) % s3::TINT_COUNT;
  view.dial   = prefs.getUChar("dial", START_DIAL) % s3::DIAL_COUNT;
  flip        = prefs.getBool("flip", false);
  prefs.getString("ssid", ssid, sizeof ssid);
  prefs.getString("pass", pass, sizeof pass);

  lcd.init();
  lcd.setBrightness(BACKLIGHT);
  s3::buildLut(view.tint);
  const char *l[] = {"Scope Clock S3", "Firmware v" FW_VERSION};
  s3::renderMessage(view, l, 2); present();

  configTzTime(TZ_INFO, NTP_SERVER_1, NTP_SERVER_2, NTP_SERVER_3);
  WiFi.setHostname("scope-clock-s3");
  if (ssid[0]) { WiFi.mode(WIFI_STA); WiFi.setAutoReconnect(true); WiFi.begin(ssid, pass); }
  else startPortal();
  wifiStart = millis();
  Serial.printf("ESP32S3 T-Display Clock v%s\n", FW_VERSION);
}

void loop()
{
  pollKeys();
  if (portal) { dns.processNextRequest(); server.handleClient(); }

  const bool conn = WiFi.status() == WL_CONNECTED;
  if (conn && !everConnected) { everConnected = true; Serial.printf("WLAN verbunden, IP %s\n", WiFi.localIP().toString().c_str()); dirty = true; }
  if (!conn && !everConnected && !portal && millis() - wifiStart > WIFI_TIMEOUT_S * 1000UL) startPortal();

  struct tm t;
  const bool valid = getLocalTime(&t, 0) && t.tm_year >= 124;
  if (valid && portal && conn) stopPortal();               // Netz da, Zeit da: Setup-WLAN schließen

  static int lastSec = -1;
  if (noteUntil && (int32_t)(millis() - noteUntil) >= 0) { noteUntil = 0; note[0] = 0; dirty = true; }
  if (valid && (t.tm_sec != lastSec || dirty)) {
    lastSec = t.tm_sec; dirty = false;
    s3::renderClock(view, t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec, note[0] ? note : nullptr);
    present();
  } else if (!valid) {
    static uint32_t lastMsg = 0;
    if (dirty || millis() - lastMsg > 1000) {
      lastMsg = millis(); dirty = false;
      char ip[24];
      if (portal) {
        const char *l[] = {tr("WLAN einrichten", "Set up Wi-Fi"), SETUP_AP_SSID, "http://192.168.4.1"};
        s3::renderMessage(view, l, 3);
      } else if (conn) {
        snprintf(ip, sizeof ip, "%s", WiFi.localIP().toString().c_str());
        const char *l[] = {tr("Zeit wird geholt …", "Fetching time …"), ip};
        s3::renderMessage(view, l, 2);
      } else {
        const char *l[] = {tr("Verbinde mit", "Connecting to"), ssid};
        s3::renderMessage(view, l, 2);
      }
      if (note[0]) s3::text(F12, s3::W / 2, s3::H - 10, note, 170, 1);
      present();
    }
  }
  delay(10);
}
