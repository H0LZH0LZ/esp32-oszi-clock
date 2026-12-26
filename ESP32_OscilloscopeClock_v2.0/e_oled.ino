// =============================================================================
// ESP32 Oscilloscope Clock v2.0 – OLED-Anzeige, 7-Segment-Ziffern, BOOT-Taster mit Meldungen
// Teil des Sketches: Die Arduino-IDE hängt alle .ino-Dateien des Ordners in
// alphabetischer Reihenfolge an die Hauptdatei an (ein gemeinsames Programm).
// Deshalb die Buchstaben am Anfang der Dateinamen – sie legen die Reihenfolge fest.
// =============================================================================

//*****************************************************************************
// OLED – Waveshare 2.42" SSD1309 128x64 über 4-Wire-SPI (Core 0)
//*****************************************************************************
// Hardware-SPI: CLK = GPIO18, DIN = GPIO23, CS/DC/RST aus config.h.
// "_F_" = voller Framebuffer (1 KB RAM): Das Bild wird komplett im RAM
// aufgebaut und mit sendBuffer() in einem Rutsch übertragen (ca. 1 ms bei
// 8 MHz) – kein Flackern.
// Falls das Bild um 2 Pixel verschoben erscheint: NONAME0 durch NONAME2 ersetzen.
static U8G2_SSD1309_128X64_NONAME0_F_4W_HW_SPI u8g2(U8G2_R0, OLED_CS_PIN, OLED_DC_PIN, OLED_RST_PIN);

// ---- OLED-Helligkeit -----------------------------------------------------------
// Wirksame Helligkeit in Prozent (s_oledPct); während der BOOT-Taster gehalten wird
// mindestens 50 %, damit der Countdown auch bei ausgeschaltetem Display zu sehen ist.
// 0 % schaltet das Panel ab (Power-Save), sonst Kontrast 1…255.

// Helligkeit anwenden – nur bei Änderung (wird bei jedem Neuzeichnen aufgerufen)
static void oledApplyBrightness(bool overlay)
{
  static int last = -1;
  int pct = s_oledPct;
  if (overlay && pct < 50) pct = 50;
  if (pct == last) return;
  last = pct;
  if (pct <= 0) { u8g2.setPowerSave(1); return; }
  u8g2.setPowerSave(0);
  u8g2.setContrast((uint8_t)((pct * 255 + 50) / 100));
}

// Anzeige um 180° drehen (U8G2_R2) oder normal (U8G2_R0) – wirkt ab dem
// nächsten Neuzeichnen (spätestens nach OLED_REFRESH_MS).
static void oledSetFlip(bool flip) { u8g2.setDisplayRotation(flip ? U8G2_R2 : U8G2_R0); }

// Vorladung, Takt und VCOMH-Pegel des SSD1309 setzen (siehe config.h, OLED_PRECHARGE …).
// Nur im uiTask aufrufen (wie alle OLED-Zugriffe).
static void oledTune()
{
  u8g2.sendF("ca", 0xD9, s_oledPre);
  u8g2.sendF("ca", 0xD5, s_oledClk);
  u8g2.sendF("ca", 0xDB, s_oledVcomh);
}

// Display initialisieren und kurz einen Startbildschirm zeigen.
// Wird im uiTask aufgerufen, damit die Bus-Interrupts auf Core 0 liegen.
static void oledInit()
{
  u8g2.setBusClock(OLED_SPI_HZ);
  u8g2.begin();
  oledTune();                             // Vorladung/Takt: kürzere Stromstöße (config.h)
  oledApplyBrightness(true);              // Startbildschirm immer sichtbar
  oledSetFlip(s_oledFlip);
  u8g2.enableUTF8Print();

  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_7x14B_tf);
  u8g2.drawStr(10, 26, "Scope Clock");
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawStr(10, 44, "Firmware v" FW_VERSION);
  u8g2.drawStr(10, 58, tr("Starte ...", "Starting ..."));
  u8g2.sendBuffer();
}

// ---- 7-Segment-Ziffern ------------------------------------------------------
// Die fertigen 7-Segment-Fonts von U8g2 sind für HH:MM:SS auf 128 px zu breit,
// daher werden die Ziffern hier aus 7 Rechtecken selbst gezeichnet.
//
//        aaa
//       f   b        Segment-Bits in SEG_MAP:
//       f   b          a=0x01  b=0x02  c=0x04  d=0x08
//        ggg           e=0x10  f=0x20  g=0x40
//       e   c
//       e   c
//        ddd
static const uint8_t SEG_MAP[10] = {
  0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F   // 0 … 9
};

