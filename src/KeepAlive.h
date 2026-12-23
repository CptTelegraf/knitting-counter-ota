#pragma once
#include <Arduino.h>
#include "Config.h"

// Keep-alive: периодические короткие неблокирующие импульсы тока.
// Радио поднимается в STA-режиме, ESP-NOW шлёт broadcast-пакеты заданное
// время, затем Wi-Fi полностью выключается. Работает только когда основное
// радио (Wi-Fi/сайт/OTA) свободно; при запросе радио из Net импульс отменяется.
class KeepAlive {
public:
  // Состояние радио, которым управляет Net.
  enum class Radio : uint8_t {
    Off,    // радио выключено: импульс сам поднимает Wi-Fi и гасит его после
    Sta,    // Wi-Fi уже работает в режиме STA (подключён/проверка OTA): шлём поверх него
    Ap,     // включена точка доступа: шлём через AP-интерфейс
    Busy    // идёт подключение (радио занято) — импульс пропускаем до завершения
  };

  // Вызывать каждый проход loop().
  void update(const Settings& st, Radio radio);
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
  bool ownRadio_ = false;   // импульс сам поднял Wi-Fi (Net был Off) и должен его выключить
  bool useApIf_ = false;    // отправлять через WIFI_IF_AP (режим точки доступа)
  int savedTxPower_ = 0;    // сохранённая мощность TX Wi-Fi для восстановления после импульса

  bool startPulse(const Settings& st, Radio radio);
  void stopPulse(bool aborted);
};
