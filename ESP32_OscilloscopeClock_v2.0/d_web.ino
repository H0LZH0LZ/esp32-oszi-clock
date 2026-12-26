// =============================================================================
// ESP32 Oscilloscope Clock v2.0 – Webinterface und Einstellungen (JSON-Schnittstellen, NVS)
// Teil des Sketches: Die Arduino-IDE hängt alle .ino-Dateien des Ordners in
// alphabetischer Reihenfolge an die Hauptdatei an (ein gemeinsames Programm).
// Deshalb die Buchstaben am Anfang der Dateinamen – sie legen die Reihenfolge fest.
// =============================================================================

//*****************************************************************************
// Webinterface (Core 0)
//*****************************************************************************
// Eine einzige Seite (webpage.h) plus kleine JSON-Schnittstellen. Der Server
// läuft im uiTask auf Core 0 (handleClient alle 10 ms) und beeinflusst die
// Strahlausgabe auf Core 1 nicht. Kein Passwort: Jeder im selben Netz kann
// die Seite öffnen und WLANs eintragen; gespeicherte Passwörter werden aber
// nie ausgegeben.
//
// Setup-WLAN (Captive Portal): Ist kein WLAN eingetragen oder seit
// WEB_SETUP_AP_AFTER_S Sekunden keine Verbindung möglich, öffnet die Uhr das
// WLAN WEB_SETUP_AP_SSID (ab Werk offen). Handy/Laptop zeigen dann automatisch die
// Einrichtungsseite (alle DNS-Anfragen zeigen auf die Uhr, 192.168.4.1).
// Steht die Verbindung zu einem bekannten WLAN 30 s lang, schließt das
// Setup-WLAN wieder.
static WebServer web(80);
static DNSServer dns;
static uint32_t  s_lastConnMs   = 0;    // zuletzt mit WLAN verbunden (0 = noch nie)
static uint32_t  s_connSinceMs  = 0;    // verbunden seit (0 = nicht verbunden)
static uint32_t  s_restartAtMs  = 0;    // geplanter Neustart (0 = keiner)
static uint32_t  s_reconnectAtMs = 0;   // geplantes Neu-Verbinden (0 = keins), nach der Antwort
static uint32_t  s_fps          = 0;    // Bildrate des Oszilloskop-Bildes
static uint8_t   s_cpu0Load     = 0;    // CPU-Last Core 0 in % (siehe idleHookCore0)

// ---- CPU-Last von Core 0 -----------------------------------------------------
// Der Leerlauf-Task von Core 0 ruft idleHookCore0() in einer Schleife auf, solange
// nichts anderes zu tun ist. Folgen zwei Aufrufe dicht aufeinander (< 200 µs),
// war der Kern dazwischen frei – diese Zeit wird als Leerlauf aufsummiert.
// Einmal pro Sekunde ergibt sich daraus die Last: 100 % − Leerlaufanteil.
// (Core 1 ist absichtlich immer zu 100 % mit der Strahlausgabe belegt.)
// Rückgabe false: kein Stromsparschlaf im Leerlauf, damit die Messung stimmt.
static volatile uint32_t s_idleUs   = 0;      // Leerlaufzeit seit der letzten Auswertung (µs)
static int64_t           s_idleLast = 0;
static bool idleHookCore0()
{
  const int64_t now = esp_timer_get_time();
  const int64_t d = now - s_idleLast;
  if (d > 0 && d < 200) s_idleUs = s_idleUs + (uint32_t)d;
  s_idleLast = now;
  return false;
}

// Grund des letzten Neustarts im Klartext (für Status und Log).
static const char *resetReasonText()
{
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:   return tr("Einschalten", "Power on");
    case ESP_RST_EXT:       return tr("Reset-Taster", "Reset button");
    case ESP_RST_SW:        return tr("Neustart durch Software", "Software restart");
    case ESP_RST_PANIC:     return tr("Absturz (Programmfehler)", "Crash (exception)");
    case ESP_RST_INT_WDT:   return tr("Absturz (Interrupt-Watchdog)", "Crash (interrupt watchdog)");
    case ESP_RST_TASK_WDT:  return tr("Absturz (Task-Watchdog)", "Crash (task watchdog)");
    case ESP_RST_WDT:       return tr("Absturz (Watchdog)", "Crash (watchdog)");
    case ESP_RST_DEEPSLEEP: return tr("Aufwachen aus Tiefschlaf", "Wake from deep sleep");
    case ESP_RST_BROWNOUT:  return tr("Unterspannung", "Brown-out");
    case ESP_RST_SDIO:      return "SDIO";
    default:                return tr("Unbekannt", "Unknown");
  }
}

// Hängt s als JSON-String (mit Anführungszeichen, Sonderzeichen maskiert) an out an.
static void jsonStr(String &out, const char *s)
{
  out += '"';
  for (; *s; s++) {
    const char c = *s;
    if (c == '"' || c == '\\') { out += '\\'; out += c; }
    else if ((uint8_t)c < 0x20) { char b[8]; snprintf(b, sizeof(b), "\\u%04x", c); out += b; }
    else out += c;
  }
  out += '"';
}

// Antwort {"ok":…,"msg":"…"} an das Webinterface senden
static void sendJsonResult(bool ok, const char *msg)
{
  String o = "{\"ok\":";
  o += ok ? "true" : "false";
  o += ",\"msg\":";
  jsonStr(o, msg);
  o += '}';
  web.send(200, "application/json", o);
}

// GET /api/status – alles, was die Statusanzeige der Seite braucht
static void handleStatus()
{
  struct tm t;
  const bool valid = currentTime(t);
  char b[64];
  String o;
  o.reserve(700);
  snprintf(b, sizeof(b), "{\"time\":\"%02d:%02d:%02d\",\"date\":", t.tm_hour, t.tm_min, t.tm_sec);
  o += b;
  if (valid) { snprintf(b, sizeof(b), "\"%02d.%02d.%04d\",\"kw\":%d", t.tm_mday, t.tm_mon + 1, t.tm_year + 1900, isoWeek(t)); o += b; }
  else o += "null,\"kw\":null";

  o += ",\"ntp\":{\"synced\":"; o += g_ntpSynced ? "true" : "false";
  o += ",\"overdue\":";         o += ntpOverdue() ? "true" : "false";
  o += ",\"manual\":";          o += g_timeManual ? "true" : "false";
  o += ",\"rtc\":";             o += (g_timeRtc && !g_ntpSynced && !g_timeManual) ? "true" : "false";   // Zeit kommt aus der RTC
  o += ",\"dst\":";             o += (int)s_dstForced;
  o += ",\"last\":";
  if (g_ntpSynced) {
    const time_t e = lastSyncEpoch(); struct tm st; localtime_r(&e, &st);
    snprintf(b, sizeof(b), "\"%02d.%02d. %02d:%02d:%02d\"", st.tm_mday, st.tm_mon + 1, st.tm_hour, st.tm_min, st.tm_sec);
    o += b;
  } else o += "null";
  o += ",\"server\":"; jsonStr(o, NTP_SERVER_1); o += '}';

  const bool conn = WiFi.status() == WL_CONNECTED;
  o += ",\"wifi\":{\"configured\":"; o += wifiConfigured() ? "true" : "false";
  o += ",\"connected\":";            o += conn ? "true" : "false";
  o += ",\"ssid\":";                 jsonStr(o, conn ? WiFi.SSID().c_str() : "");
  o += ",\"rssi\":";                 o += conn ? WiFi.RSSI() : 0;
  o += ",\"ip\":";                   jsonStr(o, conn ? WiFi.localIP().toString().c_str() : "");
  o += ",\"host\":";                 jsonStr(o, (String(s_mdnsName[0] ? s_mdnsName : s_host) + ".local").c_str());
  o += "},\"ap\":{\"active\":";      o += s_apActive ? "true" : "false";
  o += ",\"pass\":";                 o += s_apPass[0] ? "true" : "false";   // nur ob gesetzt, nie das Passwort
  o += ",\"ssid\":";                 jsonStr(o, WEB_SETUP_AP_SSID);
  o += ",\"ip\":";                   jsonStr(o, WiFi.softAPIP().toString().c_str());
  o += "},\"profile\":";             jsonStr(o, profileName(g_scopeProfile));
  o += ",\"dial\":";                 o += (int)g_dialStyle;
  o += ",\"fps\":";                  o += s_fps;
  o += ",\"drawUs\":";               o += (unsigned)g_drawUs;   // Zeichendauer eines Bildes ohne Wartezeit (µs)
  o += ",\"beamMax\":";              o += (int)g_beamMaxNs;     // Flimmerschutz: längste flimmerfreie Verweilzeit (ns)
  o += ",\"uptime\":";               o += (uint32_t)(millis() / 1000UL);
  o += ",\"heap\":";                 o += (uint32_t)ESP.getFreeHeap();        // RAM frei (Byte)
  o += ",\"heapTotal\":";            o += (uint32_t)ESP.getHeapSize();        // RAM gesamt (Heap)
  o += ",\"heapMin\":";              o += (uint32_t)ESP.getMinFreeHeap();     // kleinster freier Wert seit Start
  o += ",\"heapBlock\":";            o += (uint32_t)ESP.getMaxAllocHeap();    // größter freier Block
  o += ",\"cpu0\":";                 o += (int)s_cpu0Load;                    // Last Core 0 in %
  o += ",\"reset\":";                jsonStr(o, resetReasonText());
  o += ",\"fw\":";                   jsonStr(o, FW_VERSION);
  o += ",\"test\":";                 o += g_testPattern ? "true" : "false";
  o += ",\"oled\":";                 o += (int)s_oledPct;                     // OLED-Helligkeit in %, 0 = aus
  o += ",\"rtc\":{\"enabled\":";      o += s_rtcEnabled ? "true" : "false";     // Echtzeituhr (DS3231)
  o += ",\"found\":";              o += s_rtcFound ? "true" : "false";
  o += ",\"valid\":";              o += s_rtcValid ? "true" : "false";
  o += '}';
  o += ",\"h12\":";                  o += s_h12 ? "true" : "false";
  o += ",\"lang\":";                 o += s_lang ? "\"en\"" : "\"de\"";
  o += '}';
  web.send(200, "application/json", o);
}

