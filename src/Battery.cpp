#include "Battery.h"
#include "Config.h"

void BatteryMonitor::begin() {
  pinMode(PIN_BATTERY_ADC, INPUT);
  if (BATTERY_MONITOR_ENABLED) {
    analogReadResolution(12);
    analogSetPinAttenuation(PIN_BATTERY_ADC, ADC_11db);
    update();
  } else {
    validReading = false;
    filteredV = 0.0f;
  }
}

void BatteryMonitor::update() {
  if (!BATTERY_MONITOR_ENABLED) {
    validReading = false;
    return;
  }
  if ((uint32_t)(millis() - lastReadAt) < 1000) return;
  lastReadAt = millis();

  // Raw 12-bit read (ADC1 @ 11 dB). On ESP32-C3 analogReadMilliVolts() is
  // often miscalibrated, so convert manually. Full scale ~3.04 V at 11 dB
  // (tune BATTERY_CALIBRATION / BATTERY_ADC_FULL_SCALE_V if the voltage is off).
  int raw = analogRead(PIN_BATTERY_ADC);
  float pinV = (float)raw * BATTERY_ADC_FULL_SCALE_V / 4095.0f;
  float v = pinV * BATTERY_DIVIDER_RATIO * BATTERY_CALIBRATION;

  if (v < 2.0f || v > 4.8f) {
    validReading = false;
#if DEBUG_LEVEL > 0
    Serial.printf("[BAT] raw=%d pinV=%.2f V v=%.2f V -> no signal\n", raw, pinV, v);
#endif
    return;
  }
  if (!validReading) filteredV = v;
  else filteredV = filteredV * 0.80f + v * 0.20f;
  validReading = true;

#if DEBUG_LEVEL > 0
  Serial.printf("[BAT] raw=%d pinV=%.2f V | filtered=%.2f V | %u%% | %s\n",
                raw, pinV, filteredV, percent(), validReading ? "OK" : "?");
#endif
}

uint8_t BatteryMonitor::percent() const {
  if (!validReading) return 0;
  float p = (filteredV - BATTERY_EMPTY_V) * 100.0f / (BATTERY_FULL_V - BATTERY_EMPTY_V);
  p = constrain(p, 0.0f, 100.0f);
  return static_cast<uint8_t>(p + 0.5f);
}
