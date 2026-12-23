#pragma once
#include <Arduino.h>

// Кольцевой буфер коротких сообщений для экрана «Лог» (и дублирования в Serial).
// Сообщение хранится в UTF-8, обрезается до LOG_MSG_CHARS символов, чтобы
// вместе с меткой времени «мм:сс » помещаться в 32 символа строки экрана.
constexpr uint16_t LOG_CAPACITY = 96;
constexpr uint8_t LOG_MSG_CHARS = 25;
constexpr uint8_t LOG_MSG_BYTES = 52;

class LogBuffer {
public:
  void add(const char* fmt, ...);
  uint16_t count() const { return count_; }
  uint32_t timeMs(uint16_t i) const; // i = 0 — самое старое сообщение
  const char* text(uint16_t i) const;

private:
  struct Entry {
    uint32_t ms;
    char text[LOG_MSG_BYTES];
  };
  Entry entries_[LOG_CAPACITY];
  uint16_t head_ = 0;  // следующая позиция записи
  uint16_t count_ = 0;
};

extern LogBuffer appLog;
