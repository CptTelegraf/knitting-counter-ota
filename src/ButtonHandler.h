#pragma once
#include <Arduino.h>
#include "Config.h"

class ButtonHandler {
public:
  void begin();
  ButtonEvent update();

private:
  struct Btn {
    uint8_t pin;
    bool stable;
    bool rawStable;
    bool longSent;
    uint32_t rawChangedAt;
    uint32_t pressedAt;
    uint32_t nextRepeatAt;
  };

  Btn btn[4] = {
    {PIN_BTN_UP,   HIGH, HIGH, false, 0, 0, 0},
    {PIN_BTN_DOWN, HIGH, HIGH, false, 0, 0, 0},
    {PIN_BTN_BACK, HIGH, HIGH, false, 0, 0, 0},
    {PIN_BTN_OK,   HIGH, HIGH, false, 0, 0, 0}
  };
};