// Zeichnet eine Ziffer an (x, y) = linke obere Ecke.
//   w, h  Breite/Höhe der Ziffer in Pixeln
//   t     Segmentstärke in Pixeln
// Die Ecken bleiben frei, so entsteht der typische Segment-Look.
static void drawSegDigit(int x, int y, int digit, int w, int h, int t)
{
  const uint8_t m = SEG_MAP[digit % 10];
  const int mid = y + (h - t) / 2;                 // Oberkante Segment g
  const int vUp = mid - (y + t);                   // Höhe der oberen Senkrechten (f, b)
  const int vLo = (y + h - t) - (mid + t);         // Höhe der unteren Senkrechten (e, c)
  if (m & 0x01) u8g2.drawBox(x + t,     y,         w - 2 * t, t);    // a
  if (m & 0x02) u8g2.drawBox(x + w - t, y + t,     t, vUp);          // b
  if (m & 0x04) u8g2.drawBox(x + w - t, mid + t,   t, vLo);          // c
  if (m & 0x08) u8g2.drawBox(x + t,     y + h - t, w - 2 * t, t);    // d
  if (m & 0x10) u8g2.drawBox(x,         mid + t,   t, vLo);          // e
  if (m & 0x20) u8g2.drawBox(x,         y + t,     t, vUp);          // f
  if (m & 0x40) u8g2.drawBox(x + t,     mid,       w - 2 * t, t);    // g
}

// Zeichnet HH:MM:SS (24h) als 7-Segment-Anzeige, horizontal zentriert.
//   y   Oberkante der Ziffern
//   dx  horizontaler Pixel-Shift (0…3)
// Gesamtbreite: 6×11 + 3×2 + 2×(3+2+3) = 88 px.
// 12-Stunden-Format (s_h12): Stunde 1–12 ohne führende Null, rechts daneben
// klein "AM"/"PM" (Font 5x8, oben bündig). Der Block bleibt zentriert.
static void drawSegTime(int y, int hh, int mm, int ss, int dx)
{
  const int W = 11, H = 20, T = 2;   // Ziffer 11x20 px, Segment 2 px
  const int GAP = 2;                 // Abstand zwischen zwei Ziffern eines Paares
  const int COLON = 2, CGAP = 3;     // Doppelpunkt 2x2 px, 3 px Abstand je Seite
  const int AMPM = s_h12 ? 3 + 10 : 0; // Abstand + "AM"/"PM" (2 Zeichen à 5 px)
  const int N = s_oledSec ? 3 : 2;     // ohne Sekunden nur HH:MM
  const int total = 2 * N * W + N * GAP + (N - 1) * (CGAP + COLON + CGAP) + AMPM;
  int x = (128 - 3 - total) / 2 + dx; // 3 px Reserve für den Pixel-Shift

  const bool pm = hh >= 12;
  if (s_h12) { hh %= 12; if (hh == 0) hh = 12; }
  const int v[3] = { hh, mm, ss };
  for (int i = 0; i < N; i++) {
    if (!(i == 0 && s_h12 && hh < 10))                       // 12h: keine führende Null
      drawSegDigit(x, y, v[i] / 10, W, H, T);
    x += W + GAP;                                            // Zehner
    drawSegDigit(x, y, v[i] % 10, W, H, T);  x += W;         // Einer
    if (i < N - 1) {                                         // Doppelpunkt
      x += CGAP;
      u8g2.drawBox(x, y + H / 3 - 1,     COLON, COLON);
      u8g2.drawBox(x, y + 2 * H / 3 - 1, COLON, COLON);
      x += COLON + CGAP;
    }
  }
  if (s_h12) {
    u8g2.setFont(u8g2_font_5x8_tf);
    u8g2.drawStr(x + 3, y + 7, pm ? "PM" : "AM");
  }
}

