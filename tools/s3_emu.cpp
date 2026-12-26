// T-Display-S3-Uhr für den Browser: übersetzt ESP32S3_TDisplayClock/render.h unverändert nach WebAssembly.
// Bauen: bash tools/build_s3_demo.sh, Ergebnis liegt in docs/display/ (die Übersichtsseite bindet es ein).
#include <stdint.h>
typedef uint8_t byte;
#include "render.h"

static s3::View view{0, 0, 0, 0};
static uint32_t rgba[s3::MAXPIX];

#define EXPORT(name) __attribute__((export_name(name)))
EXPORT("setup") void setup(int lang) { view.lang = lang; s3::buildLut(view.tint); }
EXPORT("press") void press(int key, int isLong)   // key: 0 = BOOT, 1 = KEY, wie im Sketch (Drehen macht die Seite)
{
  if (key && !isLong) view.layout = (view.layout + 1) % 3;
  if (key && isLong) view.dial = (view.dial + 1) % s3::DIAL_COUNT;
  if (!key && !isLong) { view.tint = (view.tint + 1) % s3::TINT_COUNT; s3::buildLut(view.tint); }
}
EXPORT("layout") int layout() { return view.layout; }
EXPORT("render") uint32_t *render(int Y, int M, int D, int h, int m, int s)
{
  s3::renderClock(view, Y, M, D, h, m, s, nullptr);
  for (int i = 0; i < s3::W * s3::H; i++) {
    const uint32_t c = s3::LUT24[s3::I[i]];
    rgba[i] = 0xFF000000u | (c & 0xFF) << 16 | (c & 0xFF00) | c >> 16;
  }
  return rgba;
}
