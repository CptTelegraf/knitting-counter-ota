#include "ButtonHandler.h"

void ButtonHandler::begin() {
  const uint32_t now = millis();
  for (auto &b : btn) {
    pinMode(b.pin, INPUT_PULLUP);
    const bool raw = digitalRead(b.pin);
    b.stable = raw;
    b.rawStable = raw;
    b.longSent = false;
    b.rawChangedAt = now;
    b.pressedAt = (raw == LOW) ? now : 0;
    b.nextRepeatAt = (raw == LOW) ? now + BUTTON_REPEAT_START_MS : 0;
  }
}

ButtonEvent ButtonHandler::update() {
  const uint32_t now = millis();

  for (uint8_t i = 0; i < 4; ++i) {
    Btn &b = btn[i];
    const bool raw = digitalRead(b.pin);

    if (raw != b.rawStable) {
      b.rawStable = raw;
      b.rawChangedAt = now;
    }

    const uint32_t debounce = (raw == LOW) ? BUTTON_DEBOUNCE_MS : BUTTON_RELEASE_DEBOUNCE_MS;

    if (raw != b.stable && (uint32_t)(now - b.rawChangedAt) >= debounce) {
      b.stable = raw;

      if (b.stable == LOW) {
        b.pressedAt = now;
        b.nextRepeatAt = now + BUTTON_REPEAT_START_MS;
        b.longSent = false;

        if (i == 0) return ButtonEvent::Up;
        if (i == 1) return ButtonEvent::Down;
        // BACK and OK are emitted on release or as long press.
      } else {
        if (b.pressedAt != 0 && !b.longSent) {
          uint32_t held = now - b.pressedAt;
          if (held < BUTTON_LONG_MS) {
            b.pressedAt = 0;
            if (i == 2) return ButtonEvent::Back;
            if (i == 3) return ButtonEvent::Ok;
          }
        }
        b.pressedAt = 0;
        b.nextRepeatAt = 0;
        b.longSent = false;
      }
    }

    // Only UP/DOWN repeat while held.
    if (i < 2 && b.stable == LOW && b.pressedAt != 0 &&
        b.nextRepeatAt != 0 && (int32_t)(now - b.nextRepeatAt) >= 0) {
      b.nextRepeatAt += BUTTON_REPEAT_EVERY_MS;
      return (i == 0) ? ButtonEvent::UpRepeat : ButtonEvent::DownRepeat;
    }

    // Long BACK / OK are one-shot and do not also emit the short action on release.
    if (i == 2 && b.stable == LOW && !b.longSent && b.pressedAt != 0 &&
        (uint32_t)(now - b.pressedAt) >= BUTTON_LONG_MS) {
      b.longSent = true;
      return ButtonEvent::BackLong;
    }

    if (i == 3 && b.stable == LOW && !b.longSent && b.pressedAt != 0 &&
        (uint32_t)(now - b.pressedAt) >= BUTTON_LONG_MS) {
      b.longSent = true;
      return ButtonEvent::OkLong;
    }
  }

  return ButtonEvent::None;
}