// Zeichnet Text horizontal zentriert (aktueller Font).
//   baseline  Grundlinie (U8g2 positioniert Text an der Grundlinie, nicht oben)
//   dx        horizontaler Pixel-Shift
// Sehr breite Zeilen werden am Rand festgehalten, damit sie trotz Shift
// nicht abgeschnitten werden.
static void drawCentered(const char *txt, int baseline, int dx)
{
  const int w = u8g2.getStrWidth(txt);
  int x = (128 - 3 - w) / 2 + dx;
  if (x + w > 128) x = 128 - w;
  if (x < 0) x = 0;
  u8g2.drawStr(x, baseline, txt);
}

// Zeichnet eine Textzeile horizontal zentriert, in der alle Ziffern als kleine
// 7-Segment-Ziffern erscheinen (5x9 px, Segment 1 px, offene Ecken wie bei der
// Uhrzeit). '.' und '-' werden passend dazu als Punkt bzw. Mittelsegment
// gezeichnet, alle anderen Zeichen im aktuellen Font (hier 6x10).
// Unterkante der Ziffern = Grundlinie des Fonts. Verwendet für KW/Datum.
static const int SEG_SW = 5, SEG_SH = 9;   // kleine Ziffer: Breite, Höhe

static int segTextWidth(const char *s)
{
  int w = 0;
  char c[2] = { 0, 0 };
  for (; *s; s++) {
    if ((*s >= '0' && *s <= '9') || *s == '-') w += SEG_SW + 1;   // Ziffer + 1 px Abstand
    else if (*s == '.')                        w += 2;            // Punkt 1 px + 1 px Abstand
    else { c[0] = *s; w += u8g2.getStrWidth(c); }
  }
  return w;
}

static void drawSegTextCentered(const char *s, int baseline, int dx)
{
  const int w = segTextWidth(s);
  int x = (128 - 3 - w) / 2 + dx;
  if (x + w > 128) x = 128 - w;
  if (x < 0) x = 0;
  const int top = baseline - SEG_SH + 1;
  char c[2] = { 0, 0 };
  for (; *s; s++) {
    if (*s >= '0' && *s <= '9') { drawSegDigit(x, top, *s - '0', SEG_SW, SEG_SH, 1); x += SEG_SW + 1; }
    else if (*s == '-')         { u8g2.drawBox(x + 1, top + (SEG_SH - 1) / 2, SEG_SW - 2, 1); x += SEG_SW + 1; }
    else if (*s == '.')         { u8g2.drawBox(x, baseline, 1, 1); x += 2; }
    else { c[0] = *s; u8g2.drawStr(x, baseline, c); x += u8g2.getStrWidth(c); }
  }
}

// ---- Kalenderwoche nach ISO 8601 (wie im deutschen Kalender) ----------------
// Regeln: Die Woche beginnt am Montag; KW 1 ist die Woche mit dem 4. Januar
// (= mit dem ersten Donnerstag). Tage Anfang Januar können daher zur letzten
// KW des Vorjahres gehören, Tage Ende Dezember zur KW 1 des Folgejahres.
// Geprüft gegen strftime("%V") für alle Tage 2000–2040.

// Anzahl der ISO-Wochen eines Jahres (52 oder 53). Ein Jahr hat 53 Wochen,
// wenn es an einem Donnerstag beginnt oder (Schaltjahr) an einem Mittwoch.
// p(y) = Wochentag des 31.12. des Jahres y (0 = Sonntag … 4 = Donnerstag).
static int isoWeeksInYear(int y)
{
  auto p = [](int yy) { return (yy + yy / 4 - yy / 100 + yy / 400) % 7; };
  return (p(y) == 4 || p(y - 1) == 3) ? 53 : 52;
}

// ISO-Kalenderwoche zu einem Datum (benötigt tm_yday, tm_wday, tm_year).
static int isoWeek(const struct tm &t)
{
  const int year = t.tm_year + 1900;
  const int wd   = t.tm_wday ? t.tm_wday : 7;          // Mo=1 … So=7
  const int w    = (t.tm_yday + 1 - wd + 10) / 7;      // Standardformel (Tag des Jahres 1-basiert)
  if (w < 1) return isoWeeksInYear(year - 1);          // gehört zur letzten KW des Vorjahres
  if (w > isoWeeksInYear(year)) return 1;              // gehört zur KW 1 des Folgejahres
  return w;
}

