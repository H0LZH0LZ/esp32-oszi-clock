// =============================================================================
// ESP32 Oscilloscope Clock v2.0 – WLAN: Verbindung, Protokoll, mDNS mit freiem Namen, Setup-WLAN
// Teil des Sketches: Die Arduino-IDE hängt alle .ino-Dateien des Ordners in
// alphabetischer Reihenfolge an die Hauptdatei an (ein gemeinsames Programm).
// Deshalb die Buchstaben am Anfang der Dateinamen – sie legen die Reihenfolge fest.
// =============================================================================

//*****************************************************************************
// WLAN (Core 0)
//*****************************************************************************

// ---- Im Webinterface gespeicherte WLANs ---------------------------------------
// WLANs werden ausschließlich im Webinterface eingetragen (bis zu
// WEB_MAX_NETWORKS Netze). Sie liegen im Flash (NVS, Namensraum "scopeclock",
// Schlüssel netn, net_s0…, net_p0…) und bleiben auch nach einem Update erhalten.
static StoredNet    s_webNets[WEB_MAX_NETWORKS];
static volatile int s_webNetCount = 0;   // gültige Einträge in s_webNets (erst Eintrag füllen, dann erhöhen)
static bool         s_apActive    = false; // Setup-WLAN offen (siehe webApManage)
static char         s_apPass[64]  = "";    // Passwort des Setup-WLANs (NVS "appw"), leer = offen; das OLED zeigt es an

// Abstimmung zwischen wifiTask und Webserver (beide auf Core 0):
//   s_multiCount   so viele Einträge aus s_webNets kennt WiFiMulti schon. Neue Netze
//                  trägt NUR der wifiTask ein – WiFiMulti ist nicht threadsicher, und
//                  addAP() aus dem Webserver während wifiMulti.run() könnte abstürzen.
//   s_multiBusy    wifiTask sucht/verbindet gerade (wifiMulti.run läuft)
//   s_webScanUntil Webinterface sucht Netze: wifiTask pausiert bis dahin, sonst würde
//                  seine eigene Suche die Ergebnisse der Seite löschen
static int               s_multiCount   = 0;
static volatile bool     s_multiBusy    = false;
static volatile uint32_t s_webScanUntil = 0;

// Im Webinterface gespeicherte WLANs aus dem NVS laden
static void webNetsLoad()
{
  Preferences p;
  s_webNetCount = 0;
  if (!p.begin("scopeclock", true)) return;
  const int n = p.getUChar("netn", 0);
  if (p.isKey("appw")) p.getString("appw", s_apPass, sizeof(s_apPass));
  for (int i = 0; i < n && i < WEB_MAX_NETWORKS; i++) {
    char k[12];
    snprintf(k, sizeof(k), "net_s%d", i); p.getString(k, s_webNets[s_webNetCount].ssid, sizeof(s_webNets[0].ssid));
    snprintf(k, sizeof(k), "net_p%d", i); p.getString(k, s_webNets[s_webNetCount].pw,   sizeof(s_webNets[0].pw));
    if (s_webNets[s_webNetCount].ssid[0]) s_webNetCount = s_webNetCount + 1;
  }
  p.end();
}

// Im Webinterface gespeicherte WLANs ins NVS schreiben
static void webNetsSave()
{
  Preferences p;
  if (!p.begin("scopeclock", false)) return;
  for (int i = 0; i < WEB_MAX_NETWORKS; i++) {
    char k[12];
    snprintf(k, sizeof(k), "net_s%d", i);
    if (i < s_webNetCount) p.putString(k, s_webNets[i].ssid); else p.remove(k);
    snprintf(k, sizeof(k), "net_p%d", i);
    if (i < s_webNetCount) p.putString(k, s_webNets[i].pw);   else p.remove(k);
  }
  p.putUChar("netn", (uint8_t)s_webNetCount);
  p.end();
}

// true, sobald mindestens ein WLAN im Webinterface eingetragen ist
static bool wifiConfigured() { return s_webNetCount > 0; }

