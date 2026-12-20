#include "Sound.h"
#include "Config.h"

void Sound::begin() {
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
  ledcSetup(BUZZER_CHANNEL, 2000, 10);
  ledcAttachPin(PIN_BUZZER, BUZZER_CHANNEL);
  ledcWriteTone(BUZZER_CHANNEL, 0);
}

void Sound::setMute(bool m) {
  muted = m;
  if (muted) {
    playing = false;
    queueLen = queuePos = 0;
    currentPriority = 0;
    ledcWriteTone(BUZZER_CHANNEL, 0);
  }
}

void Sound::startSequence(const Step* steps, uint8_t count, uint8_t priority) {
  if (muted || count == 0) return;
  if (playing && priority < currentPriority) return;
  if (count > MAX_STEPS) count = MAX_STEPS;
  for (uint8_t i = 0; i < count; ++i) queue[i] = steps[i];
  queueLen = count;
  queuePos = 0;
  currentPriority = priority;
  playing = true;
  inGap = false;
  stepStartedAt = millis();
  currentMs = queue[0].ms;
  currentGap = queue[0].gap;
  ledcWriteTone(BUZZER_CHANNEL, queue[0].freq);
}

void Sound::update() {
  if (!playing) return;
  if (muted) {
    playing = false;
    currentPriority = 0;
    ledcWriteTone(BUZZER_CHANNEL, 0);
    return;
  }

  const uint32_t now = millis();
  if (!inGap && (uint32_t)(now - stepStartedAt) >= currentMs) {
    ledcWriteTone(BUZZER_CHANNEL, 0);
    inGap = true;
    stepStartedAt = now;
  }

  if (inGap && (uint32_t)(now - stepStartedAt) >= currentGap) {
    ++queuePos;
    if (queuePos >= queueLen) {
      playing = false;
      queueLen = queuePos = 0;
      currentPriority = 0;
      return;
    }
    ledcWriteTone(BUZZER_CHANNEL, queue[queuePos].freq);
    currentMs = queue[queuePos].ms;
    currentGap = queue[queuePos].gap;
    stepStartedAt = now;
    inGap = false;
  }
}

void Sound::click(uint8_t level) {
  level = constrain(level, 1, 5);
  static const uint16_t f[5] = {1500, 1800, 2100, 2400, 2800};
  static const uint16_t m[5] = {18, 24, 30, 38, 46};
  Step s{f[level - 1], m[level - 1], 0};
  startSequence(&s, 1, 1);
}

void Sound::alert() {
  Step s[] = {{900, 120, 50}, {1300, 220, 0}};
  startSequence(s, 2, 2);
}

void Sound::victory() {
  Step s[] = {{880, 90, 35}, {1175, 90, 35}, {1568, 200, 0}};
  startSequence(s, 3, 3);
}

void Sound::startup() {
  Step s[] = {{660, 90, 35}, {880, 90, 35}, {1320, 160, 20}, {1760, 110, 0}};
  startSequence(s, 4, 3);
}

void Sound::timerFinished() {
  Step s[] = {{740, 180, 70}, {740, 180, 70}, {988, 300, 250}, {740, 180, 70}, {988, 420, 0}};
  startSequence(s, 5, 5);
}

void Sound::error() {
  Step s[] = {{330, 160, 0}};
  startSequence(s, 1, 2);
}

void Sound::saveAction() {
  if (!saveEnabled) return;
  Step s[] = {{1760, 35, 20}, {2200, 55, 0}};
  startSequence(s, 2, 2);
}

void Sound::sensorAction() {
  if (!sensorEnabled) return;
  Step s{2200, 28, 0};
  startSequence(&s, 1, 1);
}

void Sound::previewClick(uint8_t level) {
  click(level);
}