// Kürzt einen Text in-place auf maxChars Zeichen und markiert das mit "..".
// buf muss mindestens maxChars+1 Bytes groß sein.
static void fitText(char *buf, size_t maxChars)
{
  if (strlen(buf) > maxChars && maxChars > 2) {
    buf[maxChars - 2] = '.';
    buf[maxChars - 1] = '.';
    buf[maxChars]     = '\0';
  }
}

// ---- Bildaufbau ----------------------------------------------------------------
// Alle Zeilen horizontal zentriert, vertikal mit kleinen Abständen:
//
//   y  3…22   22:15:06               HH:MM:SS, 24h, 7-Segment (11x20 px/Ziffer)
//             ~5 px Abstand
//   y 28…36   KW 46 - 15.11.2026     Ziffern 7-Segment 5x9 px, "KW" Font 6x10
//             ~6 px Abstand (trennt Zeit/Datum von WLAN)
//   y 43…49   WLAN Gastzugang        Font 5x8, max. 25 Zeichen
//   y 52…58   Signal -61 dBm         Font 5x8 – im Wechsel mit scope-clock-1.local und der IP-Adresse
//
// Ohne NTP-Sync steht statt des Datums "Keine NTP-Verbindung". Der NTP-Sync selbst
// wird nur auf der seriellen Konsole gemeldet (wifiLogChanges).
//
// Pixel-Shift gegen Einbrennen: alle OLED_SHIFT_EVERY_S Sekunden wird das
// gesamte Bild um 0…3 px nach rechts und 0…1 px nach unten versetzt.
// ---- BOOT-Taster: Oszilloskop-Profil umschalten ------------------------------
// BOOT-Taster des DevKitC (GPIO0, gedrückt = LOW) mindestens BUTTON_LONG_MS
// halten → Profil wechselt (analog ↔ digital), wird im Flash gespeichert und
// gilt sofort, auch nach dem nächsten Neustart. Während des Haltens zeigt
// das OLED den Wechsel mit Countdown; Loslassen vorher bricht ab.
// Achtung: GPIO0 ist ein Boot-Pin. Beim EINSCHALTEN bzw. Reset gedrückt
// gehalten, startet der ESP32 im Download-Modus statt der Uhr.
static const uint32_t BUTTON_SHORT_MS = 1000;   // kürzer = kurzer Druck (Zifferblatt), länger = Profilwechsel-Anzeige
static uint32_t s_btnDownSince = 0;      // millis() beim Drücken, 0 = losgelassen
static bool     s_btnHandled   = false;  // Umschaltung für diesen Tastendruck erledigt
static bool     s_factoryDone  = false;  // Werkseinstellungen ausgelöst, Neustart folgt

static const char *profileName(uint8_t p)  { return p == 1 ? "DIGITAL" : "ANALOG"; }

// Einstellungen im Flash (NVS, Namensraum "scopeclock"): "profile", "dial".
// Schreiben hält Core 1 für wenige ms an (einmaliger kurzer Lichtpunkt auf
// dem Oszilloskop) – passiert nur beim Umschalten.
static void saveSetting(const char *key, uint8_t v)
{
  Preferences prefs;
  if (prefs.begin("scopeclock", false)) {
    prefs.putUChar(key, v);
    prefs.end();
  }
}

// Liest eine Einstellung; ungültige Werte (> maxValid) ergeben den Standard.
static uint8_t loadSetting(const char *key, uint8_t def, uint8_t maxValid)
{
  Preferences prefs;
  uint8_t v = def;
  if (prefs.begin("scopeclock", true)) {      // nur lesen
    v = prefs.getUChar(key, def);
    prefs.end();
  }
  return v > maxValid ? def : v;
}

// Werkseinstellungen: löscht ALLE gespeicherten Einstellungen und WLANs (NVS-Namensraum
// "scopeclock") und startet neu. Danach gelten wieder die Werte aus config.h, und ohne
// WLAN öffnet die Uhr das Setup-WLAN.
static void factoryReset()
{
  Preferences p;
  if (p.begin("scopeclock", false)) { p.clear(); p.end(); }
  WiFi.disconnect(false, true);              // auch die vom WLAN-Treiber gemerkten Zugangsdaten löschen
  logMsg("%s", tr("[Taster] Werkseinstellungen: alle Einstellungen und WLANs geloescht – Neustart",
                  "[Button] factory reset: all settings and networks erased – restarting"));
  s_factoryDone = true;
  s_restartAtMs = millis() + 2000;           // Meldung auf dem OLED noch kurz zeigen
}

