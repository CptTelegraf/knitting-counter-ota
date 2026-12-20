#pragma once
#include <Arduino.h>

class HallSensor {
public:
  void begin(uint16_t lockMs);
  void setLockMs(uint16_t lockMs);
  bool update();
  bool isArmed() const { return armed; }

private:
  uint16_t lockMs = 1000;
  bool armed = true;
  uint32_t highSince = 0;
};
