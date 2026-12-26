// T-Display-S3-Uhr für den Browser: übersetzt ESP32S3_TDisplayClock/render.h unverändert nach WebAssembly.
// Bauen: bash tools/build_s3_demo.sh, Ergebnis liegt in docs/display/ (die Übersichtsseite bindet es ein).
#include <stdint.h>
typedef uint8_t byte;
#include "render.h"

static s3::View view{0, 0, 0, 0};
static uint32_t rgba[s3::MAXPIX];

#define EXPORT(name) __attribute__((export_name(name)))
EXPORT("set") void set(int layout, int dial, int tint, int lang)
{
  if (tint != view.tint || !s3::LUT24[255]) s3::buildLut(tint);
  view = {layout, dial, tint, lang};
}
EXPORT("render") uint32_t *render(int Y, int M, int D, int h, int m, int s)
{
  s3::renderClock(view, Y, M, D, h, m, s, nullptr);
  for (int i = 0; i < s3::W * s3::H; i++) {
    const uint32_t c = s3::LUT24[s3::I[i]];
    rgba[i] = 0xFF000000u | (c & 0xFF) << 16 | (c & 0xFF00) | c >> 16;
  }
  return rgba;
}