// Wird alle 10 ms aus dem uiTask aufgerufen.
//   kurz drücken (< BUTTON_SHORT_MS = 1 s) → nächstes Zifferblatt (wird gespeichert); erst danach
//                            zeigen OLED und Oszilloskop den Profilwechsel mit Countdown
//   BUTTON_LONG_MS     halten → Oszilloskop-Profil umschalten (wie bisher)
//   BUTTON_FACTORY_MS  weiter halten → Werkseinstellungen (die letzten 5 s zeigt das OLED einen Countdown)
static void buttonPoll()
{
  const bool down = digitalRead(BOOT_BUTTON_PIN) == LOW;
  const uint32_t now = millis();
  if (s_factoryDone) return;
  if (!down) {
    if (s_btnDownSince && !s_btnHandled) {
      const uint32_t held = now - s_btnDownSince;
      if (held >= 30 && held < BUTTON_SHORT_MS) {   // kurzer Druck (30 ms entprellt): nächstes Zifferblatt
        const uint8_t d = (uint8_t)((g_dialStyle + 1) % DIAL_STYLES);
        g_dialStyle = d;
        saveSetting("dial", d);
        logMsg(tr("[Taster] Zifferblatt: %s, gespeichert", "[Button] dial: %s, saved"), dialName(d));
      }
    }
    s_btnDownSince = 0; s_btnHandled = false; return;
  }
  if (s_btnDownSince == 0) { s_btnDownSince = now ? now : 1; return; }
  if (!s_btnHandled && now - s_btnDownSince >= BUTTON_LONG_MS) {
    s_btnHandled = true;
    const uint8_t p = g_scopeProfile ? 0 : 1;
    g_scopeProfile = p;                       // gilt ab dem nächsten Sprung
    saveSetting("profile", p);
    logMsg(tr("[Scope] Profil umgeschaltet: %s, gespeichert", "[Scope] profile switched: %s, saved"), profileName(p));
  }
  if (now - s_btnDownSince >= BUTTON_FACTORY_MS) factoryReset();
}

// Meldung am Oszilloskop zum gehaltenen BOOT-Taster (gleicher Inhalt wie am OLED, ab 1 s – kürzer ist ein Zifferblattwechsel):
// Ziel-Profil mit Countdown 3, 2, 1 bzw. RESET mit Countdown 5 … 1. Aufruf alle 10 ms (uiTask).
static void scopeMsgUpdate()
{
  const uint32_t now = millis();
  uint8_t msg = 0, digit = 0;
  if (s_factoryDone || (s_btnDownSince && now - s_btnDownSince >= BUTTON_FACTORY_MS - 5000UL)) {
    const uint32_t held = s_btnDownSince ? now - s_btnDownSince : BUTTON_FACTORY_MS;
    msg = 3;
    digit = s_factoryDone || held >= BUTTON_FACTORY_MS ? 0 : (BUTTON_FACTORY_MS - held + 999) / 1000;
  } else if (s_btnDownSince && !s_btnHandled && now - s_btnDownSince >= BUTTON_SHORT_MS) {
    msg = g_scopeProfile ? 1 : 2;                                   // Ziel: das jeweils andere Profil
    digit = (BUTTON_LONG_MS - (now - s_btnDownSince) + 999) / 1000;
  }
  g_scopeMsgDigit = digit;
  g_scopeMsg = msg;
}

// true, solange der Taster lange genug gehalten wird, dass die Warnung zu den
// Werkseinstellungen erscheint – oder sie bereits ausgelöst wurden.
static bool factoryPhase()
{
  return s_factoryDone || (s_btnDownSince && millis() - s_btnDownSince >= BUTTON_FACTORY_MS - 5000UL);
}

