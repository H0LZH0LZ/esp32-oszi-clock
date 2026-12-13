// Zustand eines Tasters (eigene Datei, damit die automatisch erzeugten Funktionsprototypen
// der Arduino-IDE den Typ schon kennen)
#pragma once
#include <stdint.h>
struct Key { uint8_t pin; uint32_t down; bool longDone; };
