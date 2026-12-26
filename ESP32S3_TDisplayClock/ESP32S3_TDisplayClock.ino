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
//          beide 5 s halten:      gespeicherte WLANs, Passwort und Name löschen und neu starten
// WLAN: Ist kein gespeichertes Netz erreichbar, öffnet die Uhr das Setup-WLAN „ScopeClock-S3-Setup“; dort unter
// http://192.168.4.1 bis zu 8 Netze eintragen. Im Heimnetz liegt dieselbe Seite unter http://scope-clock-s3.local.
// Mehrere Uhren im selben Netz nummerieren sich: scope-clock-s3-1, -2 …
//
// Board: „LilyGo T-Display-S3“ (esp32 by Espressif 3.x), Bibliothek: LovyanGFX
// (c) 2026 Christian Holz – MIT-Lizenz, Idee: ESP32 Oscilloscope Clock von Mauro Pintus (2018)
// =============================================================================
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <time.h>
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "config.h"
#include "render.h"
#include "keys.h"
#include "names.h"
#include "net.h"
#include "page.h"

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
static WebServer server(80);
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
      net::erase(); names::erase();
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

// ---- Einrichtungsseite, im Setup-WLAN und im Heimnetz (WLAN-Ablauf: net.*, Name und Nummer: names.*) ----
static uint32_t reconnectAt = 0;        // nach dem Speichern erst antworten, dann verbinden

static String quote(const String& s) {
  String o = "\"";
  for (size_t i = 0; i < s.length(); i++) {
    const char c = s[i];
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if (uint8_t(c) < 0x20) { char b[8]; snprintf(b, sizeof(b), "\\u%04x", c); o += b; }
    else o += c;
  }
  return o + '"';
}

static void json(const String &s) { server.sendHeader("Cache-Control", "no-store"); server.send(200, "application/json", s); }
static void result(const char *code) { json(String("{\"r\":\"") + code + "\"}"); }   // Text dazu hat die Seite

static void sendStatus()
{
  const bool on = net::online();
  String j = "{" + names::json() + ",\"online\":" + (on ? 1 : 0) + ",\"ssid\":" + quote(on ? WiFi.SSID() : String()) +
             ",\"ip\":\"" + (on ? WiFi.localIP().toString() : String()) + "\",\"rssi\":" + (on ? int(WiFi.RSSI()) : 0) +
             ",\"appass\":" + (net::apPass().length() ? 1 : 0) + ",\"v\":\"" FW_VERSION "\",\"nets\":[";
  for (int i = 0; i < net::count(); i++) j += (i ? "," : "") + quote(net::ssid(i));
  json(j + "]}");
}

static void sendScan() {
  if (!server.hasArg("poll")) net::startScan();
  if (net::scanning()) { json("{\"running\":1}"); return; }
  String j = "{\"running\":0,\"networks\":[";
  for (int i = 0; i < net::foundCount(); i++) {
    const net::Found& f = net::found(i);
    j += String(i ? "," : "") + "{\"ssid\":" + quote(f.ssid) + ",\"rssi\":" + f.rssi + ",\"open\":" + (f.open ? 1 : 0) + "}";
  }
  json(j + "]}");
}

static void postWifi() {
  String ssid = server.arg("ssid");
  ssid.trim();
  if (!net::validNet(ssid, server.arg("pw"))) { result("invalid"); return; }
  if (!net::add(ssid, server.arg("pw"))) { result("full"); return; }
  result("ok");
  reconnectAt = (millis() + 500) | 1;
}

static void postWifiDelete() {
  const String ssid = server.arg("ssid");
  const bool current = net::online() && WiFi.SSID() == ssid;
  if (!net::remove(ssid)) { result("notfound"); return; }
  result("ok");
  if (current) reconnectAt = (millis() + 500) | 1;
}

static void webStart()
{
  server.on("/", HTTP_GET, [] { server.sendHeader("Cache-Control", "no-cache"); server.send_P(200, "text/html; charset=utf-8", PAGE); });
  server.on("/api/status", HTTP_GET, sendStatus);
  server.on("/api/scan", HTTP_GET, sendScan);
  server.on("/api/wifi", HTTP_POST, postWifi);
  server.on("/api/wifi/delete", HTTP_POST, postWifiDelete);
  server.on("/api/appass", HTTP_POST, [] { result(net::setApPass(server.arg("pw")) ? "ok" : "invalid"); });
  server.on("/api/host", HTTP_POST, [] { result(names::set(server.arg("name")) ? "ok" : "badname"); });
  server.onNotFound([] {
    if (!net::apOn()) { server.send(404, "text/plain", "404"); return; }
    server.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/");   // Handy öffnet die Seite im Setup-WLAN von selbst
    server.send(302, "text/plain", "");
  });
  server.begin();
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

  lcd.init();
  lcd.setBrightness(BACKLIGHT);
  s3::buildLut(view.tint);
  const char *l[] = {"Scope Clock S3", "Firmware v" FW_VERSION};
  s3::renderMessage(view, l, 2); present();

  configTzTime(TZ_INFO, NTP_SERVER_1, NTP_SERVER_2, NTP_SERVER_3);
  net::setEnglish(view.lang);
  net::begin();
  webStart();
  Serial.printf("ESP32S3 T-Display Clock v%s\n", FW_VERSION);
}

void loop()
{
  pollKeys();
  net::loop(millis());
  server.handleClient();
  if (reconnectAt && int32_t(millis() - reconnectAt) >= 0) { reconnectAt = 0; net::reconnect(); }

  static bool wasOnline = false, apWasOn = false;
  if (net::online() != wasOnline || net::apOn() != apWasOn) { wasOnline = net::online(); apWasOn = net::apOn(); dirty = true; }

  struct tm t;
  const bool valid = getLocalTime(&t, 0) && t.tm_year >= 124;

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
      if (net::online()) {
        const String ip = WiFi.localIP().toString();
        const char *l[] = {tr("Zeit wird geholt …", "Fetching time …"), ip.c_str()};
        s3::renderMessage(view, l, 2);
      } else if (net::apOn()) {
        const String pw = net::apPass();
        const char *l[] = {tr("WLAN einrichten", "Set up Wi-Fi"), SETUP_AP_SSID, "http://192.168.4.1", tr("Passwort:", "Password:"), pw.c_str()};
        s3::renderMessage(view, l, pw.length() ? 5 : 3);
      } else {
        const char *l[] = {tr("Verbinde mit WLAN …", "Connecting to Wi-Fi …")};
        s3::renderMessage(view, l, 1);
      }
      if (note[0]) s3::text(F12, s3::W / 2, s3::H - 10, note, 170, 1);
      present();
    }
  }
  delay(10);
}
