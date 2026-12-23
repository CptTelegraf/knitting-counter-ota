#pragma once
#include <Arduino.h>
#include "Config.h"

// Keep-alive: периодические короткие неблокирующие импульсы тока.
// Радио поднимается в STA-режиме, ESP-NOW шлёт broadcast-пакеты заданное
// время, затем Wi-Fi полностью выключается. Работает только когда основное
// радио (Wi-Fi/сайт/OTA) свободно; при запросе радио из Net импульс отменяется.
class KeepAlive {
public:
  // Вызывать каждый проход loop(). radioFree == true, когда Net не использует радио.
  void update(const Settings& st, bool radioFree);
  bool busy() const { return state_ != State::Idle; }
  void cancel(); // немедленно прервать импульс (нужно Net перед подъёмом Wi-Fi)
  // Спящий режим: временно полностью отключить импульсы (настройка keepAlive не меняется).
  void setSuspended(bool suspended);
  bool suspended() const { return suspended_; }

private:
  enum class State : uint8_t { Idle, Sending };
  State state_ = State::Idle;
  bool suspended_ = false;
  bool enabledPrev_ = false;
  uint32_t nextPulseAt_ = 0;
  uint32_t pulseStart_ = 0;
  uint32_t durationMs_ = 0;
  uint32_t periodMs_ = 0;
  uint32_t queued_ = 0;
  uint32_t failed_ = 0;

  bool startPulse(const Settings& st);
  void stopPulse(bool aborted);
};