// GET /api/vectors – Vektordaten für die Oszilloskop-Vorschau der Webseite:
// dieselben Tabellen, die auch der scopeTask zeichnet (Zifferblatt, Ziffern aller
// Zifferblätter, alle 60 Stellungen der drei Zeiger). Fertig erzeugt mit
// tools/gen_vectors.py --vectors (vectors.h, gzip ca. 2 KB) – die Firmware muss
// nichts zusammensetzen. Die Seite lädt sie einmal und stellt die Zeiger selbst.
static void handleVectors()
{
  web.sendHeader("Content-Encoding", "gzip");
  web.sendHeader("Cache-Control", "max-age=3600");
  web.send_P(200, "application/json", (const char *)VECTORS_JSON_GZ, sizeof(VECTORS_JSON_GZ));
}

// GET /api/networks – gespeicherte Netze (nur Namen, nie Passwörter)
static void handleNetworks()
{
  String o = "[";
  bool first = true;
  for (int i = 0; i < s_webNetCount; i++) {
    if (!first) o += ',';
    first = false;
    o += "{\"ssid\":"; jsonStr(o, s_webNets[i].ssid); o += ",\"source\":\"web\"}";
  }
  o += ']';
  web.send(200, "application/json", o);
}

// GET /api/scan – startet beim ersten Aufruf eine Suche im Hintergrund
// ({"running":true}); die Seite fragt dann nach, bis die Liste da ist.
// Gleiche Namen werden zusammengefasst (stärkstes Signal), sortiert nach Signal.
static void handleScan()
{
  // wifiTask für die Dauer der Suche pausieren (er würde sonst selbst suchen und
  // dabei die Ergebnisse löschen). Läuft sein Versuch gerade, wartet die Seite einfach.
  s_webScanUntil = millis() + 15000;
  if (s_multiBusy) { web.send(200, "application/json", "{\"running\":true}"); return; }
  const int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) { web.send(200, "application/json", "{\"running\":true}"); return; }
  if (n < 0) { WiFi.scanNetworks(true); web.send(200, "application/json", "{\"running\":true}"); return; }

  const int MAXN = 20;
  int idx[MAXN]; int cnt = 0;
  for (int i = 0; i < n; i++) {
    if (WiFi.SSID(i).length() == 0) continue;               // versteckte Netze
    int dup = -1;
    for (int k = 0; k < cnt; k++) if (WiFi.SSID(idx[k]) == WiFi.SSID(i)) dup = k;
    if (dup >= 0) { if (WiFi.RSSI(i) > WiFi.RSSI(idx[dup])) idx[dup] = i; continue; }
    if (cnt < MAXN) idx[cnt++] = i;
  }
  for (int a = 1; a < cnt; a++)                              // nach Signal sortieren
    for (int k = a; k > 0 && WiFi.RSSI(idx[k]) > WiFi.RSSI(idx[k - 1]); k--) { int t = idx[k]; idx[k] = idx[k - 1]; idx[k - 1] = t; }

  String o = "{\"running\":false,\"networks\":[";
  for (int k = 0; k < cnt; k++) {
    if (k) o += ',';
    o += "{\"ssid\":"; jsonStr(o, WiFi.SSID(idx[k]).c_str());
    o += ",\"rssi\":"; o += WiFi.RSSI(idx[k]);
    o += ",\"open\":"; o += WiFi.encryptionType(idx[k]) == WIFI_AUTH_OPEN ? "true" : "false";
    o += '}';
  }
  o += "]}";
  WiFi.scanDelete();
  s_webScanUntil = 0;                                        // fertig: wifiTask darf wieder
  web.send(200, "application/json", o);
}

// POST /api/wifi (ssid, pw) – Netz speichern bzw. Passwort ändern
// Gerätename prüfen: 1–32 Zeichen, a–z, 0–9, Bindestrich (nicht am Anfang/Ende)
static bool hostValid(const String &h)
{
  if (h.length() < 1 || h.length() > 32 || h[0] == '-' || h[h.length() - 1] == '-') return false;
  for (size_t i = 0; i < h.length(); i++) { const char c = h[i]; if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return false; }
  return true;
}

static void handleWifiSave()
{
  const String ssid = web.arg("ssid");
  const String pw   = web.arg("pw");
  if (ssid.length() < 1 || ssid.length() > 32) { sendJsonResult(false, tr("Netzwerkname: 1 bis 32 Zeichen", "Network name: 1 to 32 characters")); return; }
  if (pw.length() > 0 && (pw.length() < 8 || pw.length() > 63)) { sendJsonResult(false, tr("Passwort: 8 bis 63 Zeichen (oder leer für offene Netze)", "Password: 8 to 63 characters (or empty for open networks)")); return; }

  int slot = -1;
  for (int i = 0; i < s_webNetCount; i++) if (ssid == s_webNets[i].ssid) slot = i;   // vorhandenes ersetzen
  const bool isNew = slot < 0;
  if (isNew) {
    if (s_webNetCount >= WEB_MAX_NETWORKS) { sendJsonResult(false, tr("Speicher voll – bitte zuerst ein Netz löschen", "Storage full – please delete a network first")); return; }
    slot = s_webNetCount;
  } else if (pw == s_webNets[slot].pw) {
    sendJsonResult(true, tr("Dieses Netz ist bereits mit diesem Passwort gespeichert.", "This network is already saved with this password.")); return;
  }
  strlcpy(s_webNets[slot].ssid, ssid.c_str(), sizeof(s_webNets[slot].ssid));
  strlcpy(s_webNets[slot].pw,   pw.c_str(),   sizeof(s_webNets[slot].pw));
  if (isNew) s_webNetCount = slot + 1;          // erst jetzt sichtbar – der wifiTask trägt es bei WiFiMulti ein
  webNetsSave();
  logMsg(tr("[Web] WLAN \"%s\" %s", "[Web] network \"%s\" %s"), s_webNets[slot].ssid, isNew ? tr("gespeichert", "saved") : tr("aktualisiert – Neustart", "updated – restarting"));

  // Neues Passwort für ein bekanntes Netz: WiFiMulti kann einen Eintrag nicht ändern
  // (es würde weiter das alte Passwort nehmen) – daher wie beim Löschen neu starten.
  if (!isNew) {
    sendJsonResult(true, tr("Passwort geändert. Die Uhr startet neu – Seite in ca. 10 s neu laden.", "Password changed. The clock restarts – reload the page in about 10 s."));
    s_restartAtMs = millis() + 1500;
    return;
  }
  if (WiFi.status() == WL_CONNECTED)
    sendJsonResult(true, tr("Gespeichert. Wird beim nächsten Verbindungsaufbau genutzt – oder „Neu verbinden“ antippen.", "Saved. Used on the next connection attempt – or tap “Reconnect”."));
  else
    sendJsonResult(true, tr("Gespeichert. Die Uhr verbindet sich jetzt …", "Saved. The clock is connecting now …"));
}

// POST /api/wifi/delete (ssid) – nur im Webinterface gespeicherte Netze.
// WiFiMulti kann Netze nicht wieder vergessen, deshalb startet die Uhr neu.
static void handleWifiDelete()
{
  const String ssid = web.arg("ssid");
  int slot = -1;
  for (int i = 0; i < s_webNetCount; i++) if (ssid == s_webNets[i].ssid) slot = i;
  if (slot < 0) { sendJsonResult(false, tr("Dieses Netz ist nicht im Webinterface gespeichert", "This network is not saved in the web interface")); return; }
  for (int i = slot; i < s_webNetCount - 1; i++) s_webNets[i] = s_webNets[i + 1];
  s_webNetCount = s_webNetCount - 1;
  webNetsSave();
  logMsg(tr("[Web] WLAN \"%s\" geloescht – Neustart", "[Web] network \"%s\" deleted – restarting"), ssid.c_str());
  sendJsonResult(true, tr("Gelöscht. Die Uhr startet neu – Seite in ca. 10 s neu laden.", "Deleted. The clock restarts – reload the page in about 10 s."));
  s_restartAtMs = millis() + 1500;
}

