// =============================================================================
// ESP32S3 T-Display Clock – Zeichnen der Anzeige (ohne Hardware-Abhängigkeiten)
//
// Gezeichnet wird in einen Helligkeitspuffer I[] (1 Byte je Pixel, 0 = dunkel, 255 = volle
// Spur). Erst beim Senden ans Display wandelt eine Farbtabelle (LUT) jeden Wert in die Farbe
// der gewählten Leuchtfarbe um – so leuchten Linien, Ziffern und Text wie die Spur am
// Oszilloskop: kräftiger Kern, schwacher Schein in der Halo-Farbe.
//
// Dieselbe Datei wird am PC von tools/s3_preview.cpp übersetzt; die Vorschaubilder entstehen
// also aus genau diesem Code.
// =============================================================================
#pragma once
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include "s3font.h"
#include "DataTable.h"     // Vektordaten der Oszilloskop-Uhr (Zifferblätter, Ziffern, Zeiger)

namespace s3 {

// ---- Puffer ---------------------------------------------------------------------
static const int MAXPIX = 320 * 170;
static uint8_t I[MAXPIX];        // Helligkeit je Pixel, Zeilen von oben nach unten
static int W = 320, H = 170;     // aktuelles Format (quer 320 × 170, hoch 170 × 320)

static inline void put(int x, int y, int v)
{
  if ((unsigned)x >= (unsigned)W || (unsigned)y >= (unsigned)H) return;
  if (v > 255) v = 255;
  uint8_t &p = I[y * W + x];
  if (v > p) p = (uint8_t)v;     // Maximum statt Summe: Kreuzungen werden nicht überhell
}

// ---- Farben ------------------------------------------------------------------------
// Wie die Leuchtfarben des Webinterfaces (dunkles Design): Spur und Leuchtschein
struct Tint { uint32_t trace, halo; const char *de, *en; };
static const Tint TINTS[] = {
  {0xb6ffc4, 0x3dff6a, "Grün",    "Green"},
  {0x9dffe0, 0x1fe3a8, "Smaragd", "Emerald"},
  {0xe4fff0, 0x8affc0, "Mint",    "Mint"},
  {0xf2f2f2, 0xffffff, "Grau",    "Grey"},
  {0x7dff3a, 0x39ff14, "Neon",    "Neon"},
};
static const int TINT_COUNT = sizeof(TINTS) / sizeof(TINTS[0]);
static const uint32_t BG = 0x050805;   // Schirmfarbe
static uint16_t LUT[256];              // Helligkeit → RGB565
static uint32_t LUT24[256];            // dasselbe als 0xRRGGBB (für die PC-Vorschau)

static void buildLut(int tint)
{
  const Tint &t = TINTS[tint % TINT_COUNT];
  for (int i = 0; i < 256; i++) {
    uint32_t c = 0;
    for (int sh = 16; sh >= 0; sh -= 8) {
      const float bg = (BG >> sh) & 255, ha = (t.halo >> sh) & 255, tr = (t.trace >> sh) & 255;
      const float mid = bg + (ha - bg) * 0.5f;                     // Leuchtschein höchstens halb so hell wie die Halo-Farbe
      float v = i <= 96 ? bg + (mid - bg) * (i / 96.0f)            // 0–96: Schein
                        : mid + (tr - mid) * ((i - 96) / 159.0f);  // 97–255: Kern der Spur
      c |= (uint32_t)(v + 0.5f) << sh;
    }
    LUT24[i] = c;
    LUT[i] = (uint16_t)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F));
  }
}

// ---- Linien mit Leuchtschein -------------------------------------------------------
struct Pen { float rc; float sigma; int core; int glow; };   // Kernradius, Breite des Scheins, Helligkeiten
static const Pen PEN_DIAL = {0.65f, 1.8f, 255, 52};
static const Pen PEN_HAND = {0.7f, 1.8f, 235, 48};

