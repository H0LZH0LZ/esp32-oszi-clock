// WLAN: verbindet sich mit dem stärksten gespeicherten Netz (bis zu 8). Klappt keins, öffnet die Uhr
// das Setup-WLAN. Alles läuft neben der Anzeige her, nichts blockiert.
#pragma once
#include <Arduino.h>

namespace net {
constexpr int MAX_NETS = 8;

void begin();
void setEnglish(bool on);        // Sprache der Meldungen auf der seriellen Konsole
void loop(uint32_t now);

bool   online();                 // im Heimnetz
bool   apOn();                   // Setup-WLAN läuft
String apPass();                 // leer = offen
bool   setApPass(const String& pw);
void   openAp(uint32_t now);     // Setup-WLAN für 5 Minuten zusätzlich öffnen

int    count();
String ssid(int i);
bool   validNet(const String& ssid, const String& pw);
bool   add(const String& ssid, const String& pw);   // false = Liste voll
bool   remove(const String& ssid);
void   reconnect();
void   erase();                  // Netze und Passwort des Setup-WLANs vergessen, danach neu starten

struct Found { String ssid; int rssi; bool open; };
void         startScan();
bool         scanning();
int          foundCount();
const Found& found(int i);
}