// POST /api/wifi/reset – alle gespeicherten WLANs löschen, danach Neustart.
// Ohne bekanntes Netz öffnet die Uhr anschließend das Setup-WLAN.
static void apPassSave(const char *pw)
{
  strlcpy(s_apPass, pw, sizeof(s_apPass));
  Preferences p;
  if (!p.begin("scopeclock", false)) return;
  if (pw[0]) p.putString("appw", pw); else p.remove("appw");
  p.end();
}

// POST /api/appass – Passwort des Setup-WLANs (pw, leer = offen), gilt ab dem nächsten Öffnen
static void handleApPass()
{
  const String pw = web.arg("pw");
  if (pw.length() && (pw.length() < 8 || pw.length() > 63)) {
    sendJsonResult(false, tr("Passwort: leer oder 8–63 Zeichen", "Password: empty or 8–63 characters"));
    return;
  }
  apPassSave(pw.c_str());
  logMsg("%s", pw.length() ? tr("[Web] Setup-WLAN bekommt ein Passwort", "[Web] setup network gets a password")
                           : tr("[Web] Setup-WLAN ist offen", "[Web] setup network is open"));
  sendJsonResult(true, tr("Gespeichert, gilt ab dem nächsten Öffnen des Setup-WLANs", "Saved, applies the next time the setup network opens"));
}

static void handleWifiReset()
{
  apPassSave("");
  s_webNetCount = 0;
  webNetsSave();
  logMsg(tr("[Web] alle WLANs geloescht – Neustart", "[Web] all networks deleted – restarting"));
  sendJsonResult(true, tr("Alle Netze gelöscht. Die Uhr startet neu und öffnet das Setup-WLAN „ScopeClock-Setup“.",
                          "All networks deleted. The clock restarts and opens the setup network “ScopeClock-Setup”."));
  s_restartAtMs = millis() + 1500;
}

// ---- Sommer-/Winterzeit von Hand (nur für die manuell gestellte Uhrzeit) ----
// Liest aus einer POSIX-Zeitzone wie "CET-1CEST,M3.5.0,M10.5.0/3" Name und
// Versatz (in Sekunden, POSIX-Vorzeichen: "-1" = UTC+1) ab Position p.
static bool tzPart(const char *&p, char *name, size_t nameLen, long &off, bool needOff)
{
  size_t n = 0;
  if (*p == '<') { p++; while (*p && *p != '>' && n + 1 < nameLen) name[n++] = *p++; if (*p != '>') return false; p++; }
  else while (isalpha((unsigned char)*p) && n + 1 < nameLen) name[n++] = *p++;
  name[n] = 0;
  if (n < 3) return false;
  if (!(*p == '+' || *p == '-' || isdigit((unsigned char)*p))) return !needOff;
  const int sign = (*p == '-') ? -1 : 1;
  if (*p == '+' || *p == '-') p++;
  long h = 0, m = 0, sec = 0;
  while (isdigit((unsigned char)*p)) h = h * 10 + (*p++ - '0');
  if (*p == ':') { p++; while (isdigit((unsigned char)*p)) m = m * 10 + (*p++ - '0'); }
  if (*p == ':') { p++; while (isdigit((unsigned char)*p)) sec = sec * 10 + (*p++ - '0'); }
  off = sign * (h * 3600 + m * 60 + sec);
  return true;
}

// Zeitzone fest auf Winterzeit (mode 0) bzw. Sommerzeit (mode 1) stellen – ohne
// automatischen Wechsel. mode -1 = wieder die normale Zeitzone mit Umschaltregeln.
// Rückgabe false: Die Zeitzone kennt keine Sommerzeit (z.B. UTC) – nichts geändert.
static bool applyDstOverride(int mode)
{
  if (mode < 0) {
    setenv("TZ", s_tz, 1); tzset();
    s_dstForced = -1;
    return true;
  }
  char stdName[16], dstName[16];
  long stdOff = 0, dstOff = 0;
  const char *p = s_tz;
  if (!tzPart(p, stdName, sizeof(stdName), stdOff, true)) return false;
  if (!*p || *p == ',') return false;                       // keine Sommerzeit-Regel
  dstOff = stdOff - 3600;                                   // Standard: eine Stunde vor
  if (!tzPart(p, dstName, sizeof(dstName), dstOff, false)) return false;
  const char *name = mode ? dstName : stdName;
  const long  off  = mode ? dstOff  : stdOff;
  const long  a    = off < 0 ? -off : off;
  char tz[48];
  bool alpha = true;                                        // <…> nur, wenn nötig (z.B. "+03")
  for (const char *c = name; *c; c++) if (!isalpha((unsigned char)*c)) alpha = false;
  snprintf(tz, sizeof(tz), alpha ? "%s%s%ld:%02ld" : "<%s>%s%ld:%02ld",
           name, off < 0 ? "-" : "", a / 3600, (a % 3600) / 60);
  setenv("TZ", tz, 1); tzset();
  s_dstForced = (int8_t)mode;
  return true;
}

// POST /api/time – Uhrzeit von Hand stellen (für den Betrieb ohne Internet).
//   epoch=<Unix-Sekunden, UTC>        "Uhrzeit vom Handy übernehmen"
//   local=JJJJ-MM-TTTHH:MM[:SS]       Datum/Uhrzeit aus den Eingabefeldern,
//                                     gilt in der eingestellten Zeitzone
//   dst=-1/0/1 (optional)             automatisch / Winterzeit / Sommerzeit fest
// Ein späterer NTP-Abgleich überschreibt die Zeit wieder (gewollt).
static void handleTimeSet()
{
  // Sommer-/Winterzeit zuerst festlegen – mktime() rechnet dann mit dem richtigen Versatz
  int dst = web.hasArg("dst") ? web.arg("dst").toInt() : -1;
  if (dst > 1) dst = 1;
  if (dst < 0 || !applyDstOverride(dst)) { applyDstOverride(-1); dst = -1; }
  time_t e = 0;
  if (web.hasArg("epoch")) {
    e = (time_t)strtoll(web.arg("epoch").c_str(), nullptr, 10);
  } else if (web.hasArg("local")) {
    struct tm t = {};
    // Zahlen der Reihe nach lesen (ohne sscanf – spart ca. 20 KB Flash)
    int v[6] = {0, 0, 0, 0, 0, 0}, n = 0;
    const String arg = web.arg("local");                 // String muss leben, solange c darauf zeigt
    for (const char *c = arg.c_str(); *c && n < 6; ) {
      if (*c < '0' || *c > '9') { c++; continue; }
      while (*c >= '0' && *c <= '9') v[n] = v[n] * 10 + (*c++ - '0');
      n++;
    }
    const int Y = v[0], M = v[1], D = v[2], h = v[3], m = v[4], sec = v[5];
    if (n < 5 || M < 1 || M > 12 || D < 1 || D > 31 || h < 0 || h > 23 || m < 0 || m > 59 || sec < 0 || sec > 59) {
      sendJsonResult(false, tr("Datum oder Uhrzeit ungültig", "Invalid date or time")); return;
    }
    t.tm_year = Y - 1900; t.tm_mon = M - 1; t.tm_mday = D;
    t.tm_hour = h; t.tm_min = m; t.tm_sec = sec;
    t.tm_isdst = dst < 0 ? -1 : 0;                        // automatisch: Sommerzeit aus der Zeitzone bestimmen
    e = mktime(&t);
  }
  // Plausibel: 2024 bis 2099
  if (e < (time_t)1704067200 || e > (time_t)4102444800LL) { sendJsonResult(false, tr("Datum muss zwischen 2024 und 2099 liegen", "Date must be between 2024 and 2099")); return; }
  struct timeval tv = { e, 0 };
  settimeofday(&tv, nullptr);
  g_timeManual = true;
  if (s_rtcEnabled) rtcSetFromSystem();                 // auch die Echtzeituhr stellen
  struct tm lt;
  localtime_r(&e, &lt);
  logMsg(tr("[Zeit] von Hand gestellt (%s, %s): %02d.%02d.%04d %02d:%02d:%02d", "[Time] set by hand (%s, %s): %02d.%02d.%04d %02d:%02d:%02d"),
         web.hasArg("epoch") ? tr("vom Handy", "from phone") : tr("Eingabe", "input"),
         dst < 0 ? tr("Sommer-/Winterzeit automatisch", "summer/winter time automatic")
                 : dst ? tr("Sommerzeit", "summer time") : tr("Winterzeit", "winter time"),
         lt.tm_mday, lt.tm_mon + 1, lt.tm_year + 1900, lt.tm_hour, lt.tm_min, lt.tm_sec);
  char msg[64];                                         // Rückmeldung mit der gestellten Zeit
  if (s_lang) snprintf(msg, sizeof(msg), "Time set: %04d-%02d-%02d %02d:%02d:%02d", lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday, lt.tm_hour, lt.tm_min, lt.tm_sec);
  else        snprintf(msg, sizeof(msg), "Uhrzeit gestellt: %02d.%02d.%04d %02d:%02d:%02d", lt.tm_mday, lt.tm_mon + 1, lt.tm_year + 1900, lt.tm_hour, lt.tm_min, lt.tm_sec);
  sendJsonResult(true, msg);
}