static void line(float x0, float y0, float x1, float y1, const Pen &p)
{
  const float R = p.rc + 3.0f * p.sigma + 1.0f;
  int xa = (int)floorf((x0 < x1 ? x0 : x1) - R), xb = (int)ceilf((x0 > x1 ? x0 : x1) + R);
  int ya = (int)floorf((y0 < y1 ? y0 : y1) - R), yb = (int)ceilf((y0 > y1 ? y0 : y1) + R);
  if (xa < 0) xa = 0;
  if (ya < 0) ya = 0;
  if (xb > W - 1) xb = W - 1;
  if (yb > H - 1) yb = H - 1;
  // Leuchtschein als Tabelle über den quadrierten Abstand (64 Stufen bis R²)
  static float lastS = -1, lastR = 0; static uint8_t glowLut[65]; static int lastG = -1;
  if (p.sigma != lastS || R != lastR || p.glow != lastG) {
    for (int k = 0; k <= 64; k++) {
      const float d2 = k * (R * R) / 64.0f;
      glowLut[k] = (uint8_t)(p.glow * expf(-d2 / (2.0f * p.sigma * p.sigma)));
    }
    lastS = p.sigma; lastR = R; lastG = p.glow;
  }
  const float dx = x1 - x0, dy = y1 - y0, L2 = dx * dx + dy * dy, kR = 64.0f / (R * R);
  for (int y = ya; y <= yb; y++)
    for (int x = xa; x <= xb; x++) {
      float t = L2 > 0 ? ((x - x0) * dx + (y - y0) * dy) / L2 : 0;
      if (t < 0) t = 0; else if (t > 1) t = 1;
      const float ex = x0 + t * dx - x, ey = y0 + t * dy - y, d2 = ex * ex + ey * ey;
      if (d2 >= R * R) continue;
      int v = glowLut[(int)(d2 * kR)];
      const float c = p.rc + 0.5f - sqrtf(d2);                 // Kern mit Kantenglättung
      if (c > 0) { const int cv = c >= 1 ? p.core : (int)(p.core * c); if (cv > v) v = cv; }
      if (v) put(x, y, v);
    }
}

static void hline(int x0, int x1, int y, int v) { for (int x = x0; x <= x1; x++) put(x, y, v); }
static void vline(int x, int y0, int y1, int v) { for (int y = y0; y <= y1; y++) put(x, y, v); }

// ---- Zifferblatt aus den Vektortabellen ------------------------------------------------
struct Box { float ox, oy, s; };       // Lage und Kantenlänge des Zifferblatts in Pixeln
static inline float MX(const Box &b, int x) { return b.ox + (x + 0.5f) * b.s / 256.0f; }
static inline float MY(const Box &b, int y) { return b.oy + (255.5f - y) * b.s / 256.0f; }

// Linienzüge einer Tabelle: Punkte (x, y), sep trennt Linienzüge, 0xFF beendet
static void table(const uint8_t *t, int n, uint8_t sep, const Box &b, const Pen &p)
{
  int px = -1, py = 0;
  for (int i = 0; i < n;) {
    if (t[i] == 0xFF) break;
    if (t[i] == sep) { px = -1; i++; continue; }
    if (i + 1 >= n) break;
    const int x = t[i], y = t[i + 1];
    i += 2;
    if (px >= 0) line(MX(b, px), MY(b, py), MX(b, x), MY(b, y), p);
    else if (i >= n || t[i] == sep || t[i] == 0xFF) line(MX(b, x), MY(b, y), MX(b, x), MY(b, y), p);   // Einzelpunkt
    px = x; py = y;
  }
}

static void grid(const Box &b, int v)        // Raster 8 × 8 wie am Oszilloskop
{
  for (int i = 1; i < 8; i++) {
    const int gx = (int)(b.ox + i * b.s / 8), gy = (int)(b.oy + i * b.s / 8);
    vline(gx, (int)b.oy, (int)(b.oy + b.s), v);
    hline((int)b.ox, (int)(b.ox + b.s), gy, v);
  }
}

static const char *const DIAL_DE[] = {"Ziffern 1–12", "Ziffern 12 · 3 · 6 · 9", "Römisch I–XII", "Römisch XII · III · VI · IX", "Bahnhof"};
static const char *const DIAL_EN[] = {"Numerals 1–12", "Numerals 12 · 3 · 6 · 9", "Roman I–XII", "Roman XII · III · VI · IX", "Station"};
static const int DIAL_COUNT = 5;

static void dial(const Box &b, int style, int h, int m, int s, bool hands)
{
  grid(b, 20);
  table(DialData, sizeof(DialData), 0x00, b, PEN_DIAL);              // Minutenstriche
  switch (style) {
    case 4:  table(DialStation, sizeof(DialStation), 0x00, b, PEN_DIAL); break;
    case 1:  table(DialHours, sizeof(DialHours), 0x00, b, PEN_DIAL); table(DialDigitsMin, sizeof(DialDigitsMin), 0x00, b, PEN_DIAL); break;
    case 2:  table(DialHours, sizeof(DialHours), 0x00, b, PEN_DIAL); table(DialDigitsRoman, sizeof(DialDigitsRoman), 0x00, b, PEN_DIAL); break;
    case 3:  table(DialHours, sizeof(DialHours), 0x00, b, PEN_DIAL); table(DialDigitsRoman4, sizeof(DialDigitsRoman4), 0x00, b, PEN_DIAL); break;
    default: table(DialHours, sizeof(DialHours), 0x00, b, PEN_DIAL); table(DialDigits12, sizeof(DialDigits12), 0x00, b, PEN_DIAL); break;
  }
  if (!hands) return;
  table(HrPtrData + ((h % 12) * 5 + m / 12) * 9, 9, 0x00, b, PEN_HAND);   // Stunde = (h%12)*5 + m/12 wie am Oszilloskop
  table(MinPtrData + m * 9, 9, 0x00, b, PEN_HAND);
  table(SecPtrData + s * 5, 5, 0x00, b, PEN_DIAL);
}

