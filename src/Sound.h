#pragma once
#include <Arduino.h>

class Sound {
public:
  void begin();
  void update();
  void setMute(bool m);
  void setSaveEnabled(bool enabled) { saveEnabled = enabled; }
  void setSensorEnabled(bool enabled) { sensorEnabled = enabled; }
  void click(uint8_t level);
  void alert();
  void victory();
  void startup();
  void timerFinished();
  void error();
  void saveAction();
  void sensorAction();
  void previewClick(uint8_t level);

private:
  struct Step { uint16_t freq; uint16_t ms; uint16_t gap; };
  bool muted = false;
  bool saveEnabled = true;
  bool sensorEnabled = true;
  static constexpr uint8_t BUZZER_CHANNEL = 0;
  static constexpr uint8_t MAX_STEPS = 8;
  Step queue[MAX_STEPS]{};
  uint8_t queueLen = 0;
  uint8_t queuePos = 0;
  bool playing = false;
  bool inGap = false;
  uint8_t currentPriority = 0;
  uint32_t stepStartedAt = 0;
  uint16_t currentMs = 0;
  uint16_t currentGap = 0;

  void startSequence(const Step* steps, uint8_t count, uint8_t priority);
};
