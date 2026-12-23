#include "MenuCore.h"

void MenuCore::begin() {
  screen = Screen::Main;
  rootIndex = 0;
  timerIndex = 0;
  targetIndex = 0;
  targetSlotIndex = 0;
  slotIndex = 0;
  slotActionIndex = 0;
  settingsIndex = 0;
  displayIndex = 0;
  systemIndex = 0;
  soundIndex = 0;
  alertIndex = 0;
  updateIndex = 0;
  powerIndex = 0;
  keepAliveIndex = 0;
  sleepIndex = 0;
  confirmYes = true;
  confirmType = 0;
  editorValue = 0;
  editorOriginal = 0;
  editorCursor = 0;
  editorMinDigits = 1;
  timeHour = timeMinute = timeCursor = 0;
  timeOriginalHour = timeOriginalMinute = 0;
  settingContext = SettingContext::None;
  settingTemp = 0;
  settingOrigin = Setting::Language;
  soundKind = 0;
  lastInput = millis();
  actionSavedUntil = 0;
  breadcrumb[0] = 0;
}

void MenuCore::open() { screen = Screen::RootCarousel; touch(); }
void MenuCore::close() { screen = Screen::Main; touch(); }
void MenuCore::touch() { lastInput = millis(); }