// ---- Text ---------------------------------------------------------------------------
static int utf8(const char *&s)
{
  const uint8_t c = (uint8_t)*s++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0) { const int r = ((c & 0x1F) << 6) | (*s & 0x3F); if (*s) s++; return r; }
  if ((c & 0xF0) == 0xE0) { int r = (c & 0x0F) << 12; if (*s) r |= (*s++ & 0x3F) << 6; if (*s) r |= (*s++ & 0x3F); return r; }
  return '?';
}

static const S3Glyph *glyph(const S3Font &f, int cp)
{
  int lo = 0, hi = f.n - 1;
  while (lo <= hi) { const int mi = (lo + hi) / 2; if (f.g[mi].cp == cp) return &f.g[mi]; if (f.g[mi].cp < cp) lo = mi + 1; else hi = mi - 1; }
  return nullptr;
}

static int textWidth(const S3Font &f, const char *s)
{
  int w = 0;
  while (*s) { const S3Glyph *g = glyph(f, utf8(s)); if (g) w += g->adv; }
  return w;
}

// Text auf der Grundlinie y; align 0 = links ab x, 1 = mittig um x, 2 = rechts bis x
static void text(const S3Font &f, int x, int y, const char *s, int level = 255, int align = 0)
{
  if (align) x -= align == 1 ? textWidth(f, s) / 2 : textWidth(f, s);
  while (*s) {
    const S3Glyph *g = glyph(f, utf8(s));
    if (!g) continue;
    const uint8_t *bm = f.bits + g->off;
    for (int r = 0; r < g->h; r++)
      for (int c = 0; c < g->w; c++) {
        const int a = bm[r * g->w + c];
        if (a) put(x + g->xo + c, y + g->yo + r, a * level / 255);
      }
    x += g->adv;
  }
}

// ---- Kalender ----------------------------------------------------------------------------
static long daysFromCivil(int y, int m, int d)          // Tage seit 1970-01-01 (H. Hinnant)
{
  y -= m <= 2;
  const long era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (long)doe - 719468;
}
static int weekdayMon0(int y, int m, int d) { const long z = daysFromCivil(y, m, d); return (int)(((z + 3) % 7 + 7) % 7); }   // 0 = Montag
static int daysInMonth(int y, int m) { static const int D[] = {31,28,31,30,31,30,31,31,30,31,30,31}; return m == 2 && ((y % 4 == 0 && y % 100) || y % 400 == 0) ? 29 : D[m - 1]; }
static int isoWeek(int y, int m, int d)
{
  const long thu = daysFromCivil(y, m, d) - weekdayMon0(y, m, d) + 3;   // Donnerstag derselben Woche
  int yy = y; if (thu < daysFromCivil(y, 1, 1)) yy--; else if (thu >= daysFromCivil(y + 1, 1, 1)) yy++;
  return (int)((thu - daysFromCivil(yy, 1, 1)) / 7) + 1;
}

static const char *const MON_DE[] = {"Januar","Februar","März","April","Mai","Juni","Juli","August","September","Oktober","November","Dezember"};
static const char *const MON_EN[] = {"January","February","March","April","May","June","July","August","September","October","November","December"};