// Werkseinstellungen (BOOT-Taster weiter gehalten): Überschrift und die ablaufende
// Zeit als große 7-Segment-Ziffer (wie die Uhrzeit, 11x20 px) – 5, 4, 3, 2, 1, dann 0
// bis zum Neustart. Loslassen vorher bricht ab.
//
//      Werkseinstellungen      Font 7x14 fett (EN: "Factory reset")
//              5
static void oledFactoryOverlay()
{
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_7x14B_tf);
  drawCentered(tr("Werkseinstellungen", "Factory reset"), 16, 1);   // 18 Zeichen = 126 px
  const uint32_t held = millis() - s_btnDownSince;
  const uint32_t left = s_factoryDone || held >= BUTTON_FACTORY_MS ? 0 : (BUTTON_FACTORY_MS - held + 999) / 1000;   // aufgerundet
  const int CW = 11, CH = 20, CT = 2;
  int x0 = (128 - 3 - CW) / 2 + 1;
  if (left == 1) x0 -= (CW - CT) / 2;                    // "1" besteht nur aus den rechten Segmenten
  drawSegDigit(x0, 32, (int)left, CW, CH, CT);
  u8g2.sendBuffer();
}

// Umschaltbildschirm statt der normalen Anzeige, solange der BOOT-Taster
// gehalten wird (ab 1 s bis zur Umschaltung). Liefert true, wenn gezeichnet.
// Nach der Umschaltung erscheint sofort wieder die normale Anzeige.
//
//      Oszilloskop-Profil
//      DIGITAL > ANALOG       (fett)
//              3              (Countdown 3, 2, 1 als 7-Segment-Ziffer,
//                              9x16 px, etwas kleiner als die Uhrzeit)
static bool oledProfileOverlay()
{
  const uint32_t now = millis();
  if (factoryPhase()) { oledFactoryOverlay(); return true; }
  const bool holding = s_btnDownSince && !s_btnHandled && now - s_btnDownSince >= BUTTON_SHORT_MS;
  if (!holding) return false;

  const uint8_t  cur  = g_scopeProfile;
  const uint8_t  next = cur ? 0 : 1;
  const uint32_t left = (BUTTON_LONG_MS - (now - s_btnDownSince) + 999) / 1000;   // aufgerundet
  char buf[24];

  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x10_tf);
  drawCentered(tr("Oszilloskop-Profil", "Oscilloscope profile"), 11, 1);   // max. 20 Zeichen = 120 px
  u8g2.setFont(u8g2_font_7x14B_tf);
  snprintf(buf, sizeof(buf), "%s > %s", profileName(cur), profileName(next));
  drawCentered(buf, 30, 1);                                        // max. 15 Zeichen = 105 px
  // Countdown-Ziffer: 9x16 px, Segmentstärke 2 px, zentriert.
  // Eine "1" besteht nur aus den rechten Segmenten – für die Mitte nach links rücken.
  const int CW = 9, CH = 16, CT = 2;
  int x0 = (128 - 3 - CW) / 2 + 1;
  if (left == 1) x0 -= (CW - CT) / 2;
  drawSegDigit(x0, 40, (int)left, CW, CH, CT);
  u8g2.sendBuffer();
  return true;
}