// POST /api/dial (style = 0 … DIAL_STYLES-1, siehe dialDigits) – Zifferblatt umschalten: gilt sofort
// für das Oszilloskop (scopeTask baut die Rundtour neu) und wird gespeichert.
static void handleDial()
{
  const int st = web.arg("style").toInt();
  if (!web.hasArg("style") || st < 0 || st >= DIAL_STYLES) { sendJsonResult(false, tr("Zifferblatt: 0 bis 4", "Dial: 0 to 4")); return; }
  if (st != g_dialStyle) {
    g_dialStyle = (uint8_t)st;
    saveSetting("dial", (uint8_t)st);
    logMsg(tr("[Scope] Zifferblatt: %s, gespeichert", "[Scope] dial: %s, saved"), dialName(st));
  }
  String o = "{\"ok\":true,\"dial\":";
  o += st;
  o += '}';
  web.send(200, "application/json", o);
}

//*****************************************************************************
// Einstellungen (Webinterface → "Einstellungen")
//*****************************************************************************
// Alle Werte wirken sofort und liegen im Flash (NVS, Namensraum "scopeclock").
// config.h liefert nur die Startwerte; "Auf Standard zurücksetzen" löscht die
// gespeicherten Werte wieder. WLANs sind davon nicht betroffen.
//
//   Schlüssel  Wert                          Bereich
//   profile    Oszilloskop-Profil            0 = ANALOG, 1 = DIGITAL
//   dial       Zifferblatt                   0…4 (siehe dialDigits)
//   beam       Verweilzeit des Strahls       1000…10000 ns pro Schritt
//   hand       Helligkeit Std.-/Min.-Zeiger  0…100 %
//   tick       Helligkeit Minutenstriche     0…100 %
//   digit      Helligkeit Ziffern            0…100 %
//   jump       Rücklauf-Tempo                0 (hart) … 48 (nur Profil ANALOG)
//   zbl, zhi   Dunkeltastung an / High = dunkel   0/1
//   ffps       feste Bildrate (nur DIGITAL)        0/1
//   jset       Verweilen nach Sprüngen (DIGITAL)   0…20000 ns
//   sshift     Bildverschiebung Oszilloskop  0/1
//   dauto      Zifferblatt-Wechsel           0 (aus), 1, 5, 15, 60 Minuten
//   tz         Zeitzone                      eine aus TIMEZONES[] bzw. TZ_INFO
//   ntp        erster NTP-Server             Hostname, max. 63 Zeichen
//   h12        12-Stunden-Format             0/1
//   rtc        Echtzeituhr DS3231 nutzen     0/1
//   oledp      OLED-Helligkeit               0…100 % (0 = aus; früher "oled" 1…255)
//   opre, oclk, ovcm  SSD1309-Vorladung/Takt/VCOMH (nur über /api/settings)
//   wps        WLAN-Modem-Sleep              0/1 (nur über /api/settings)
//   osec       Sekunden auf dem OLED         0/1
//   shift      OLED-Pixel-Shift              0/1
//   flip       OLED um 180° gedreht          0/1
//   lang       Sprache                       0 = Deutsch, 1 = English
//   host       Gerätename                    a–z, 0–9, Bindestrich, max. 32
//   netn, net_s0…, net_p0…  gespeicherte WLANs (siehe webNetsLoad)

struct TzOption { const char *label; const char *labelEn; const char *tz; };
static const TzOption TIMEZONES[] = {
  { "Mitteleuropa (Berlin, Wien, Zürich)", "Central Europe (Berlin, Vienna, Zurich)", "CET-1CEST,M3.5.0,M10.5.0/3" },
  { "Westeuropa (London, Lissabon)",       "Western Europe (London, Lisbon)","GMT0BST,M3.5.0/1,M10.5.0" },
  { "Osteuropa (Helsinki, Athen)",         "Eastern Europe (Helsinki, Athens)","EET-2EEST,M3.5.0/3,M10.5.0/4" },
  { "Moskau",                              "Moscow","MSK-3" },
  { "UTC",                                 "UTC","UTC0" },
  { "USA Ost (New York)",                  "US Eastern (New York)","EST5EDT,M3.2.0,M11.1.0" },
  { "USA Zentral (Chicago)",               "US Central (Chicago)","CST6CDT,M3.2.0,M11.1.0" },
  { "USA Mountain (Denver)",               "US Mountain (Denver)","MST7MDT,M3.2.0,M11.1.0" },
  { "USA West (Los Angeles)",              "US Pacific (Los Angeles)","PST8PDT,M3.2.0,M11.1.0" },
  { "Indien (Delhi)",                      "India (Delhi)","IST-5:30" },
  { "China (Peking)",                      "China (Beijing)","CST-8" },
  { "Japan (Tokio)",                       "Japan (Tokyo)","JST-9" },
  { "Australien Ost (Sydney)",             "Australia Eastern (Sydney)","AEST-10AEDT,M10.1.0,M4.1.0/3" },
};
static const int TIMEZONE_COUNT = sizeof(TIMEZONES) / sizeof(TIMEZONES[0]);

// true, wenn die Zeitzone aus der Liste stammt (oder TZ_INFO aus config.h ist)
static bool tzAllowed(const char *tz)
{
  if (!strcmp(tz, TZ_INFO)) return true;
  for (int i = 0; i < TIMEZONE_COUNT; i++) if (!strcmp(tz, TIMEZONES[i].tz)) return true;
  return false;
}

// Prüft einen NTP-Servernamen: 1–63 Zeichen, nur Buchstaben, Ziffern, Punkt, Bindestrich
static bool hostnameValid(const String &h)
{
  if (h.length() < 1 || h.length() > 63) return false;
  for (size_t i = 0; i < h.length(); i++) {
    const char c = h[i];
    if (!isalnum((unsigned char)c) && c != '.' && c != '-') return false;
  }
  return true;
}

// Liest alle Einstellungen aus dem Flash (in setup(), vor dem Start der Tasks).
static void loadSettings()
{
  g_scopeProfile = loadSetting("profile", SCOPE_PROFILE, 1);
  g_dialStyle    = loadSetting("dial", DIAL_STYLE, DIAL_STYLES - 1);
  Preferences p;
  if (!p.begin("scopeclock", true)) return;
  const uint16_t beam = p.getUShort("beam", BEAM_NS_PER_UNIT);
  g_beamNs    = (beam >= 1000 && beam <= 10000) ? beam : BEAM_NS_PER_UNIT;
  const uint8_t hand = p.getUChar("hand", HAND_BRIGHT_PCT);
  g_handPct   = hand <= 100 ? hand : HAND_BRIGHT_PCT;
  const uint8_t tick = p.getUChar("tick", TICK_BRIGHT_PCT);
  g_tickPct   = tick <= 100 ? tick : 100;                  // ältere Werte bis 150 % → 100 %
  const uint8_t digit = p.getUChar("digit", DIGIT_BRIGHT_PCT);
  g_digitPct  = digit <= 100 ? digit : 100;
  const uint8_t jump = p.getUChar("jump", JUMP_SPEED);
  g_jumpSpeed = jump <= 48 ? jump : JUMP_SPEED;
  g_zblank     = p.getUChar("zbl", ZBLANK_ENABLE) != 0;
  g_zblankHigh = p.getUChar("zhi", ZBLANK_ACTIVE_HIGH) != 0;
  g_fixedFps   = p.getUChar("ffps", FIXED_FPS_ENABLE) != 0;
  const uint16_t js = p.getUShort("jset", JUMP_SETTLE_NS);
  g_jumpSettleNs = js <= 20000 ? js : JUMP_SETTLE_NS;
  s_scopeShift = p.getUChar("sshift", SCOPE_SHIFT) != 0;
  const uint8_t da = p.getUChar("dauto", DIAL_AUTO_MIN);
  s_dialAutoMin = (da == 0 || da == 1 || da == 5 || da == 15 || da == 60) ? da : DIAL_AUTO_MIN;
  char buf[64];
  if (p.getString("tz", buf, sizeof(buf)) && tzAllowed(buf)) strlcpy(s_tz, buf, sizeof(s_tz));
  if (p.getString("ntp", buf, sizeof(buf)) && hostnameValid(String(buf))) strlcpy(s_ntpServer, buf, sizeof(s_ntpServer));
  // OLED-Helligkeit in Prozent; ältere Firmware speicherte den Kontrast 1–255 ("oled")
  if (p.isKey("oledp")) s_oledPct = min((int)p.getUChar("oledp", OLED_BRIGHT_PCT), 100);
  else if (p.isKey("oled")) s_oledPct = (p.getUChar("oled", 128) * 100 + 127) / 255;
  s_oledPre   = p.getUChar("opre", OLED_PRECHARGE);
  if (!(s_oledPre & 0x0F) || !(s_oledPre & 0xF0)) s_oledPre = OLED_PRECHARGE;   // Phasen 1–15
  s_oledClk   = p.getUChar("oclk", OLED_CLOCK);
  s_oledVcomh = p.getUChar("ovcm", OLED_VCOMH);
  s_wifiPs    = p.getUChar("wps", WIFI_PS_DEFAULT) != 0;
  s_oledSec      = p.getUChar("osec", OLED_SECONDS) != 0;
  char hb[33];
  if (p.getString("host", hb, sizeof(hb)) && hostValid(String(hb))) strlcpy(s_host, hb, sizeof(s_host));
  s_oledShift    = p.getUChar("shift", OLED_SHIFT_EVERY_S > 0) != 0;
  s_oledFlip     = p.getUChar("flip", OLED_FLIP) != 0;
  s_h12          = p.getUChar("h12", CLOCK_12H) != 0;
  s_lang         = p.getUChar("lang", UI_LANG) ? 1 : 0;
  s_rtcEnabled   = p.getUChar("rtc", RTC_ENABLE) != 0;
  p.end();
}

