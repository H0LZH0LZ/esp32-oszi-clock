// Protokoll: die letzten Meldungen im Speicher, für Einstellungsseite und serielle Konsole.
// Darf von beiden Kernen aus benutzt werden. Nie Passwörter hineinschreiben.
#pragma once
#include <Arduino.h>

namespace logbook {
void begin();
void add(const char* format, ...) __attribute__((format(printf, 1, 2)));
String text();          // älteste Zeile zuerst
}
