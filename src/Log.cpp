#include "Log.h"
#include <stdarg.h>
#include <string.h>

LogBuffer appLog;

// Копирует не более maxChars UTF-8 символов, не разрывая многобайтовые последовательности.
static void copyTruncUtf8(char* dst, size_t dstSize, const char* src, size_t maxChars) {
  size_t out = 0;
  size_t chars = 0;
  const unsigned char* p = (const unsigned char*)src;
  while (*p && chars < maxChars) {
    size_t len = 1;
    if ((*p & 0xE0) == 0xC0) len = 2;
    else if ((*p & 0xF0) == 0xE0) len = 3;
    else if ((*p & 0xF8) == 0xF0) len = 4;
    for (size_t k = 1; k < len; ++k) {
      if ((p[k] & 0xC0) != 0x80) { len = 1; break; }
    }
    if (out + len >= dstSize) break;
    memcpy(dst + out, p, len);
    out += len;
    p += len;
    ++chars;
  }
  dst[out] = 0;
}

void LogBuffer::add(const char* fmt, ...) {
  char tmp[128];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(tmp, sizeof(tmp), fmt, ap);
  va_end(ap);

  Serial.println(tmp);

  Entry& e = entries_[head_];
  e.ms = millis();
  copyTruncUtf8(e.text, sizeof(e.text), tmp, LOG_MSG_CHARS);
  head_ = (uint16_t)((head_ + 1) % LOG_CAPACITY);
  if (count_ < LOG_CAPACITY) ++count_;
}

static uint16_t logEntryIndex(uint16_t i, uint16_t head, uint16_t count) {
  const uint16_t start = (count == LOG_CAPACITY) ? head : 0;
  return (uint16_t)((start + i) % LOG_CAPACITY);
}

uint32_t LogBuffer::timeMs(uint16_t i) const {
  if (i >= count_) return 0;
  return entries_[logEntryIndex(i, head_, count_)].ms;
}

const char* LogBuffer::text(uint16_t i) const {
  if (i >= count_) return "";
  return entries_[logEntryIndex(i, head_, count_)].text;
}
