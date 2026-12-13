// Vorschau der T-Display-S3-Anzeige am PC: übersetzt ESP32S3_TDisplayClock/render.h unverändert
// und schreibt die Ansichten als PPM-Bilder (Farbe wie am Display).
//
//   g++ -O2 -std=c++17 -I ESP32S3_TDisplayClock tools/s3_preview.cpp -o s3_preview
//   ./s3_preview <Ausgabeordner> [layout dial tint lang]
#include <stdint.h>
typedef uint8_t byte;
#include "render.h"
#include <string>

static void save(const std::string &fn)
{
  FILE *f = fopen(fn.c_str(), "wb");
  fprintf(f, "P6\n%d %d\n255\n", s3::W, s3::H);
  for (int i = 0; i < s3::W * s3::H; i++) {
    const uint32_t c = s3::LUT24[s3::I[i]];
    const uint8_t px[3] = {(uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c};
    fwrite(px, 1, 3, f);
  }
  fclose(f);
}

int main(int argc, char **argv)
{
  const std::string out = argc > 1 ? argv[1] : ".";
  const int dial = argc > 3 ? atoi(argv[3]) : 0, tint = argc > 4 ? atoi(argv[4]) : 0, lang = argc > 5 ? atoi(argv[5]) : 0;
  s3::buildLut(tint);
  for (int layout = 0; layout < 3; layout++) {
    s3::View v{layout, dial, tint, lang};
    s3::renderClock(v, 2026, 12, 13, 10, 35, 50, nullptr);
    save(out + "/s3_layout" + std::to_string(layout) + ".ppm");
  }
  s3::View v{0, dial, tint, lang};
  s3::renderClock(v, 2026, 12, 13, 10, 35, 50, lang ? "Colour: Mint" : "Farbe: Mint");
  save(out + "/s3_note.ppm");
  const char *msg[] = {"WLAN einrichten", "ScopeClock-S3-Setup", "http://192.168.4.1"};
  s3::renderMessage(v, msg, 3);
  save(out + "/s3_setup.ppm");
  return 0;
}