// Hält die WLAN-Verbindung. Läuft als eigener Task, weil WiFiMulti::run()
// zuerst einen Scan macht und dabei mehrere Sekunden blockiert – im uiTask
// würde das OLED so lange stehen bleiben.
// Ablauf: neue Netze bei WiFiMulti eintragen → nicht verbunden: alle Netze
// scannen → mit dem stärksten bekannten verbinden (max. 10 s) → alle 2 s
// Verbindung prüfen. Ohne bekanntes Netz wartet der Task, bis im Webinterface
// eins eingetragen wird.
// Ist jemand mit dem Setup-WLAN verbunden, wird nur alle 60 s ein Versuch
// gemacht: Jeder Versuch wechselt kurz den Funkkanal und kann das Handy aus dem
// Setup-WLAN werfen.
static void wifiTask(void *)
{
  uint32_t lastTry = 0;
  for (;;) {
    while (s_multiCount < s_webNetCount) {               // neu eingetragene Netze übernehmen
      wifiMulti.addAP(s_webNets[s_multiCount].ssid, s_webNets[s_multiCount].pw);
      s_multiCount++;
    }
    const uint32_t now = millis();
    const bool webScan  = (int32_t)(s_webScanUntil - now) > 0;
    const bool apGuests = s_apActive && WiFi.softAPgetStationNum() > 0;
    if (wifiConfigured() && WiFi.status() != WL_CONNECTED && !webScan &&
        (!apGuests || lastTry == 0 || now - lastTry >= 60000UL)) {
      s_multiBusy = true;
      wifiMulti.run(10000);
      s_multiBusy = false;
      lastTry = millis();
    }
    vTaskDelay(pdMS_TO_TICKS(2000));
  }
}

static void webStart();                     // siehe Abschnitt "Webinterface"
static void oledSetFlip(bool flip);         // siehe Abschnitt "OLED"

// Initialisiert WLAN, NTP und das Webinterface. Muss vom uiTask (Core 0) aus
// aufgerufen werden: Der WLAN-Treiber legt seine Interrupts auf dem
// aufrufenden Kern an, und sie sollen den Zeichenpfad auf Core 1 nicht stören.
static volatile uint8_t s_discReason = 0;   // Grund der letzten WLAN-Trennung (wifi_err_reason_t), 0 = unbekannt

static void wifiStart()
{
  // Grund jeder Trennung merken – erscheint im Protokoll bei „Verbindung verloren“
  WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t info) { s_discReason = info.wifi_sta_disconnected.reason; },
               ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  WiFi.mode(WIFI_STA);                 // Client; das Setup-WLAN kommt bei Bedarf dazu
  WiFi.setSleep(s_wifiPs);             // Standard: kein Modem-Stromsparen – stabilere Verbindung (weniger BEACON_TIMEOUT), ca. 0,1 W mehr
  WiFi.setHostname(s_host);            // Name in der Geräteliste des Routers (Einstellungen → System)

  // Gespeicherte Netze laden (bei WiFiMulti trägt sie der wifiTask ein)
  webNetsLoad();
  for (int i = 0; i < s_webNetCount; i++) {
    logMsg(tr("[WiFi] bekanntes Netz: \"%s\"", "[WiFi] known network: \"%s\""), s_webNets[i].ssid);   // Passwort wird nie ausgegeben
  }
  if (!wifiConfigured())
    logMsg(tr("[WiFi] noch kein WLAN eingetragen – Einrichtung ueber das Setup-WLAN \"%s\"", "[WiFi] no network configured yet – set up via the setup network \"%s\""), WEB_SETUP_AP_SSID);

  // NTP: configTzTime() setzt die Zeitzone (inkl. Sommerzeitregel) und startet
  // den SNTP-Client im Hintergrund. Er wartet selbstständig, bis das WLAN steht,
  // und synchronisiert danach alle NTP_SYNC_INTERVAL_MS erneut.
  sntp_set_time_sync_notification_cb(onNtpSync);
  sntp_set_sync_interval(NTP_SYNC_INTERVAL_MS);
  configTzTime(s_tz, s_ntpServer, NTP_SERVER_2, NTP_SERVER_3);

  xTaskCreatePinnedToCore(wifiTask, "wifi", 4096, nullptr, 1, &wifiTaskHandle, UI_CORE);
  webStart();
}