// Monatskalender mit Kalenderwochen; links oben (x, y), Zellbreite cw, Zeilenhöhe rh
static void calendar(int x, int y, int cw, int rh, int Y, int M, int D, int lang)
{
  char b[32];
  snprintf(b, sizeof b, "%s %d", lang ? MON_EN[M - 1] : MON_DE[M - 1], Y);
  text(F9, x + cw * 4, y + 7, b, 200, 1);
  static const char *const WD_DE[] = {"KW","Mo","Di","Mi","Do","Fr","Sa","So"};
  static const char *const WD_EN[] = {"Wk","Mo","Tu","We","Th","Fr","Sa","Su"};
  int by = y + 7 + rh + 1;
  for (int c = 0; c < 8; c++) text(F9, x + c * cw + cw / 2, by, lang ? WD_EN[c] : WD_DE[c], c ? 140 : 95, 1);
  vline(x + cw - 1, by - rh + 4, by + rh * 6 - 3, 45);           // Trennlinie hinter der Kalenderwoche
  const int first = weekdayMon0(Y, M, 1), n = daysInMonth(Y, M);
  int row = 0;
  for (int d = 1; d <= n; d++) {
    const int col = (first + d - 1) % 7 + 1;
    if (d == 1 || col == 1) {
      row++;
      snprintf(b, sizeof b, "%d", isoWeek(Y, M, d));
      text(F9, x + cw / 2, by + row * rh, b, 95, 1);
    }
    snprintf(b, sizeof b, "%d", d);
    const int cx = x + col * cw + cw / 2, cy = by + row * rh;
    text(F9, cx, cy, b, col >= 6 ? 175 : 235, 1);
    if (d == D) {                                                 // heute: dezenter Rahmen, ohne Leuchtschein
      const int x0 = cx - cw / 2 + 1, x1 = cx + cw / 2 - 2, y0 = cy - rh + 3, y1 = cy + 2;
      hline(x0 + 1, x1 - 1, y0, 70); hline(x0 + 1, x1 - 1, y1, 70);
      vline(x0, y0 + 1, y1 - 1, 70); vline(x1, y0 + 1, y1 - 1, 70);
    }
  }
}

// ---- Ansichten -------------------------------------------------------------------------
// layout: 0 = quer, 1 = quer mit Monatskalender, 2 = hoch
struct View { int layout, dial, tint, lang; };

static void timeText(char *b, int n, int h, int m, int s) { snprintf(b, n, "%02d:%02d:%02d", h, m, s); }
static void dateText(char *b, int n, int Y, int M, int D, int lang)
{
  if (lang) snprintf(b, n, "Week %d – %04d-%02d-%02d", isoWeek(Y, M, D), Y, M, D);
  else      snprintf(b, n, "KW %d – %02d.%02d.%04d", isoWeek(Y, M, D), D, M, Y);
}

static void setFormat(int layout) { if (layout == 2) { W = 170; H = 320; } else { W = 320; H = 170; } }

// Schrift der Datumszeile: das längere englische Datum passt nur in der kleineren
static const S3Font &dateFont(const char *s, int room) { return textWidth(F15, s) <= room ? F15 : F12; }

// Uhr zeichnen. note: kurzer Hinweis unten (z. B. „Farbe: Mint“) oder nullptr
static void renderClock(const View &v, int Y, int M, int D, int h, int m, int s, const char *note)
{
  setFormat(v.layout);
  memset(I, 0, (size_t)W * H);
  char tb[16], db[64];
  timeText(tb, sizeof tb, h, m, s);
  dateText(db, sizeof db, Y, M, D, v.lang);
  if (v.layout == 0) {
    dial({4, 4, 162}, v.dial, h, m, s, true);
    text(F34, 244, 84, tb, 255, 1);
    text(dateFont(db, 146), 244, 110, db, 230, 1);
    if (note) text(F12, 244, 160, note, 170, 1);
  } else if (v.layout == 1) {
    dial({6, 10, 150}, v.dial, h, m, s, true);
    text(F22, 240, 30, tb, 255, 1);
    text(F12, 240, 47, db, 230, 1);
    if (note) text(F12, 240, 160, note, 170, 1);
    else      calendar(240 - 72, 58, 18, 12, Y, M, D, v.lang);
  } else {
    dial({4, 38, 162}, v.dial, h, m, s, true);
    text(F30, 85, 250, tb, 255, 1);
    text(dateFont(db, 160), 85, 278, db, 230, 1);
    if (note) text(F12, 85, 308, note, 170, 1);
  }
}

// Meldung ohne Uhrzeit (Start, WLAN einrichten): Zifferblatt ohne Zeiger und bis zu vier Zeilen
static void renderMessage(const View &v, const char *const *lines, int n)
{
  setFormat(v.layout);
  memset(I, 0, (size_t)W * H);
  if (v.layout == 2) {
    dial({4, 38, 162}, v.dial, 0, 0, 0, false);
    for (int i = 0; i < n; i++) text(i ? F12 : dateFont(lines[i], 156), 85, 236 + i * 20, lines[i], i ? 210 : 255, 1);
  } else {
    dial({4, 4, 162}, v.dial, 0, 0, 0, false);
    for (int i = 0; i < n; i++) text(i ? F12 : dateFont(lines[i], 140), 244, 60 + i * 20, lines[i], i ? 210 : 255, 1);   // erste Zeile: zu breit → kleinere Schrift
  }
}

}  // namespace s3
