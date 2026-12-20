#include "HallSensor.h"
#include "Config.h"

void HallSensor::begin(uint16_t ms) {
  pinMode(PIN_HALL, INPUT_PULLUP);
  lockMs = ms;
  armed = (digitalRead(PIN_HALL) == HIGH);
  highSince = armed ? millis() : 0;
}

void HallSensor::setLockMs(uint16_t ms) {
  lockMs = ms;
}

bool HallSensor::update() {
  const bool low = digitalRead(PIN_HALL) == LOW;
  const uint32_t now = millis();

  if (armed) {
    if (low) {
      // First clean magnet detection: count exactly once.
      armed = false;
      highSince = 0;
      return true;
    }
    return false;
  }

  // Locked: require uninterrupted HIGH for the configured interval.
  if (low) {
    highSince = 0; // carriage bounced back -> restart clean period
  } else {
    if (highSince == 0) {
      highSince = now;
    } else if ((uint32_t)(now - highSince) >= lockMs) {
      armed = true;
      highSince = 0;
    }
  }

  return false;
}
