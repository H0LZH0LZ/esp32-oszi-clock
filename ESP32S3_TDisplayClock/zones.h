// ERZEUGT von tools/make_zones.py, nicht von Hand ändern. Zeitzonen mit Sommerzeit-Regel (POSIX).
// Gespeichert wird die Nummer, darum bleibt die Reihenfolge fest: neue Zonen nur hinten anfügen.
#pragma once
#include <stdint.h>

struct Zone {
  const char* id;
  const char* de;
  const char* en;
  const char* rule;
  int16_t january, july;   // Abstand zu UTC in Minuten
};

static const Zone ZONES[] = {
  {"Europe/Berlin", "Berlin, Wien, Zürich, Paris, Rom", "Berlin, Paris, Rome, Madrid", "CET-1CEST,M3.5.0,M10.5.0/3", 60, 120},
  {"Europe/London", "London, Dublin, Lissabon", "London, Dublin, Lisbon", "GMT0BST,M3.5.0/1,M10.5.0", 0, 60},
  {"Europe/Athens", "Athen, Helsinki, Kiew", "Athens, Helsinki, Kyiv", "EET-2EEST,M3.5.0/3,M10.5.0/4", 120, 180},
  {"Europe/Istanbul", "Istanbul, Moskau, Riad, Nairobi", "Istanbul, Moscow, Riyadh, Nairobi", "STD-3", 180, 180},
  {"Etc/UTC", "UTC (Weltzeit)", "UTC", "UTC0", 0, 0},
  {"America/New_York", "New York, Toronto", "New York, Toronto", "EST5EDT,M3.2.0,M11.1.0", -300, -240},
  {"America/Chicago", "Chicago, Dallas", "Chicago, Dallas", "CST6CDT,M3.2.0,M11.1.0", -360, -300},
  {"America/Denver", "Denver, Calgary", "Denver, Calgary", "MST7MDT,M3.2.0,M11.1.0", -420, -360},
  {"America/Phoenix", "Phoenix", "Phoenix", "MST7", -420, -420},
  {"America/Los_Angeles", "Los Angeles, Vancouver", "Los Angeles, Vancouver", "PST8PDT,M3.2.0,M11.1.0", -480, -420},
  {"America/Anchorage", "Anchorage", "Anchorage", "AKST9AKDT,M3.2.0,M11.1.0", -540, -480},
  {"Pacific/Honolulu", "Honolulu", "Honolulu", "HST10", -600, -600},
  {"America/Halifax", "Halifax", "Halifax", "AST4ADT,M3.2.0,M11.1.0", -240, -180},
  {"America/St_Johns", "Neufundland", "Newfoundland", "NST3:30NDT,M3.2.0,M11.1.0", -210, -150},
  {"America/Mexico_City", "Mexiko-Stadt", "Mexico City", "CST6", -360, -360},
  {"America/Bogota", "Bogotá, Lima", "Bogotá, Lima", "STD5", -300, -300},
  {"America/Santiago", "Santiago de Chile", "Santiago", "STD4DST,M9.1.6/24,M4.1.6/24", -180, -240},
  {"America/Sao_Paulo", "São Paulo, Buenos Aires", "São Paulo, Buenos Aires", "STD3", -180, -180},
  {"Africa/Lagos", "Lagos, Algier", "Lagos, Algiers", "WAT-1", 60, 60},
  {"Africa/Cairo", "Kairo", "Cairo", "EET-2EEST,M4.5.5/0,M10.5.4/24", 120, 180},
  {"Africa/Johannesburg", "Johannesburg", "Johannesburg", "SAST-2", 120, 120},
  {"Asia/Jerusalem", "Jerusalem", "Jerusalem", "IST-2IDT,M3.4.4/26,M10.5.0", 120, 180},
  {"Asia/Tehran", "Teheran", "Tehran", "STD-3:30", 210, 210},
  {"Asia/Dubai", "Dubai", "Dubai", "STD-4", 240, 240},
  {"Asia/Karachi", "Karatschi, Taschkent", "Karachi, Tashkent", "PKT-5", 300, 300},
  {"Asia/Kolkata", "Delhi, Mumbai", "Delhi, Mumbai", "IST-5:30", 330, 330},
  {"Asia/Kathmandu", "Kathmandu", "Kathmandu", "STD-5:45", 345, 345},
  {"Asia/Dhaka", "Dhaka", "Dhaka", "STD-6", 360, 360},
  {"Asia/Bangkok", "Bangkok, Jakarta, Hanoi", "Bangkok, Jakarta, Hanoi", "STD-7", 420, 420},
  {"Asia/Shanghai", "Peking, Singapur, Perth", "Beijing, Singapore, Perth", "CST-8", 480, 480},
  {"Asia/Tokyo", "Tokio, Seoul", "Tokyo, Seoul", "JST-9", 540, 540},
  {"Australia/Adelaide", "Adelaide", "Adelaide", "ACST-9:30ACDT,M10.1.0,M4.1.0/3", 630, 570},
  {"Australia/Brisbane", "Brisbane", "Brisbane", "AEST-10", 600, 600},
  {"Australia/Sydney", "Sydney, Melbourne", "Sydney, Melbourne", "AEST-10AEDT,M10.1.0,M4.1.0/3", 660, 600},
  {"Pacific/Auckland", "Auckland", "Auckland", "NZST-12NZDT,M9.5.0,M4.1.0/3", 780, 720},
};
static constexpr int ZONE_COUNT = sizeof(ZONES) / sizeof(ZONES[0]);