// true, wenn der letzte NTP-Abgleich länger als 2 Intervalle zurückliegt
static bool ntpOverdue()
{
  return g_ntpSynced && time(nullptr) - lastSyncEpoch() > (time_t)(2 * NTP_SYNC_INTERVAL_MS / 1000UL);
}

// mDNS – mehrere Uhren im selben WLAN:
//   - Jede Uhr heißt <name>-1, <name>-2 … (<name> = Gerätename, Standard scope-clock). Die Nummer
//     wird gespeichert (NVS "mdnsn") und bleibt gleich; ist sie belegt, nimmt die Uhr die nächste freie.
//   - Die Uhren finden sich über den Dienst _scopeclock._tcp (TXT: n = Nummer, base = Gerätename).
//   - Die Uhr mit der kleinsten Nummer meldet sich zusätzlich unter <name>.local (zweiter mDNS-Name).
//     Dort zeigt sie eine Übersicht aller Uhren mit Links – bei nur einer Uhr direkt das Webinterface.
//     Fällt sie weg, übernimmt nach spätestens 30 s die Uhr mit der nächsten Nummer.
// Alles läuft in einer eigenen Task auf Core 0 (Abfragen dauern je 1–3 s, das UI läuft weiter).
struct ClockEntry { char name[40]; uint32_t ip; uint8_t n; bool self; };
static const int     MAX_CLOCKS      = 9;
static ClockEntry    s_clocks[MAX_CLOCKS];               // zuletzt gefundene Uhren (die eigene zuerst)
static int           s_clockCount    = 0;
static portMUX_TYPE  s_clockMux      = portMUX_INITIALIZER_UNLOCKED;
static char          s_mdnsName[40]  = "";                // eigener Name ohne .local ("" = noch keiner)
static char          s_mdnsBase[33]  = "";                // Übersichtsname ohne .local (= Gerätename)
static uint8_t       s_mdnsN         = 0;                 // eigene Nummer (0 = keine frei)
static volatile bool s_mdnsAlias     = false;             // meldet sich zusätzlich unter <Gerätename>.local
static uint32_t      s_aliasIp       = 0;
static volatile bool s_mdnsRunning   = false;             // Task läuft
static volatile bool s_mdnsAgain     = false;             // Name neu wählen (Gerätename geändert, Konflikt)

// Übersichtsnamen (<Gerätename>.local) an- bzw. abmelden
static void mdnsAlias(bool on, uint32_t ip)
{
  if (on) {
    mdns_ip_addr_t a = {};
    a.addr.type = ESP_IPADDR_TYPE_V4;
    a.addr.u_addr.ip4.addr = ip;
    const esp_err_t e = s_mdnsAlias ? mdns_delegate_hostname_set_address(s_mdnsBase, &a)
                                    : mdns_delegate_hostname_add(s_mdnsBase, &a);
    if (e != ESP_OK) return;
    if (!s_mdnsAlias) logMsg(tr("[Web] Uebersicht aller Uhren: http://%s.local", "[Web] overview of all clocks: http://%s.local"), s_mdnsBase);
    s_mdnsAlias = true; s_aliasIp = ip;
  } else if (s_mdnsAlias) {
    mdns_delegate_hostname_remove(s_mdnsBase);
    s_mdnsAlias = false;
    logMsg(tr("[Web] %s.local an die Uhr mit der kleineren Nummer abgegeben", "[Web] %s.local handed over to the clock with the lower number"), s_mdnsBase);
  }
}