// Aktuelle Einstellungen, Standardwerte und Zeitzonen als JSON.
static void settingsJson(String &o)
{
  o += "{\"profile\":";      o += (int)g_scopeProfile;
  o += ",\"dial\":";         o += (int)g_dialStyle;
  o += ",\"beamNs\":";       o += (int)g_beamNs;
  o += ",\"handPct\":";      o += (int)g_handPct;
  o += ",\"tickPct\":";      o += (int)g_tickPct;
  o += ",\"digitPct\":";     o += (int)g_digitPct;
  o += ",\"jumpSpeed\":";    o += (int)g_jumpSpeed;
  o += ",\"zblank\":";       o += g_zblank ? "true" : "false";
  o += ",\"zblankHigh\":";   o += g_zblankHigh ? "true" : "false";
  o += ",\"zblankPin\":";    o += ZBLANK_PIN;
  o += ",\"fixedFps\":";     o += g_fixedFps ? "true" : "false";
  o += ",\"fixedFpsHz\":";   o += FIXED_FPS;
  o += ",\"jumpSettleNs\":";  o += (int)g_jumpSettleNs;
  o += ",\"scopeShift\":";   o += s_scopeShift ? "true" : "false";
  o += ",\"dialAuto\":";     o += (int)s_dialAutoMin;
  o += ",\"tz\":";           jsonStr(o, s_tz);
  o += ",\"ntp\":";          jsonStr(o, s_ntpServer);
  o += ",\"oledPct\":";      o += (int)s_oledPct;
  o += ",\"oledPre\":";      o += (int)s_oledPre;
  o += ",\"oledClk\":";      o += (int)s_oledClk;
  o += ",\"oledVcomh\":";    o += (int)s_oledVcomh;
  o += ",\"wifiPs\":";       o += s_wifiPs ? 1 : 0;
  o += ",\"oledSec\":";      o += s_oledSec ? "true" : "false";
  o += ",\"host\":";         jsonStr(o, s_host);
  o += ",\"test\":";         o += g_testPattern ? "true" : "false";
  o += ",\"oledShift\":";    o += s_oledShift ? "true" : "false";
  o += ",\"oledFlip\":";     o += s_oledFlip ? "true" : "false";
  o += ",\"h12\":";          o += s_h12 ? "true" : "false";
  o += ",\"rtc\":";          o += s_rtcEnabled ? "true" : "false";
  o += ",\"rtcSda\":";       o += RTC_SDA_PIN;
  o += ",\"rtcScl\":";       o += RTC_SCL_PIN;
  o += ",\"lang\":";         o += s_lang ? "\"en\"" : "\"de\"";
  o += ",\"defaults\":{\"profile\":"; o += SCOPE_PROFILE;
  o += ",\"dial\":";         o += DIAL_STYLE;
  o += ",\"beamNs\":";       o += BEAM_NS_PER_UNIT;
  o += ",\"handPct\":";      o += HAND_BRIGHT_PCT;
  o += ",\"tickPct\":";      o += TICK_BRIGHT_PCT;
  o += ",\"digitPct\":";     o += DIGIT_BRIGHT_PCT;
  o += ",\"jumpSpeed\":";    o += JUMP_SPEED;
  o += ",\"zblank\":";       o += ZBLANK_ENABLE ? "true" : "false";
  o += ",\"zblankHigh\":";   o += ZBLANK_ACTIVE_HIGH ? "true" : "false";
  o += ",\"fixedFps\":";     o += FIXED_FPS_ENABLE ? "true" : "false";
  o += ",\"jumpSettleNs\":";  o += JUMP_SETTLE_NS;
  o += ",\"scopeShift\":";   o += SCOPE_SHIFT ? "true" : "false";
  o += ",\"dialAuto\":";     o += DIAL_AUTO_MIN;
  o += ",\"tz\":";           jsonStr(o, TZ_INFO);
  o += ",\"ntp\":";          jsonStr(o, NTP_SERVER_1);
  o += ",\"oledPct\":";      o += OLED_BRIGHT_PCT;
  o += ",\"oledPre\":";      o += OLED_PRECHARGE;
  o += ",\"oledClk\":";      o += OLED_CLOCK;
  o += ",\"oledVcomh\":";    o += OLED_VCOMH;
  o += ",\"wifiPs\":";       o += WIFI_PS_DEFAULT;
  o += ",\"oledSec\":";      o += OLED_SECONDS ? "true" : "false";
  o += ",\"host\":";         jsonStr(o, WIFI_HOSTNAME);
  o += ",\"oledShift\":";    o += OLED_SHIFT_EVERY_S > 0 ? "true" : "false";
  o += ",\"oledFlip\":";     o += OLED_FLIP ? "true" : "false";
  o += ",\"h12\":";          o += CLOCK_12H ? "true" : "false";
  o += ",\"rtc\":";          o += RTC_ENABLE ? "true" : "false";
  o += ",\"lang\":";         o += UI_LANG ? "\"en\"" : "\"de\"";
  o += "},\"timezones\":[";
  bool cfgListed = false;
  for (int i = 0; i < TIMEZONE_COUNT; i++) {
    if (i) o += ',';
    o += "{\"label\":"; jsonStr(o, tr(TIMEZONES[i].label, TIMEZONES[i].labelEn)); o += ",\"tz\":"; jsonStr(o, TIMEZONES[i].tz); o += '}';
    if (!strcmp(TIMEZONES[i].tz, TZ_INFO)) cfgListed = true;
  }
  if (!cfgListed) { o += ",{\"label\":"; jsonStr(o, tr("aus config.h", "from config.h")); o += ",\"tz\":"; jsonStr(o, TZ_INFO); o += '}'; }
  o += "]}";
}

// Antwort mit Meldung und allen aktuellen Einstellungen senden
static void sendSettings(bool ok, const char *msg)
{
  String o = "{\"ok\":";
  o += ok ? "true" : "false";
  o += ",\"msg\":"; jsonStr(o, msg);
  o += ",\"settings\":"; settingsJson(o);
  o += '}';
  web.send(200, "application/json", o);
}

// Zeitzone und NTP-Server übernehmen (startet den SNTP-Client neu)
static void applyTime()
{
  configTzTime(s_tz, s_ntpServer, NTP_SERVER_2, NTP_SERVER_3);
  s_dstForced = -1;                        // configTzTime setzt die normale Zeitzone
}

// GET /api/settings
static void handleSettingsGet() { sendSettings(true, ""); }

