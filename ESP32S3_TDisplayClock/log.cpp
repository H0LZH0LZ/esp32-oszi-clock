#include "log.h"
#include <stdarg.h>
#include <time.h>

namespace logbook {
namespace {
constexpr int LINES = 40, LENGTH = 112;
char              lines[LINES][LENGTH];
int               next = 0, count = 0;
SemaphoreHandle_t mutex = nullptr;
}  // namespace

void begin() { mutex = xSemaphoreCreateMutex(); }

void add(const char* format, ...) {
  char line[LENGTH];
  const time_t t = time(nullptr);
  tm local;
  size_t n;
  if (t > 1700000000 && localtime_r(&t, &local)) n = strftime(line, sizeof(line), "%d.%m. %H:%M:%S  ", &local);
  else n = snprintf(line, sizeof(line), "+%lu s  ", (unsigned long)(millis() / 1000));
  va_list args;
  va_start(args, format);
  vsnprintf(line + n, sizeof(line) - n, format, args);
  va_end(args);
  xSemaphoreTake(mutex, portMAX_DELAY);
  strcpy(lines[next], line);
  next = (next + 1) % LINES;
  if (count < LINES) count++;
  xSemaphoreGive(mutex);
  Serial.println(line);
}

String text() {
  String out;
  out.reserve(LINES * 60);
  xSemaphoreTake(mutex, portMAX_DELAY);
  for (int i = 0; i < count; i++) {
    out += lines[(next - count + i + LINES) % LINES];
    out += '\n';
  }
  xSemaphoreGive(mutex);
  return out;
}
}  // namespace logbook