// Eigenen Namen <Gerätename>-<Nummer> wählen und mDNS damit starten
static bool mdnsPickName(uint8_t avoid)
{
  strlcpy(s_mdnsBase, s_host, sizeof(s_mdnsBase));
  uint8_t mac[6];
  WiFi.macAddress(mac);
  char name[40];
  snprintf(name, sizeof(name), "%s-%02x%02x%02x", s_mdnsBase, mac[3], mac[4], mac[5]);   // sicher freier Hilfsname
  s_mdnsAlias = false;                                   // MDNS.end() meldet auch den Übersichtsnamen ab
  MDNS.end();
  if (!MDNS.begin(name)) return false;
  vTaskDelay(pdMS_TO_TICKS(esp_random() % 2000));        // zwei Uhren gleichzeitig eingeschaltet: nicht gleichzeitig suchen
  const IPAddress me = WiFi.localIP();
  Preferences p;
  uint8_t saved = 0;
  if (p.begin("scopeclock", true)) { saved = p.getUChar("mdnsn", 0); p.end(); }
  uint8_t pick = 0;
  for (int k = 0; k <= MAX_CLOCKS && !pick; k++) {      // zuerst die gespeicherte Nummer, dann 1 … 9
    const int n = k == 0 ? saved : k;
    if (n < 1 || n > MAX_CLOCKS || n == avoid) continue;
    char cand[40];
    snprintf(cand, sizeof(cand), "%s-%d", s_mdnsBase, n);
    const IPAddress ip = MDNS.queryHost(cand, 1500);
    if (ip == IPAddress() || ip == me) pick = n;
    else logMsg(tr("[Web] Name \"%s\" ist im Netz schon vergeben (%s)", "[Web] name \"%s\" is already taken on the network (%s)"),
                cand, ip.toString().c_str());
  }
  if (pick) snprintf(name, sizeof(name), "%s-%d", s_mdnsBase, pick);
  MDNS.end();
  if (!MDNS.begin(name)) return false;
  MDNS.addService("http", "tcp", 80);
  MDNS.addService("scopeclock", "tcp", 80);
  MDNS.addServiceTxt("scopeclock", "tcp", "n", String(pick));
  MDNS.addServiceTxt("scopeclock", "tcp", "base", String(s_mdnsBase));
  MDNS.addServiceTxt("scopeclock", "tcp", "fw", String(FW_VERSION));
  strlcpy(s_mdnsName, name, sizeof(s_mdnsName));
  s_mdnsN = pick;
  if (pick && pick != saved && p.begin("scopeclock", false)) { p.putUChar("mdnsn", pick); p.end(); }
  logMsg(tr("[Web] erreichbar unter http://%s.local und http://%s", "[Web] reachable at http://%s.local and http://%s"),
         name, me.toString().c_str());
  return true;
}

// Andere Uhren suchen, Liste aktualisieren, Übersichtsnamen an die Uhr mit der kleinsten Nummer
static void mdnsRefresh()
{
  const IPAddress me = WiFi.localIP();
  ClockEntry list[MAX_CLOCKS];
  int cnt = 0;
  strlcpy(list[0].name, s_mdnsName, sizeof(list[0].name));
  list[0].ip = (uint32_t)me; list[0].n = s_mdnsN; list[0].self = true; cnt = 1;
  uint8_t minN = s_mdnsN ? s_mdnsN : 255;
  uint8_t clash = 0;
  const int found = MDNS.queryService("scopeclock", "tcp");
  for (int i = 0; i < found && cnt < MAX_CLOCKS; i++) {
    const IPAddress ip = MDNS.address(i);
    if (ip == IPAddress() || ip == me) continue;
    const uint8_t n = (uint8_t)MDNS.txt(i, "n").toInt();
    ClockEntry &e = list[cnt++];
    strlcpy(e.name, MDNS.hostname(i).c_str(), sizeof(e.name));
    e.ip = (uint32_t)ip; e.n = n; e.self = false;
    if (MDNS.txt(i, "base") == s_mdnsBase && n) {
      if (n < minN) minN = n;
      if (n == s_mdnsN && (uint32_t)ip < (uint32_t)me) clash = n;   // gleiche Nummer: die Uhr mit der größeren Adresse weicht aus
    }
  }
  portENTER_CRITICAL(&s_clockMux);
  memcpy(s_clocks, list, sizeof(ClockEntry) * cnt);
  s_clockCount = cnt;
  portEXIT_CRITICAL(&s_clockMux);
  if (clash) {                                           // Nummer doppelt (z.B. gleichzeitig eingeschaltet): neu wählen
    logMsg(tr("[Web] Nummer %u doppelt vergeben – waehle neu", "[Web] number %u used twice – choosing again"), (unsigned)clash);
    mdnsPickName(clash);
    return;
  }
  const bool want = s_mdnsN && s_mdnsN == minN;
  if (want && !s_mdnsAlias) {
    const IPAddress h = MDNS.queryHost(s_mdnsBase, 1500);   // Name frei? (ältere Firmware meldet sich selbst darunter)
    if (h == IPAddress() || h == me) mdnsAlias(true, (uint32_t)me);
  } else if (want && (uint32_t)me != s_aliasIp) {
    mdnsAlias(true, (uint32_t)me);                       // neue IP-Adresse: Übersichtsnamen nachführen
  } else if (!want) {
    mdnsAlias(false, 0);
  }
}