// POST /api/settings – beliebige Teilmenge der Felder; jedes Feld wird geprüft,
// sofort angewendet und gespeichert.
static void handleSettingsPost()
{
  Preferences p;
  if (!p.begin("scopeclock", false)) { sendSettings(false, tr("Flash-Speicher nicht verfügbar", "Flash storage not available")); return; }
  String err;
  int changed = 0;
  auto bad = [&](const char *m) { if (err.length()) err += "; "; err += m; };

  if (web.hasArg("profile")) {
    const int v = web.arg("profile").toInt();
    if (v == 0 || v == 1) { g_scopeProfile = v; p.putUChar("profile", v); changed++;
      logMsg(tr("[Web] Oszilloskop-Profil: %s", "[Web] oscilloscope profile: %s"), profileName(v)); }
    else bad(tr("Oszilloskop-Profil ungültig", "Invalid oscilloscope profile"));
  }
  if (web.hasArg("dial")) {
    const int v = web.arg("dial").toInt();
    if (v >= 0 && v < DIAL_STYLES) { g_dialStyle = v; p.putUChar("dial", v); changed++;
      logMsg(tr("[Web] Zifferblatt: %s", "[Web] dial: %s"), dialName(v)); }
    else bad(tr("Zifferblatt ungültig", "Invalid dial"));
  }
  if (web.hasArg("beamNs")) {
    const int v = web.arg("beamNs").toInt();
    if (v >= 1000 && v <= 10000) { g_beamNs = v; p.putUShort("beam", v); changed++;
      logMsg(tr("[Web] Verweilzeit des Strahls: %d ns pro Schritt", "[Web] beam dwell time: %d ns per step"), v); }
    else bad(tr("Verweilzeit des Strahls: 1 bis 10 µs", "Beam dwell time: 1 to 10 µs"));
  }
  if (web.hasArg("handPct")) {
    const int v = web.arg("handPct").toInt();
    if (v >= 0 && v <= 100) { g_handPct = v; p.putUChar("hand", v); changed++;
      logMsg(tr("[Web] Zeigerhelligkeit: %d %%", "[Web] hand brightness: %d %%"), v); }
    else bad(tr("Zeigerhelligkeit: 0 bis 100 %", "Hand brightness: 0 to 100 %"));
  }
  if (web.hasArg("tickPct")) {
    const int v = web.arg("tickPct").toInt();
    if (v >= 0 && v <= 100) { g_tickPct = v; p.putUChar("tick", v); changed++;
      logMsg(tr("[Web] Helligkeit Minutenstriche: %d %%", "[Web] tick mark brightness: %d %%"), v); }
    else bad(tr("Helligkeit Minutenstriche: 0 bis 100 %", "Tick mark brightness: 0 to 100 %"));
  }
  if (web.hasArg("digitPct")) {
    const int v = web.arg("digitPct").toInt();
    if (v >= 0 && v <= 100) { g_digitPct = v; p.putUChar("digit", v); changed++;
      logMsg(tr("[Web] Helligkeit Ziffern: %d %%", "[Web] numeral brightness: %d %%"), v); }
    else bad(tr("Helligkeit Ziffern: 0 bis 100 %", "Numeral brightness: 0 to 100 %"));
  }
  if (web.hasArg("jumpSpeed")) {
    const int v = web.arg("jumpSpeed").toInt();
    if (v >= 0 && v <= 48) { g_jumpSpeed = v; p.putUChar("jump", v); changed++;
      logMsg(tr("[Web] Ruecklauf-Tempo: %d%s", "[Web] retrace speed: %d%s"), v, v ? "x" : tr(" (sofortiger Sprung)", " (instant jump)")); }
    else bad(tr("Rücklauf-Tempo: 0 bis 48", "Retrace speed: 0 to 48"));
  }
  // Dunkeltastung über den Z-Eingang: an/aus und Pegel (High oder Low = dunkel)
  if (web.hasArg("zblank") || web.hasArg("zblankHigh")) {
    const bool on = web.hasArg("zblank")     ? (web.arg("zblank") == "1" || web.arg("zblank") == "true") : g_zblank;
    const bool hi = web.hasArg("zblankHigh") ? (web.arg("zblankHigh") == "1" || web.arg("zblankHigh") == "true") : g_zblankHigh;
    zblankApply(on, hi);
    p.putUChar("zbl", on); p.putUChar("zhi", hi); changed++;
    logMsg(tr("[Web] Dunkeltastung (GPIO%d): %s", "[Web] Z blanking (GPIO%d): %s"), ZBLANK_PIN,
           !on ? tr("aus", "off") : hi ? tr("an, High = dunkel", "on, high = dark") : tr("an, Low = dunkel", "on, low = dark"));
  }
  if (web.hasArg("fixedFps")) {
    const bool on = web.arg("fixedFps") == "1" || web.arg("fixedFps") == "true";
    g_fixedFps = on; p.putUChar("ffps", on); changed++;
    logMsg(tr("[Web] Feste Bildrate (%d Bilder/s, nur DIGITAL): %s", "[Web] fixed frame rate (%d frames/s, DIGITAL only): %s"),
           FIXED_FPS, on ? tr("an", "on") : tr("aus", "off"));
  }
  if (web.hasArg("jumpSettleNs")) {
    const int v = web.arg("jumpSettleNs").toInt();
    if (v >= 0 && v <= 20000) { g_jumpSettleNs = v; p.putUShort("jset", v); changed++;
      logMsg(tr("[Web] Verweilen nach Spruengen (nur DIGITAL): %d ns", "[Web] dwell after jumps (DIGITAL only): %d ns"), v); }
    else bad(tr("Verweilen nach Sprüngen: 0 bis 20 µs", "Dwell after jumps: 0 to 20 µs"));
  }
  if (web.hasArg("scopeShift")) {
    const bool on = web.arg("scopeShift") == "1" || web.arg("scopeShift") == "true";
    s_scopeShift = on; p.putUChar("sshift", on); changed++;
    logMsg(tr("[Web] Bildverschiebung Oszilloskop: %s", "[Web] oscilloscope image shift: %s"), on ? tr("an", "on") : tr("aus", "off"));
  }
  if (web.hasArg("dialAuto")) {
    const int v = web.arg("dialAuto").toInt();
    if (v == 0 || v == 1 || v == 5 || v == 15 || v == 60) { s_dialAutoMin = v; p.putUChar("dauto", v); changed++;
      if (v) logMsg(tr("[Web] Zifferblatt-Wechsel: alle %d min", "[Web] dial change: every %d min"), v);
      else   logMsg("%s", tr("[Web] Zifferblatt-Wechsel: aus", "[Web] dial change: off")); }
    else bad(tr("Zifferblatt-Wechsel: 0, 1, 5, 15 oder 60 Minuten", "Dial change: 0, 1, 5, 15 or 60 minutes"));
  }
  bool timeChanged = false;
  if (web.hasArg("tz")) {
    const String v = web.arg("tz");
    if (tzAllowed(v.c_str())) { strlcpy(s_tz, v.c_str(), sizeof(s_tz)); p.putString("tz", s_tz); changed++; timeChanged = true;
      logMsg(tr("[Web] Zeitzone: %s", "[Web] time zone: %s"), s_tz); }
    else bad(tr("Zeitzone unbekannt", "Unknown time zone"));
  }
  if (web.hasArg("ntp")) {
    const String v = web.arg("ntp");
    if (hostnameValid(v)) { strlcpy(s_ntpServer, v.c_str(), sizeof(s_ntpServer)); p.putString("ntp", s_ntpServer); changed++; timeChanged = true;
      logMsg(tr("[Web] Zeitserver: %s", "[Web] time server: %s"), s_ntpServer); }
    else bad(tr("Zeitserver: nur Buchstaben, Ziffern, Punkt und Bindestrich (max. 63 Zeichen)", "Time server: only letters, digits, dot and hyphen (max. 63 characters)"));
  }
  // OLED: Helligkeit 0–100 % (0 = aus), Sekunden (wirkt beim nächsten Neuzeichnen)
  if (web.hasArg("oledPct")) {
    const int v = web.arg("oledPct").toInt();
    if (v >= 0 && v <= 100) { s_oledPct = v; p.putUChar("oledp", v); changed++; }
    else bad(tr("OLED-Helligkeit: 0 bis 100 %", "OLED brightness: 0 to 100 %"));
  }
  // Register des OLED-Controllers (SSD1309): wirken sofort und werden gespeichert; nicht im
  // Webinterface. Werte dezimal oder als 0x.. (siehe config.h, OLED_PRECHARGE …)
  {
    bool tune = false;
    auto reg = [&](const char *k, const char *key, uint8_t &dst, bool pre) {
      if (!web.hasArg(k)) return;
      const long v = strtol(web.arg(k).c_str(), nullptr, 0);
      const bool ok = v >= 0 && v <= 255 && (!pre || ((v & 0x0F) && (v & 0xF0)));
      if (ok) { dst = (uint8_t)v; p.putUChar(key, dst); tune = true; } else bad(tr("OLED-Register ungültig", "Invalid OLED register"));
    };
    reg("oledPre", "opre", s_oledPre, true);
    reg("oledClk", "oclk", s_oledClk, false);
    reg("oledVcomh", "ovcm", s_oledVcomh, false);
    if (tune) {
      changed++;
      oledTune();
      logMsg("[Web] OLED-Register: Vorladung 0x%02X, Takt 0x%02X, VCOMH 0x%02X", s_oledPre, s_oledClk, s_oledVcomh);
    }
  }
  // WLAN-Stromsparen (Modem-Sleep): wirkt sofort, wird gespeichert; nicht im Webinterface
  if (web.hasArg("wifiPs")) {
    const bool on = web.arg("wifiPs") == "1" || web.arg("wifiPs") == "true";
    s_wifiPs = on; p.putUChar("wps", on); WiFi.setSleep(on); changed++;
    logMsg(tr("[Web] WLAN-Stromsparen: %s", "[Web] Wi-Fi power saving: %s"), on ? tr("an (Modem-Sleep)", "on (modem sleep)") : tr("aus", "off"));
  }
  // Gerätename: wirkt sofort für http://<name>.local, im Router nach dem nächsten Verbinden
  if (web.hasArg("host")) {
    String v = web.arg("host"); v.toLowerCase();
    if (hostValid(v)) {
      strlcpy(s_host, v.c_str(), sizeof(s_host)); p.putString("host", s_host); changed++;
      WiFi.setHostname(s_host);
      logMsg(tr("[Web] Geraetename: %s", "[Web] device name: %s"), s_host);
      mdnsStart();                                      // Name neu wählen: <Gerätename>-1, -2 …
    } else bad(tr("Gerätename: 1–32 Zeichen, nur a–z, 0–9 und Bindestrich", "Device name: 1–32 characters, only a–z, 0–9 and hyphen"));
  }
  // Testbild: nur bis zum Ausschalten oder Neustart (wird nicht gespeichert)
  if (web.hasArg("test")) {
    g_testPattern = web.arg("test") == "1" || web.arg("test") == "true"; changed++;
    s_bootTest = false;                                  // von Hand geschaltet: Start-Testbild nicht mehr automatisch beenden
    logMsg(tr("[Web] Testbild: %s", "[Web] test pattern: %s"), g_testPattern ? tr("an", "on") : tr("aus", "off"));
  }
  if (web.hasArg("oledSec")) {
    s_oledSec = web.arg("oledSec") == "1" || web.arg("oledSec") == "true";
    p.putUChar("osec", s_oledSec); changed++;
  }
  // Zeitformat für OLED und Webinterface: 12 Stunden (AM/PM) oder 24 Stunden
  if (web.hasArg("h12")) {
    s_h12 = web.arg("h12") == "1" || web.arg("h12") == "true";
    p.putUChar("h12", s_h12); changed++;
    logMsg(tr("[Web] Zeitformat: %s", "[Web] time format: %s"), s_h12 ? tr("12 Stunden", "12 hours") : tr("24 Stunden", "24 hours"));
  }
  if (web.hasArg("oledFlip")) {
    s_oledFlip = web.arg("oledFlip") == "1" || web.arg("oledFlip") == "true";
    oledSetFlip(s_oledFlip);
    p.putUChar("flip", s_oledFlip); changed++;
    logMsg(tr("[Web] OLED-Ausrichtung: %s", "[Web] OLED orientation: %s"), s_oledFlip ? tr("um 180 Grad gedreht", "rotated by 180 degrees") : tr("normal", "normal"));
  }
  if (web.hasArg("oledShift")) {
    s_oledShift = web.arg("oledShift") == "1" || web.arg("oledShift") == "true";
    p.putUChar("shift", s_oledShift); changed++;
  }
  // Echtzeituhr DS3231 ein/aus
  if (web.hasArg("rtc")) {
    const bool on = web.arg("rtc") == "1" || web.arg("rtc") == "true";
    p.putUChar("rtc", on); changed++;
    logMsg(tr("[Web] Echtzeituhr (RTC): %s", "[Web] real-time clock (RTC): %s"), on ? tr("an", "on") : tr("aus", "off"));
    rtcApply(on);
  }
  // Sprache für Webinterface, OLED und Protokoll ("de" oder "en")
  if (web.hasArg("lang")) {
    const String v = web.arg("lang");
    if (v == "de" || v == "en") {
      s_lang = v == "en" ? 1 : 0;
      p.putUChar("lang", s_lang); changed++;
      logMsg("%s", tr("[Web] Sprache: Deutsch", "[Web] language: English"));
    } else bad(tr("Sprache: de oder en", "Language: de or en"));
  }
  p.end();
  if (timeChanged) applyTime();

  if (err.length()) sendSettings(false, err.c_str());
  else sendSettings(true, changed ? tr("Gespeichert", "Saved") : tr("Keine Änderung", "No change"));
}

