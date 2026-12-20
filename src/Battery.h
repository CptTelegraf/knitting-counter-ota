#pragma once
#include <Arduino.h>

class BatteryMonitor {
public:
  void begin();
  void update();
  bool valid() const { return validReading; }
  float voltage() const { return filteredV; }
  uint8_t percent() const;

private:
  bool validReading = false;
  float filteredV = 0.0f;
  uint32_t lastReadAt = 0;
};