// OLED neu zeichnen: Uhrzeit, KW/Datum, WLAN-Name, Signalstärke (1× pro Sekunde)
static void oledUpdate()
{
  const bool overlay = (s_btnDownSince && !s_btnHandled && millis() - s_btnDownSince >= BUTTON_SHORT_MS) || factoryPhase();
  oledApplyBrightness(overlay);
  if (oledProfileOverlay()) return;
  if (s_oledPct == 0) return;   // Display aus: nichts zeichnen

  const size_t LINE_CHARS = 25;     // 5x8-Font: 125 px Breite + 3 px Shift-Reserve
  struct tm t;
  const bool valid = currentTime(t);

  int dx = 0, dy = 0;
  if (s_oledShift) {
    const uint32_t every = OLED_SHIFT_EVERY_S > 0 ? OLED_SHIFT_EVERY_S : 60;
    const uint32_t step = (millis() / 1000UL / every) % 4;
    dx = step;            // 0,1,2,3,0,…
    dy = (step + 1) % 2;  // 1,0,1,0,…
  }

  char buf[48];
  u8g2.clearBuffer();

  // Vertikale Positionen (zum Nachjustieren am echten Display)
  const int Y_TIME  = 3;    // Oberkante der 7-Segment-Ziffern
  const int Y_DATE  = 36;   // Grundlinie Kalenderwoche/Datum
  const int Y_SSID  = 49;   // Grundlinie Netzwerkname
  const int Y_RSSI  = 58;   // Grundlinie Signalstärke

  // 1) Uhrzeit
  drawSegTime(Y_TIME + dy, t.tm_hour, t.tm_min, t.tm_sec, dx);

  // 2) Kalenderwoche + Datum (nur mit gültiger NTP-Zeit)
  u8g2.setFont(u8g2_font_6x10_tf);
  if (valid)
    if (s_lang) snprintf(buf, sizeof(buf), "Week %02d - %04d-%02d-%02d", isoWeek(t), t.tm_year + 1900,
                         t.tm_mon + 1, t.tm_mday);       // ca. 114 px (ISO-Datum)
    else        snprintf(buf, sizeof(buf), "KW %02d - %02d.%02d.%04d", isoWeek(t), t.tm_mday,
                         t.tm_mon + 1, t.tm_year + 1900);   // ca. 96 px
  else
    snprintf(buf, sizeof(buf), "%s", tr("Keine NTP-Verbindung", "No NTP connection"));   // ohne gültige Zeit (max. 21 Zeichen)
  if (valid) drawSegTextCentered(buf, Y_DATE + dy, dx);   // Ziffern als 7-Segment (5x9 px)
  else       drawCentered(buf, Y_DATE + dy, dx);

  u8g2.setFont(u8g2_font_5x8_tf);
  const bool connected = wifiConfigured() && WiFi.status() == WL_CONNECTED;

  // 3) Netzwerkname: verbundenes Netz / Setup-WLAN / Suche läuft
  if (connected)          snprintf(buf, sizeof(buf), "%s %s", tr("WLAN", "WiFi"), WiFi.SSID().c_str());
  else if (s_apActive)    snprintf(buf, sizeof(buf), "%s %s", tr("WLAN", "WiFi"), WEB_SETUP_AP_SSID);   // mit diesem WLAN verbinden
  else if (!wifiConfigured()) snprintf(buf, sizeof(buf), "%s", tr("WLAN aus", "WiFi off"));
  else                    snprintf(buf, sizeof(buf), "%s", tr("WLAN suche ...", "WiFi searching ..."));
  fitText(buf, LINE_CHARS);
  drawCentered(buf, Y_SSID + dy, dx);

  // 4) Verbunden: im Wechsel alle 4 s Signalstärke (RSSI in dBm; näher an 0 = besser, z.B. -50 sehr gut,
  //    -85 schwach), eigener Name (scope-clock-1.local) und IP-Adresse – so findet man die Uhr auch,
  //    wenn mehrere im selben WLAN hängen oder das Handy keine .local-Namen kennt
  if (connected) {
    // An die Sekunden der Uhrzeit gebunden (0–3 Signal, 4–7 Name, 8–11 IP, …; 60 s = 15 × 4 s, also
    // jede Minute gleich): alle Uhren mit NTP-Zeit zeigen zur selben Zeit denselben Text
    const uint32_t phase = valid ? (uint32_t)(t.tm_sec / 4) % 3 : (millis() / 4000UL) % 3;
    if (phase == 1 && s_mdnsName[0]) snprintf(buf, sizeof(buf), "%s.local", s_mdnsName);
    else if (phase == 2)             snprintf(buf, sizeof(buf), "%s", WiFi.localIP().toString().c_str());
    else                             snprintf(buf, sizeof(buf), "Signal %d dBm", (int)WiFi.RSSI());
  } else if (s_apActive) {
    // mit Passwort: im Wechsel alle 4 s Adresse und Passwort (lange Passwörter in Stücken zu 18 Zeichen)
    const size_t len = strlen(s_apPass);
    const uint32_t parts = len ? (len + 17) / 18 : 0, part = (millis() / 4000UL) % (parts + 1);
    if (part) snprintf(buf, sizeof(buf), "PW %.18s", s_apPass + (part - 1) * 18);
    else      snprintf(buf, sizeof(buf), "http://%s", WiFi.softAPIP().toString().c_str());
  } else if (wifiConfigured()) {
    snprintf(buf, sizeof(buf), "%s", tr("Keine Verbindung", "Not connected"));
  } else {
    snprintf(buf, sizeof(buf), "%s", tr("Offline-Betrieb", "Offline mode"));
  }
  fitText(buf, LINE_CHARS);
  drawCentered(buf, Y_RSSI + dy, dx);

  u8g2.sendBuffer();                // Framebuffer per SPI ans Display
}