// POST /api/settings/reset – Einstellungen einer Gruppe auf die Werte aus config.h
//   group=scope    Oszilloskop: Profil, Zifferblatt, Verweilzeit, Zeigerhelligkeit, Rücklauf-Tempo
//   group=time     Uhrzeit: Zeitformat, Zeitzone, Zeitserver
//   group=display  Display: OLED-Helligkeit, Pixelverschiebung, Drehung
//   ohne group     alles (auch die Sprache); gespeicherte WLANs bleiben immer erhalten
static void handleSettingsReset()
{
  const String g = web.arg("group");
  const bool all = g.length() == 0;
  const bool scope = all || g == "scope", tim = all || g == "time", disp = all || g == "display";
  if (!scope && !tim && !disp) { sendSettings(false, tr("Unbekannte Gruppe", "Unknown group")); return; }
  Preferences p;
  if (p.begin("scopeclock", false)) {
    if (scope) for (const char *k : { "profile", "dial", "beam", "hand", "tick", "digit", "jump", "zbl", "zhi", "ffps", "jset", "sshift", "dauto" }) p.remove(k);
    if (tim)   for (const char *k : { "tz", "ntp", "h12", "rtc" }) p.remove(k);
    if (disp)  for (const char *k : { "oled", "oledp", "osec", "night", "nfrom", "nto", "npct", "shift", "flip" }) p.remove(k);   // OLED-Register (opre …) bleiben erhalten
    if (all)   { p.remove("lang"); p.remove("host"); }
    p.end();
  }
  if (scope) {
    g_scopeProfile = SCOPE_PROFILE;  g_dialStyle = DIAL_STYLE;
    g_beamNs = BEAM_NS_PER_UNIT;     g_handPct = HAND_BRIGHT_PCT;   g_jumpSpeed = JUMP_SPEED;
    g_tickPct = TICK_BRIGHT_PCT;     g_digitPct = DIGIT_BRIGHT_PCT;
    s_scopeShift = SCOPE_SHIFT;      s_dialAutoMin = DIAL_AUTO_MIN;
    g_fixedFps = FIXED_FPS_ENABLE;   g_jumpSettleNs = JUMP_SETTLE_NS;
    zblankApply(ZBLANK_ENABLE, ZBLANK_ACTIVE_HIGH);
  }
  if (tim) {
    strlcpy(s_tz, TZ_INFO, sizeof(s_tz));
    strlcpy(s_ntpServer, NTP_SERVER_1, sizeof(s_ntpServer));
    s_h12 = CLOCK_12H;
    applyTime();
    if (s_rtcEnabled != (bool)RTC_ENABLE) rtcApply(RTC_ENABLE);
  }
  if (disp) {
    s_oledPct = OLED_BRIGHT_PCT;     s_oledSec = OLED_SECONDS;
    s_oledShift = OLED_SHIFT_EVERY_S > 0;
    s_oledFlip  = OLED_FLIP;  oledSetFlip(s_oledFlip);
  }
  if (all) {
    s_lang = UI_LANG;
    g_testPattern = false; s_bootTest = false;
    if (strcmp(s_host, WIFI_HOSTNAME) != 0) {           // Gerätename zurück auf WIFI_HOSTNAME
      strlcpy(s_host, WIFI_HOSTNAME, sizeof(s_host));
      WiFi.setHostname(s_host);
      mdnsStart();
    }
  }
  const char *name = all ? tr("alle", "all") : scope ? tr("Oszilloskop", "oscilloscope")
                   : tim ? tr("Uhrzeit", "time") : "Display";
  logMsg(tr("[Web] Einstellungen (%s) auf Standardwerte zurueckgesetzt", "[Web] settings (%s) reset to defaults"), name);
  sendSettings(true, tr("Auf Standardwerte zurückgesetzt", "Reset to defaults"));
}

// POST /api/reconnect – Verbindung trennen; wifiTask verbindet sich dann mit
// dem stärksten bekannten Netz (z.B. nach dem Eintragen eines neuen Netzes)
static void handleReconnect()
{
  if (!wifiConfigured()) { sendJsonResult(false, tr("Noch kein WLAN eingetragen", "No network configured yet")); return; }
  logMsg(tr("[Web] Neu verbinden angefordert", "[Web] reconnect requested"));
  sendJsonResult(true, tr("Verbinde neu … die Seite ist kurz nicht erreichbar.", "Reconnecting … the page is briefly unavailable."));
  s_reconnectAtMs = millis() + 300;              // erst trennen, wenn die Antwort beim Browser ist
}

// Unbekannte Adressen: im Setup-WLAN auf die Einrichtungsseite umleiten
// (so erkennen Handys das Captive Portal), sonst ebenfalls zur Startseite.
static void handleNotFound()
{
  const String target = s_apActive && web.hostHeader() != WiFi.softAPIP().toString()
                        ? String("http://") + WiFi.softAPIP().toString() + "/"
                        : String("/");
  web.sendHeader("Location", target, true);
  web.send(302, "text/plain", "");
}

