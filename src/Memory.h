#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include "Config.h"

class Memory {
public:
  bool begin();
  void load(AppState& state);
  void requestSave(const AppState& state);
  void service(const AppState& state);
  void saveNow(const AppState& state);
  void factoryReset(AppState& state);

private:
  Preferences prefs;
  bool pending = false;
  uint32_t pendingAt = 0;

  void writeAll(const AppState& state);
  void setDefaults(AppState& state);
};
