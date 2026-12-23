#pragma once
#include <Arduino.h>
#include "Config.h"

class MenuCore {
public:
  void begin();
  void open();
  void close();
  void touch();

  Screen screen = Screen::Main;
  uint8_t rootIndex = 0;
  uint8_t timerIndex = 0;
  uint8_t targetIndex = 0;
  uint8_t targetSlotIndex = 0;
  uint8_t slotIndex = 0;
  uint8_t slotActionIndex = 0;
  uint8_t settingsIndex = 0;
  uint8_t displayIndex = 0;
  uint8_t systemIndex = 0;
  uint8_t soundIndex = 0;
  uint8_t alertIndex = 0;
  uint8_t updateIndex = 0;
  uint8_t powerIndex = 0;
  uint8_t keepAliveIndex = 0;
  uint8_t sleepIndex = 0;
  uint16_t logScroll = 0; // прокрутка экрана «Лог» вверх от последней строки

  char msgLine1[40] = {0};
  char msgLine2[40] = {0};

  bool confirmYes = true;
  uint8_t confirmType = 0;

  int32_t editorValue = 0;
  int32_t editorOriginal = 0;
  uint8_t editorCursor = 0;
  uint8_t editorMinDigits = 1;

  uint8_t timeHour = 0;
  uint8_t timeMinute = 0;
  uint8_t timeCursor = 0; // 0 minute ones, 1 minute tens, 2 hour ones, 3 hour tens
  uint8_t timeOriginalHour = 0;
  uint8_t timeOriginalMinute = 0;

  SettingContext settingContext = SettingContext::None;
  int32_t settingTemp = 0;
  Setting settingOrigin = Setting::Language;
  uint8_t soundKind = 0;

  uint32_t lastInput = 0;
  uint32_t actionSavedUntil = 0;
  char breadcrumb[128] = {0};
};