// Übersicht aller Uhren im WLAN (mDNS, siehe c_wlan.ino): unter <Gerätename>.local, wenn mehrere
// Uhren gefunden wurden, und immer unter /uhren. Links über die IP-Adresse – die klappt auf allen Geräten.
static void sendClockList()
{
  ClockEntry list[MAX_CLOCKS];
  int cnt;
  portENTER_CRITICAL(&s_clockMux);
  cnt = s_clockCount;
  memcpy(list, s_clocks, sizeof(ClockEntry) * cnt);
  portEXIT_CRITICAL(&s_clockMux);
  for (int a = 0; a < cnt; a++)                          // nach Nummer sortieren
    for (int b = a + 1; b < cnt; b++)
      if (list[b].n < list[a].n) { const ClockEntry t = list[a]; list[a] = list[b]; list[b] = t; }
  String o;
  o.reserve(3072);
  o += F("<!doctype html><html lang=\"");
  o += s_lang ? "en" : "de";
  o += F("\"><meta charset=utf-8><meta name=viewport content=\"width=device-width,initial-scale=1\"><title>Scope Clocks</title><style>"
         "@font-face{font-family:'ScopeClock Sans';src:url(/font.woff2) format('woff2');font-weight:300 500}"   // dieselbe Schrift wie das Webinterface
         "@font-face{font-family:'ScopeClock Sans';src:url(/font-600.woff2) format('woff2');font-weight:600}"
         ":root{color-scheme:light dark;--bg:#f2f2f5;--card:#fff;--fg:#000;--mute:#38383d;--line:#e3e3e8;--acc:#0a7d44}"
         "@media(prefers-color-scheme:dark){:root{--bg:#050805;--card:#1c1c1e;--fg:#fff;--mute:#d0d0d6;--line:#2c2c2e;--acc:#30d158}}"
         "body{margin:0;padding:28px 16px;background:var(--bg);color:var(--fg);letter-spacing:.01em;"
         "font:300 16px/1.45 'ScopeClock Sans',system-ui,-apple-system,'Segoe UI',Roboto,sans-serif}"
         "main{max-width:520px;margin:auto}h1{font-size:22px;font-weight:600;margin:0 0 6px}p{color:var(--mute);margin:0 0 18px}"
         "a.c{display:flex;justify-content:space-between;align-items:center;gap:12px;padding:14px 16px;margin:10px 0;background:var(--card);"
         "border:1px solid var(--line);border-radius:12px;text-decoration:none;color:inherit}a.c:hover{border-color:var(--acc)}"
         "b{color:var(--acc);font-weight:600}small{color:var(--mute)}span{font-size:22px;color:var(--acc)}</style>"
         "<main><h1>ESP32 Oscilloscope Clocks</h1><p>");
  o += cnt;
  o += s_lang ? F(" clocks on this network – choose one:") : F(" Uhren in diesem Netz – bitte eine auswählen:");
  o += F("</p>");
  for (int k = 0; k < cnt; k++) {
    const String ip = IPAddress(list[k].ip).toString();
    o += F("<a class=c href=\"http://"); o += ip; o += F("/\"><div><b>");
    o += list[k].name; o += F(".local</b><br><small>"); o += ip;
    o += F("</small></div><span>›</span></a>");
  }
  o += F("</main>");
  web.sendHeader("Cache-Control", "no-cache");
  web.send(200, "text/html; charset=utf-8", o);
}

// Kam die Anfrage über den Übersichtsnamen <Gerätename>.local?
static bool viaOverviewName()
{
  if (!s_mdnsAlias) return false;
  String h = web.hostHeader();
  const int colon = h.indexOf(':');
  if (colon >= 0) h = h.substring(0, colon);
  h.toLowerCase();
  String want = String(s_mdnsBase) + ".local";
  want.toLowerCase();
  return h == want;
}

// Webserver starten: alle Adressen (Seite, Schrift, /api/…) registrieren
static void webStart()
{
  web.on("/uhren",           HTTP_GET,  sendClockList);   // Übersicht aller Uhren im WLAN
  web.on("/",                HTTP_GET,  [] {               // Seite gzip-komprimiert (siehe tools/gen_webpage.py)
    if (viaOverviewName() && s_clockCount > 1) { sendClockList(); return; }   // mehrere Uhren: erst die Übersicht
    web.sendHeader("Content-Encoding", "gzip");
    web.sendHeader("Cache-Control", "no-cache");             // nach einem Update immer die neue Seite
    web.send_P(200, "text/html; charset=utf-8", (const char *)INDEX_HTML_GZ, sizeof(INDEX_HTML_GZ));
  });
  // Schrift: liegt in der Firmware, damit die Seite auch ohne Internet (Setup-WLAN)
  // gleich aussieht. Ändert sich nur mit einer neuen Firmware → ein Jahr cachen.
  web.on("/font.woff2",      HTTP_GET,  [] {
    web.sendHeader("Cache-Control", "max-age=31536000");
    web.send_P(200, "font/woff2", (const char *)FONT_WOFF2, sizeof(FONT_WOFF2));
  });
  web.on("/font-600.woff2",  HTTP_GET,  [] {                // halbfetter Schnitt (Überschriften, Knöpfe)
    web.sendHeader("Cache-Control", "max-age=31536000");
    web.send_P(200, "font/woff2", (const char *)FONT_WOFF2_600, sizeof(FONT_WOFF2_600));
  });
  // „Zum Startbildschirm hinzufügen“: Manifest und Symbol (ändern sich nur mit der Firmware)
  web.on("/manifest.json",   HTTP_GET,  [] {
    web.sendHeader("Cache-Control", "max-age=86400");
    web.send_P(200, "application/manifest+json", MANIFEST_JSON);
  });
  web.on("/icon.svg",        HTTP_GET,  [] {
    web.sendHeader("Cache-Control", "max-age=31536000");
    web.send_P(200, "image/svg+xml", ICON_SVG);
  });
  web.on("/icon.png",        HTTP_GET,  [] {
    web.sendHeader("Cache-Control", "max-age=31536000");
    web.send_P(200, "image/png", (const char *)ICON_PNG, sizeof(ICON_PNG));
  });
  web.on("/api/status",      HTTP_GET,  handleStatus);
  web.on("/api/log",         HTTP_GET,  [] {               // Log direkt aus dem Puffer senden
    const char *a, *b; size_t alen, blen;
    logSnapshot(a, alen, b, blen);
    web.setContentLength(alen + blen);
    web.send(200, "text/plain; charset=utf-8", "");
    if (alen) web.sendContent(a, alen);
    if (blen) web.sendContent(b, blen);
  });
  web.on("/api/networks",    HTTP_GET,  handleNetworks);
  web.on("/api/vectors",     HTTP_GET,  handleVectors);
  web.on("/api/scan",        HTTP_GET,  handleScan);
  web.on("/api/wifi",        HTTP_POST, handleWifiSave);
  web.on("/api/wifi/delete", HTTP_POST, handleWifiDelete);
  web.on("/api/wifi/reset",  HTTP_POST, handleWifiReset);
  web.on("/api/appass",      HTTP_POST, handleApPass);
  web.on("/api/reconnect",   HTTP_POST, handleReconnect);
  web.on("/api/dial",        HTTP_POST, handleDial);
  web.on("/api/time",        HTTP_POST, handleTimeSet);
  web.on("/api/settings",       HTTP_GET,  handleSettingsGet);
  web.on("/api/settings",       HTTP_POST, handleSettingsPost);
  web.on("/api/settings/reset", HTTP_POST, handleSettingsReset);
  web.on("/api/log/clear",   HTTP_POST, [] {
    logClear();
    logMsg("%s", tr("[Web] Protokoll geloescht", "[Web] log cleared"));
    sendJsonResult(true, tr("Protokoll gelöscht", "Log cleared"));
  });
  web.onNotFound(handleNotFound);
  web.begin();
  logMsg(tr("[Web] Webserver gestartet (Port 80)", "[Web] web server started (port 80)"));
}

// Setup-WLAN ein-/ausschalten (aufgerufen 1× pro Sekunde, siehe oben).
static void webApManage()
{
  const uint32_t now  = millis();
  const bool     conn = WiFi.status() == WL_CONNECTED;
  if (conn) { s_lastConnMs = now; if (!s_connSinceMs) s_connSinceMs = now; }
  else      { s_connSinceMs = 0; }

  const bool want = !conn && (!wifiConfigured() || now - s_lastConnMs >= WEB_SETUP_AP_AFTER_S * 1000UL);
  if (want && !s_apActive) {
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP(WEB_SETUP_AP_SSID, s_apPass[0] ? s_apPass : nullptr);   // ohne Passwort offen
    dns.start(53, "*", WiFi.softAPIP());                 // jeder Name → Uhr (Captive Portal)
    s_apActive = true;
    logMsg(tr("[Web] Setup-WLAN \"%s\" aktiv – Einrichtung unter http://%s", "[Web] setup network \"%s\" active – set up at http://%s"),
           WEB_SETUP_AP_SSID, WiFi.softAPIP().toString().c_str());
  } else if (s_apActive && conn && now - s_connSinceMs >= 30000UL) {
    dns.stop();
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    s_apActive = false;
    logMsg(tr("[Web] Setup-WLAN beendet (verbunden mit \"%s\")", "[Web] setup network closed (connected to \"%s\")"), WiFi.SSID().c_str());
  }
}

// Wird im uiTask alle 10 ms aufgerufen.
static void webLoop()
{
  if (s_apActive) dns.processNextRequest();
  web.handleClient();
  if (s_reconnectAtMs && (int32_t)(millis() - s_reconnectAtMs) >= 0) { s_reconnectAtMs = 0; WiFi.disconnect(false, false); }
  if (s_restartAtMs && (int32_t)(millis() - s_restartAtMs) >= 0) ESP.restart();
}