static void mdnsTask(void *)
{
  bool named = false;
  uint32_t last = 0;
  for (;;) {
    if (WiFi.status() == WL_CONNECTED) {
      if (!named || s_mdnsAgain) { s_mdnsAgain = false; named = mdnsPickName(0); last = 0; }
      if (named && (last == 0 || millis() - last >= 30000UL)) { mdnsRefresh(); last = millis() | 1; }
    }
    vTaskDelay(pdMS_TO_TICKS(500));
  }
}

static void mdnsStart()
{
  if (s_mdnsRunning) { s_mdnsAgain = true; return; }    // Gerätename geändert: Name neu wählen
  s_mdnsRunning = true;
  if (xTaskCreatePinnedToCore(mdnsTask, "mdns", 6144, nullptr, 1, nullptr, 0) != pdPASS) s_mdnsRunning = false;
}

// Schreibt Statusänderungen ins Log (aufgerufen 1× pro Sekunde):
//  - WLAN verbunden (mit SSID, IP, Signal) / Verbindung verloren
//  - beim ersten Verbinden: mDNS mit freiem Namen starten (mdnsStart)
//  - jede NTP-Synchronisierung mit Datum und Uhrzeit
//  - einmalige Warnung, wenn der letzte Sync länger als 2 Intervalle her ist
static void wifiLogChanges()
{
  static wl_status_t last = WL_IDLE_STATUS;
  static time_t lastLoggedSync = 0;
  static bool   overdueLogged  = false;
  static bool   mdnsStarted    = false;

  wl_status_t st = WiFi.status();
  if (st != last) {
    if (st == WL_CONNECTED) {
      logMsg(tr("[WiFi] verbunden mit \"%s\", IP %s, RSSI %d dBm", "[WiFi] connected to \"%s\", IP %s, RSSI %d dBm"),
             WiFi.SSID().c_str(), WiFi.localIP().toString().c_str(), WiFi.RSSI());
      if (!mdnsStarted) { mdnsStarted = true; mdnsStart(); }
    } else if (last == WL_CONNECTED) {
      const uint8_t r = s_discReason;
      logMsg(tr("[WiFi] Verbindung verloren (Grund %u: %s) – versuche erneut", "[WiFi] connection lost (reason %u: %s) – retrying"),
             (unsigned)r, WiFi.disconnectReasonName((wifi_err_reason_t)r));
    }
    last = st;
  }

  // Neuer Sync erkannt = Zeitstempel hat sich seit der letzten Ausgabe geändert
  const time_t syncEpoch = lastSyncEpoch();
  if (g_ntpSynced && syncEpoch != lastLoggedSync) {
    if (s_dstForced >= 0) applyDstOverride(-1);         // Zeitserver da: wieder automatische Sommerzeit
    struct tm st;
    localtime_r(&syncEpoch, &st);
    logMsg("[NTP] Sync %02d.%02d.%04d %02d:%02d:%02d",
           st.tm_mday, st.tm_mon + 1, st.tm_year + 1900, st.tm_hour, st.tm_min, st.tm_sec);
    if (s_rtcEnabled && !rtcSetFromSystem()) logMsg("%s", tr("[RTC] Nachstellen fehlgeschlagen", "[RTC] update failed"));
    lastLoggedSync = syncEpoch;
    overdueLogged  = false;
  }

  // Überfällig? (z.B. WLAN dauerhaft weg oder NTP-Server nicht erreichbar)
  if (!overdueLogged && ntpOverdue()) {
    logMsg(tr("[NTP] Warnung: letzter Sync liegt mehr als 2 Intervalle zurueck", "[NTP] warning: last sync is more than 2 intervals ago"));
    overdueLogged = true;
  }
}
