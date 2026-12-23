#include <Arduino.h>
#include "Config.h"
#include "Texts.h"
#include "Memory.h"
#include "ButtonHandler.h"
#include "HallSensor.h"
#include "Sound.h"
#include "DisplayCore.h"
#include "MenuCore.h"
#include "Battery.h"
#include "Net.h"
#include "KeepAlive.h"
#include "Log.h"
#include "MenuRender.h"

Memory memory;
ButtonHandler buttons;
HallSensor hall;
Sound sound;
DisplayCore display;
MenuCore menu;
BatteryMonitor battery;
AppState app;
Net net;
KeepAlive keepAlive;

static uint32_t lastActivity = 0;
static bool asleep_ = false; // спящий режим: экран, keep-alive и Wi-Fi выключены
static uint32_t timerLastTick = 0;
static uint32_t timerRemainingSec = 0;
static bool timerFinishedBeeped = false;
static bool targetFinishedBeeped = false;
static EditContext editContext = EditContext::Rows;
static uint8_t editSlot = 0;

static const Setting DISPLAY_SETTINGS[DISPLAY_COUNT] = {
  Setting::Brightness, Setting::MainDisplay, Setting::Digits, Setting::Extra
};

static const Setting SYSTEM_SETTINGS[SYSTEM_COUNT] = {
  Setting::Language, Setting::Confirm, Setting::Cyclic, Setting::Web,
  Setting::WiFi, Setting::Updates, Setting::About
};

static const char* settingText(Setting s) {
  switch (s) {
    case Setting::Language:     return txt(app.settings.language, Txt::SET_LANGUAGE);
    case Setting::Digits:       return txt(app.settings.language, Txt::SET_DIGITS);
    case Setting::Sleep:        return txt(app.settings.language, Txt::SET_SLEEP);
    case Setting::Brightness:   return txt(app.settings.language, Txt::SET_BRIGHTNESS);
    case Setting::SensorLock:   return txt(app.settings.language, Txt::SET_SENSOR_LOCK);
    case Setting::Confirm:      return txt(app.settings.language, Txt::SET_CONFIRM);
    case Setting::MainDisplay:  return txt(app.settings.language, Txt::SET_MAIN_DISPLAY);
    case Setting::Extra:        return txt(app.settings.language, Txt::SET_EXTRA);
    case Setting::Web:          return txt(app.settings.language, Txt::SET_WEB);
    case Setting::WiFi:         return txt(app.settings.language, Txt::SET_WIFI);
    case Setting::Cyclic:       return txt(app.settings.language, Txt::SET_CYCLIC);
    case Setting::Updates:
      return txt(app.settings.language,
                 menu.settingContext == SettingContext::UpdateInterval ? Txt::UPD_INTERVAL : Txt::UPD_AUTO);
    case Setting::Power:
      switch (menu.settingContext) {
        case SettingContext::KeepAlivePeriod:   return txt(app.settings.language, Txt::KA_PERIOD);
        case SettingContext::KeepAliveDuration: return txt(app.settings.language, Txt::KA_DURATION);
        case SettingContext::KeepAlivePower:    return txt(app.settings.language, Txt::KA_POWER);
        default:                                return txt(app.settings.language, Txt::KA_TITLE);
      }
    case Setting::FactoryReset: return txt(app.settings.language, Txt::SET_FACTORY_RESET);
    case Setting::About:        return txt(app.settings.language, Txt::SET_ABOUT);
  }
  return "";
}

static const char* settingSubmenu(Setting s) {
  switch (s) {
    case Setting::Brightness:
    case Setting::MainDisplay:
    case Setting::Extra:
    case Setting::Digits:
      return txt(app.settings.language, Txt::DISPLAY_TITLE);
    case Setting::Sleep:
      return txt(app.settings.language, Txt::SLEEP_MODE);
    case Setting::Language:
    case Setting::Confirm:
    case Setting::Cyclic:
    case Setting::Web:
    case Setting::WiFi:
    case Setting::Updates:
    case Setting::About:
      return txt(app.settings.language, Txt::SYSTEM_TITLE);
    case Setting::Power:
      return txt(app.settings.language, Txt::POWER_TITLE);
    default:
      return nullptr;
  }
}

static void returnFromSetting() {
  const SettingContext ctx = menu.settingContext;
  menu.settingContext = SettingContext::None;

  // Автообновления / Периодичность: возврат в подменю «Обновления».
  if (menu.settingOrigin == Setting::Updates) {
    menu.screen = Screen::UpdateMenu;
    menu.updateIndex = (ctx == SettingContext::UpdateInterval) ? 3 : 2;
    menu.touch();
    return;
  }
  // Настройки keep-alive: возврат в подменю «Питание → Keep-alive».
  if (menu.settingOrigin == Setting::Power) {
    menu.screen = Screen::KeepAliveMenu;
    if (ctx == SettingContext::KeepAlivePeriod) menu.keepAliveIndex = 1;
    else if (ctx == SettingContext::KeepAliveDuration) menu.keepAliveIndex = 2;
    else if (ctx == SettingContext::KeepAlivePower) menu.keepAliveIndex = 3;
    else menu.keepAliveIndex = 0;
    menu.touch();
    return;
  }
  // Настройки спящего режима: возврат в подменю «Питание → Спящий режим».
  if (menu.settingOrigin == Setting::Sleep) {
    menu.screen = Screen::SleepMenu;
    menu.sleepIndex = 0;
    menu.touch();
    return;
  }

  uint8_t idx = 0;
  Screen parent = Screen::SettingsList;

  for (uint8_t j = 0; j < DISPLAY_COUNT; ++j) {
    if (DISPLAY_SETTINGS[j] == menu.settingOrigin) { parent = Screen::DisplayMenu; idx = j; break; }
  }
  if (parent == Screen::SettingsList) {
    for (uint8_t j = 0; j < SYSTEM_COUNT; ++j) {
      if (SYSTEM_SETTINGS[j] == menu.settingOrigin) { parent = Screen::SystemMenu; idx = j; break; }
    }
  }

  if (parent == Screen::DisplayMenu) menu.displayIndex = idx;
  else if (parent == Screen::SystemMenu) menu.systemIndex = idx;
  else menu.settingsIndex = 3;  // SensorLock (direct)

  menu.screen = parent;
  menu.touch();
}

static uint8_t digitCount(int32_t value) {
  value = max<int32_t>(0, value);
  uint8_t d = 1;
  while (value >= 10 && d < 9) {
    value /= 10;
    ++d;
  }
  return d;
}

static int32_t clampRows(int32_t v) {
  return constrain(v, 0L, (long)MAX_ROWS);
}

static uint8_t moveIn(uint8_t idx, int delta, uint8_t count, bool cyclic) {
  const int v = (int)idx + delta;
  if (v < 0) return cyclic ? (uint8_t)(count - 1) : 0;
  if (v >= count) return cyclic ? 0 : (uint8_t)(count - 1);
  return (uint8_t)v;
}

static void appendBreadcrumb(const char* part) {
  if (!part || !*part) return;
  const size_t len = strlen(menu.breadcrumb);
  if (len + 2 >= sizeof(menu.breadcrumb)) return;
  menu.breadcrumb[len] = '-';
  menu.breadcrumb[len + 1] = 0;
  strncat(menu.breadcrumb, part, sizeof(menu.breadcrumb) - len - 2);
}

static void buildBreadcrumb() {
  const Language lang = app.settings.language;
  snprintf(menu.breadcrumb, sizeof(menu.breadcrumb), "%s", txt(lang, Txt::MENU_TITLE));

  switch (menu.screen) {
    case Screen::Main:
    case Screen::RootCarousel:
      break;

    case Screen::TimerMenu:
      appendBreadcrumb(txt(lang, Txt::TIMER_TITLE));
      break;
    case Screen::TimeEdit:
      appendBreadcrumb(txt(lang, Txt::TIMER_TITLE));
      appendBreadcrumb(txt(lang, Txt::TIMER_SET_TIME));
      break;

    case Screen::TargetMenu:
      appendBreadcrumb(txt(lang, Txt::TARGET_TITLE));
      break;
    case Screen::TargetSlotSelect:
      appendBreadcrumb(txt(lang, Txt::TARGET_TITLE));
      appendBreadcrumb(txt(lang, Txt::TARGET_FROM_SLOT));
      break;

    case Screen::SlotSelect:
      appendBreadcrumb(txt(lang, Txt::MEMORY_TITLE));
      break;
    case Screen::SlotActions: {
      appendBreadcrumb(txt(lang, Txt::MEMORY_TITLE));
      char s[8];
      snprintf(s, sizeof(s), "S%u", (unsigned)(menu.slotIndex + 1));
      appendBreadcrumb(s);
      break;
    }

    case Screen::SettingsList:
      appendBreadcrumb(txt(lang, Txt::SETTINGS_TITLE));
      break;

    case Screen::DisplayMenu:
      appendBreadcrumb(txt(lang, Txt::SETTINGS_TITLE));
      appendBreadcrumb(txt(lang, Txt::DISPLAY_TITLE));
      break;

    case Screen::SystemMenu:
      appendBreadcrumb(txt(lang, Txt::SETTINGS_TITLE));
      appendBreadcrumb(txt(lang, Txt::SYSTEM_TITLE));
      break;

    case Screen::SettingBool:
    case Screen::SettingSlider: {
      appendBreadcrumb(txt(lang, Txt::SETTINGS_TITLE));
      if (menu.settingOrigin == Setting::Sleep) {
        appendBreadcrumb(txt(lang, Txt::POWER_TITLE));
        appendBreadcrumb(txt(lang, Txt::SLEEP_MODE));
        appendBreadcrumb(txt(lang, Txt::SET_SLEEP));
      } else {
        const char* sub = settingSubmenu(menu.settingOrigin);
        if (sub) appendBreadcrumb(sub);
        appendBreadcrumb(settingText(menu.settingOrigin));
      }
      break;
    }

    case Screen::SoundMenu:
    case Screen::SoundToggle:
    case Screen::SoundSlider:
      appendBreadcrumb(txt(lang, Txt::SETTINGS_TITLE));
      appendBreadcrumb(txt(lang, Txt::SOUND_TITLE));
      break;

    case Screen::WiFiScreen:
      appendBreadcrumb(txt(lang, Txt::SETTINGS_TITLE));
      appendBreadcrumb(txt(lang, Txt::SYSTEM_TITLE));
      appendBreadcrumb("WI-FI");
      break;

    case Screen::About:
      appendBreadcrumb(txt(lang, Txt::SETTINGS_TITLE));
      appendBreadcrumb(txt(lang, Txt::SYSTEM_TITLE));
      appendBreadcrumb(txt(lang, Txt::ABOUT_TITLE));
      break;

    case Screen::UpdateMenu:
    case Screen::Message:
      appendBreadcrumb(txt(lang, Txt::SETTINGS_TITLE));
      appendBreadcrumb(txt(lang, Txt::SYSTEM_TITLE));
      appendBreadcrumb(txt(lang, Txt::UPDATES_TITLE));
      break;

    case Screen::PowerMenu:
      appendBreadcrumb(txt(lang, Txt::SETTINGS_TITLE));
      appendBreadcrumb(txt(lang, Txt::POWER_TITLE));
      break;

    case Screen::KeepAliveMenu:
      appendBreadcrumb(txt(lang, Txt::SETTINGS_TITLE));
      appendBreadcrumb(txt(lang, Txt::POWER_TITLE));
      appendBreadcrumb(txt(lang, Txt::KA_TITLE));
      break;

    case Screen::SleepMenu:
      appendBreadcrumb(txt(lang, Txt::SETTINGS_TITLE));
      appendBreadcrumb(txt(lang, Txt::POWER_TITLE));
      appendBreadcrumb(txt(lang, Txt::SLEEP_MODE));
      break;

    case Screen::LogScreen:
      appendBreadcrumb(txt(lang, Txt::LOG_TITLE));
      break;

    case Screen::AlertMenu:
      appendBreadcrumb(txt(lang, Txt::ALERT_TITLE));
      break;

    case Screen::Confirm:
      if (menu.confirmType == 1) appendBreadcrumb(txt(lang, Txt::SETTINGS_TITLE));
      else if (menu.confirmType == 2) appendBreadcrumb(txt(lang, Txt::MEMORY_TITLE));
      break;

    case Screen::NumberEdit:
      if (editContext == EditContext::Rows) menu.breadcrumb[0] = 0; // нет заголовка у правки счётчика
      else if (editContext == EditContext::Target) appendBreadcrumb(txt(lang, Txt::TARGET_TITLE));
      else if (editContext == EditContext::Slot) appendBreadcrumb(txt(lang, Txt::MEMORY_TITLE));
      else if (editContext == EditContext::AlertStep) appendBreadcrumb(txt(lang, Txt::ALERT_TITLE));
      break;
  }
}

static void activity() {
  lastActivity = millis();
  display.wake();
  if (asleep_) {
    // Пробуждение из спящего режима: возвращаем keep-alive и Wi-Fi/сайт по настройкам.
    asleep_ = false;
    appLog.add("SLEEP wake: activity");
    keepAlive.setSuspended(false);
    net.setSuspended(false);
  }
}

static void saveSoon() {
  memory.requestSave(app);
}

static void markSaved() {
  menu.actionSavedUntil = millis() + 900;
}

static void acceptedAction() {
  markSaved();
  sound.saveAction();
}

static void resetTimer() {
  timerRemainingSec = app.settings.timerPresetSec;
  timerLastTick = millis();
  timerFinishedBeeped = false;
}

static void updateTimer() {
  if (!app.settings.timerEnabled) return;
  if (timerRemainingSec == 0) {
    // Пресет 00:00 — таймер не может идти, сразу выключаем (как по достижении нуля).
    app.settings.timerEnabled = false;
    saveSoon();
    return;
  }

  const uint32_t now = millis();
  const uint32_t elapsed = (now - timerLastTick) / 1000UL;
  if (elapsed == 0) return;

  timerLastTick += elapsed * 1000UL;

  if (elapsed >= timerRemainingSec) {
    timerRemainingSec = 0;
    if (!timerFinishedBeeped) {
      timerFinishedBeeped = true;
      // The timer sound has the highest priority and cannot be interrupted by Hall clicks.
      sound.timerFinished();
    }
    // A finished timer becomes disabled, but the preset remains stored.
    app.settings.timerEnabled = false;
    saveSoon();
  } else {
    timerRemainingSec -= elapsed;
  }
}

static void countRow() {
  if (app.rows < MAX_ROWS) ++app.rows;
  saveSoon();

  // Always play the optional sensor sound first; alert/victory can then override it by priority.
  sound.sensorAction();

  if (app.settings.alertStep > 0 && app.rows > 0 &&
      app.rows % app.settings.alertStep == 0) {
    sound.alert();
  } else if (!app.settings.sensorSound) {
    // no sensor sound, no fallback click when disabled
  }

  if (app.settings.targetEnabled && app.settings.target > 0 &&
      app.rows >= app.settings.target && !targetFinishedBeeped) {
    targetFinishedBeeped = true;
    sound.victory();
  }

#if DEBUG_LEVEL > 0
  DBG_PRINT("[HALL] ROW ");
  DBG_PRINTLN(app.rows);
#endif
}

// ---------- Robust fixed-width numeric editor ----------
// The value is kept as an integer. A visible width (4 for rows/slots, 5 for target)
// is only a rendering/editing property. This prevents the old 100 -> 0 / 00 bugs.
static void normalizeEditorCursor() {
  const uint8_t realDigits = digitCount(menu.editorValue);
  const uint8_t shownDigits = max<uint8_t>(realDigits, menu.editorMinDigits);
  if (menu.editorCursor >= shownDigits) menu.editorCursor = shownDigits - 1;
}

static void changeEditorDigit(int delta) {
  int32_t value = max<int32_t>(0, menu.editorValue);
  int32_t place = 1;
  for (uint8_t i = 0; i < menu.editorCursor; ++i) place *= 10;

  const int digit = (value / place) % 10;

  if (delta > 0) {
    if (digit < 9) {
      value += place;
    } else {
      // 9 -> 0 + carry into next digit.
      value -= 9 * place;
      const int32_t next = place * 10;
      if (next <= 0 || value > MAX_ROWS - next) value = MAX_ROWS;
      else value += next;
    }
  } else if (delta < 0) {
    // No borrow and no wrap. Zero stays zero.
    if (digit == 0) return;
    value -= place;
  }

  menu.editorValue = clampRows(value);
  normalizeEditorCursor();
}

static void beginNumberEdit(EditContext ctx, int32_t value, uint8_t visibleDigits, uint8_t slot = 0) {
  editContext = ctx;
  editSlot = slot;
  menu.editorOriginal = max<int32_t>(0, value);
  menu.editorValue = max<int32_t>(0, value);
  menu.editorMinDigits = visibleDigits;
  // Main counter and slots: 4 visible digits. Target: 5 visible digits.
  // Start on second displayed digit, if possible.
  menu.editorCursor = visibleDigits >= 2 ? 1 : 0;
  menu.screen = Screen::NumberEdit;
  menu.touch();
}

static void finishNumberEdit(bool save) {
  if (!save) {
    menu.editorValue = menu.editorOriginal;
    if (editContext == EditContext::Rows) menu.screen = Screen::Main;
    else if (editContext == EditContext::Target) menu.screen = Screen::TargetMenu;
    else if (editContext == EditContext::Slot) menu.screen = Screen::SlotActions;
    else menu.screen = Screen::AlertMenu;
    menu.touch();
    return;
  }

  switch (editContext) {
    case EditContext::Rows:
      app.rows = clampRows(menu.editorValue);
      saveSoon();
      menu.screen = Screen::Main;
      break;

    case EditContext::Target:
      app.settings.target = constrain(menu.editorValue, 0L, (long)MAX_TARGET);
      if (app.settings.target == 0) app.settings.targetEnabled = false;
      targetFinishedBeeped = false;
      saveSoon();
      menu.screen = Screen::TargetMenu;
      break;

    case EditContext::Slot:
      app.slots[editSlot] = clampRows(menu.editorValue);
      app.slotValid[editSlot] = true;
      saveSoon();
      menu.screen = Screen::SlotActions;
      break;

    case EditContext::AlertStep:
      // alertStep хранится в uint8_t, поэтому максимум 255 (раньше 256..999 молча обрезались).
      app.settings.alertStep = (uint8_t)constrain(menu.editorValue, 0L, 255L);
      if (app.settings.alertStep > 0) app.settings.alertStepPreset = app.settings.alertStep;
      saveSoon();
      menu.screen = Screen::AlertMenu;
      break;
  }

  acceptedAction();
  menu.touch();
}

// ---------- Timer editor ----------
static void beginTimeEdit() {
  menu.timeHour = (uint8_t)((app.settings.timerPresetSec / 3600UL) % 100UL);
  menu.timeMinute = (uint8_t)((app.settings.timerPresetSec / 60UL) % 60UL);
  menu.timeOriginalHour = menu.timeHour;
  menu.timeOriginalMinute = menu.timeMinute;
  menu.timeCursor = 0; // minute units
  menu.screen = Screen::TimeEdit;
  menu.touch();
}

static void changeTimeDigit(int delta) {
  int h = menu.timeHour;
  int m = menu.timeMinute;

  switch (menu.timeCursor) {
    case 0: { // minute units
      int ones = m % 10;
      ones = constrain(ones + delta, 0, 9);
      m = (m / 10) * 10 + ones;
      break;
    }
    case 1: { // minute tens
      int tens = m / 10;
      tens = constrain(tens + delta, 0, 5);
      m = tens * 10 + (m % 10);
      break;
    }
    case 2: { // hour units
      int ones = h % 10;
      ones = constrain(ones + delta, 0, 9);
      h = (h / 10) * 10 + ones;
      break;
    }
    case 3: { // hour tens
      int tens = h / 10;
      tens = constrain(tens + delta, 0, 9);
      h = tens * 10 + (h % 10);
      if (h > 99) h = 99;
      break;
    }
  }

  menu.timeHour = (uint8_t)h;
  menu.timeMinute = (uint8_t)m;
  menu.touch();
}

static void finishTimeEdit(bool save) {
  if (save) {
    app.settings.timerPresetSec =
      (uint32_t)menu.timeHour * 3600UL + (uint32_t)menu.timeMinute * 60UL;
    if (app.settings.timerEnabled) {
      resetTimer();
      if (app.settings.timerPresetSec == 0) app.settings.timerEnabled = false; // 00:00 не запускаем
    }
    saveSoon();
    acceptedAction();
  } else {
    menu.timeHour = menu.timeOriginalHour;
    menu.timeMinute = menu.timeOriginalMinute;
  }
  menu.screen = Screen::TimerMenu;
  menu.touch();
}

// ---------- Settings ----------
static void beginSetting(Setting s) {
  menu.settingOrigin = s;

  switch (s) {
    case Setting::Language:
      menu.settingContext = SettingContext::Language;
      menu.settingTemp = (app.settings.language == Language::EN) ? 1 : 0;
      menu.screen = Screen::SettingBool;
      break;
    case Setting::Digits:
      menu.settingContext = SettingContext::Slider;
      menu.settingTemp = app.settings.startDigits;
      menu.screen = Screen::SettingSlider;
      break;
    case Setting::Sleep: {
      menu.settingContext = SettingContext::SleepTimeout;
      menu.settingTemp = 0;
      for (uint8_t i = 0; i < SLEEP_OPTIONS_COUNT; ++i)
        if (SLEEP_OPTIONS_MIN[i] == app.settings.sleepMin) { menu.settingTemp = i; break; }
      menu.screen = Screen::SettingBool;
      break;
    }
    case Setting::Brightness:
      menu.settingContext = SettingContext::Slider;
      menu.settingTemp = app.settings.brightness;
      menu.screen = Screen::SettingSlider;
      break;
    case Setting::SensorLock:
      menu.settingContext = SettingContext::Slider;
      menu.settingTemp = app.settings.sensorLockMs / 100;
      menu.screen = Screen::SettingSlider;
      break;
    case Setting::Confirm:
      menu.settingContext = SettingContext::Confirmation;
      menu.settingTemp = app.settings.confirm ? 1 : 0;
      menu.screen = Screen::SettingBool;
      break;
    case Setting::MainDisplay:
      menu.settingContext = SettingContext::MainDisplay;
      menu.settingTemp = (int)app.settings.mainDisplay;
      menu.screen = Screen::SettingBool;
      break;
    case Setting::Extra:
      menu.settingContext = SettingContext::Extra;
      menu.settingTemp = (int)app.settings.mainExtra;
      menu.screen = Screen::SettingBool;
      break;
    case Setting::Web:
      menu.settingContext = SettingContext::Web;
      menu.settingTemp = app.settings.webEnabled ? 1 : 0;
      menu.screen = Screen::SettingBool;
      break;
    case Setting::WiFi:
      menu.screen = Screen::WiFiScreen;
      break;
    case Setting::Updates:
      menu.updateIndex = 0;
      menu.screen = Screen::UpdateMenu;
      break;
    case Setting::Cyclic:
      menu.settingContext = SettingContext::Cyclic;
      menu.settingTemp = app.settings.cyclic ? 1 : 0;
      menu.screen = Screen::SettingBool;
      break;
    case Setting::FactoryReset:
      menu.confirmType = 1;
      menu.confirmYes = true;
      menu.screen = Screen::Confirm;
      break;
    case Setting::About:
      menu.screen = Screen::About;
      break;
  }
  menu.touch();
}

static void changeSetting(int delta) {
  switch (menu.settingOrigin) {
    case Setting::Digits: menu.settingTemp = constrain(menu.settingTemp + delta, 2, 5); break;
    case Setting::Brightness: menu.settingTemp = constrain(menu.settingTemp + delta, 1, 5); break;
    case Setting::SensorLock: menu.settingTemp = constrain(menu.settingTemp + delta, 0, 50); break;
    default: break;
  }
  menu.touch();
}

static void applySetting() {
  switch (menu.settingOrigin) {
    case Setting::Language:
      app.settings.language = menu.settingTemp ? Language::EN : Language::RU;
      break;
    case Setting::Digits:
      app.settings.startDigits = constrain(menu.settingTemp, 2, 5);
      break;
    case Setting::Sleep:
      app.settings.sleepMin = SLEEP_OPTIONS_MIN[constrain(menu.settingTemp, 0, (int)SLEEP_OPTIONS_COUNT - 1)];
      break;
    case Setting::Brightness:
      app.settings.brightness = constrain(menu.settingTemp, 1, 5);
      display.setBrightness(app.settings.brightness);
      break;
    case Setting::SensorLock:
      app.settings.sensorLockMs = constrain(menu.settingTemp * 100, 0, 5000);
      hall.setLockMs(app.settings.sensorLockMs);
      break;
    case Setting::Confirm:
      app.settings.confirm = menu.settingTemp != 0;
      break;
    case Setting::MainDisplay:
      app.settings.mainDisplay = static_cast<MainDisplayMode>(constrain(menu.settingTemp, 0, 1));
      break;
    case Setting::Extra:
      app.settings.mainExtra = static_cast<ExtraIndicator>(constrain(menu.settingTemp, 0, 2));
      break;
    case Setting::Web:
      app.settings.webEnabled = menu.settingTemp != 0;
      net.apply(app.settings.wifiEnabled, app.settings.webEnabled);
      break;
    case Setting::Cyclic:
      app.settings.cyclic = menu.settingTemp != 0;
      break;
    case Setting::Updates:
      if (menu.settingContext == SettingContext::AutoUpdate) {
        app.settings.autoUpdate = menu.settingTemp != 0;
        net.apply(app.settings.wifiEnabled, app.settings.webEnabled);
      } else if (menu.settingContext == SettingContext::UpdateInterval) {
        const int idx = constrain(menu.settingTemp, 0, (int)UPDATE_INTERVALS_COUNT - 1);
        app.settings.updateIntervalMin = UPDATE_INTERVALS_MIN[idx];
      }
      break;
    case Setting::Power:
      switch (menu.settingContext) {
        case SettingContext::KeepAlive:
          app.settings.keepAlive = menu.settingTemp != 0;
          break;
        case SettingContext::KeepAlivePeriod:
          app.settings.keepAlivePeriodSec = KA_PERIODS_SEC[constrain(menu.settingTemp, 0, (int)KA_PERIODS_COUNT - 1)];
          break;
        case SettingContext::KeepAliveDuration:
          app.settings.keepAliveDurationMs = KA_DURATIONS_MS[constrain(menu.settingTemp, 0, (int)KA_DURATIONS_COUNT - 1)];
          break;
        case SettingContext::KeepAlivePower:
          app.settings.keepAlivePowerIdx = constrain(menu.settingTemp, 0, (int)KA_POWERS_COUNT - 1);
          break;
        default:
          break;
      }
      break;
    default:
      break;
  }
  saveSoon();
  acceptedAction();
}

static void showOtaResult(Net::OtaResult res) {
  Txt msg = Txt::MSG_NO_UPDATE;
  if (res == Net::OtaResult::NoInternet) msg = Txt::MSG_NO_INTERNET;
  else if (res == Net::OtaResult::Error) msg = Txt::WEB_UPDATE_ERROR;
  snprintf(menu.msgLine1, sizeof(menu.msgLine1), "%s", txt(app.settings.language, msg));
  menu.msgLine2[0] = 0;
  menu.screen = Screen::Message;
  menu.touch();
}

// ---------- Display helpers ----------

static void applyWebSave() {
  display.setBrightness(app.settings.brightness);
  hall.setLockMs(app.settings.sensorLockMs);
  sound.setMute(app.settings.mute);
  sound.setSaveEnabled(app.settings.saveSound);
  sound.setSensorEnabled(app.settings.sensorSound);
  net.apply(app.settings.wifiEnabled, app.settings.webEnabled);
  if (app.settings.timerEnabled) resetTimer();
  targetFinishedBeeped = false;
  memory.requestSave(app);
}

void setup() {
  Serial.begin(115200);
  delay(50);
  setCpuFrequencyMhz(80);   // reduce heat on ESP32-C3 SuperMini (Wi-Fi thermal issue)

  memory.begin();
  memory.load(app);
  appLog.add("Boot %s", txt(app.settings.language, Txt::APP_VERSION));
  buttons.begin();
  hall.begin(app.settings.sensorLockMs);
  sound.begin();
  sound.setMute(app.settings.mute);
  sound.setSaveEnabled(app.settings.saveSound);
  sound.setSensorEnabled(app.settings.sensorSound);
  display.begin();
  display.setBrightness(app.settings.brightness);
  battery.begin();
  resetTimer();

  display.splash(app.settings.language);
  sound.startup();
  const uint32_t t0 = millis();
  while ((uint32_t)(millis() - t0) < SPLASH_MS) {
    sound.update();
    delay(2);
  }
  menu.begin();
  lastActivity = millis();

  net.begin();
  net.bind(&app);
  net.setSaveHandler(applyWebSave);
  net.apply(app.settings.wifiEnabled, app.settings.webEnabled);
}

void loop() {
  sound.update();
  battery.update();
  net.setStatus(app, timerRemainingSec, battery.percent(), battery.voltage(), battery.valid());
  net.update();
  updateTimer();

  // Keep-alive: неблокирующие импульсы ESP-NOW в любом состоянии радио
  // (сам поднимает Wi-Fi, либо шлёт поверх уже работающего STA/AP).
  KeepAlive::Radio kaRadio = KeepAlive::Radio::Off;
  switch (net.state()) {
    case Net::State::Connected:  kaRadio = KeepAlive::Radio::Sta; break;
    case Net::State::Ap:         kaRadio = KeepAlive::Radio::Ap; break;
    case Net::State::Connecting: kaRadio = KeepAlive::Radio::Busy; break;
    default:                     kaRadio = KeepAlive::Radio::Off; break;
  }
  keepAlive.update(app.settings, kaRadio);

  if (hall.update()) {
    countRow();
    activity();
  }

  const ButtonEvent ev = buttons.update();
  if (ev != ButtonEvent::None) activity();

  memory.service(app);

  if (app.settings.sleepMin > 0 &&
      (uint32_t)(millis() - lastActivity) >= (uint32_t)app.settings.sleepMin * 60000UL) {
    if (!display.sleeping()) display.sleep();
    if (!asleep_) {
      // Спящий режим: экран погашен, keep-alive остановлен, Wi-Fi/сайт/OTA выключены.
      // Дальше плата питания сама отключит устройство из-за малого тока.
      asleep_ = true;
      appLog.add("SLEEP %um idle: all off", (unsigned)app.settings.sleepMin);
      keepAlive.setSuspended(true);
      net.setSuspended(true);
    }
  }

  if (display.sleeping()) return;

  const bool up = ev == ButtonEvent::Up || ev == ButtonEvent::UpRepeat;
  const bool down = ev == ButtonEvent::Down || ev == ButtonEvent::DownRepeat;

  // Ручная проверка обновления и загрузка прошивки: экран OTA, кнопки игнорируются.
  if (net.otaUiActive()) {
    menu.touch();
    lastActivity = millis();
    const char* status = (net.otaPhase() == OtaPhase::Downloading || net.forceUpdatePending())
      ? txt(app.settings.language, Txt::OTA_UPDATING)
      : txt(app.settings.language, Txt::OTA_CHECKING);
    display.otaScreen(status, net.otaPercent());
    return;
  }
  {
    const Net::OtaResult res = net.takeResult();
    if (res != Net::OtaResult::None) showOtaResult(res);
  }

  buildBreadcrumb();

  if (menu.screen != Screen::Main &&
      (uint32_t)(millis() - menu.lastInput) > MENU_IDLE_MS) {
    const bool wasWifiScreen = menu.screen == Screen::WiFiScreen;
    menu.close();
    // Уход с экрана WI-FI по бездействию тоже возвращает радио к настройкам.
    if (wasWifiScreen) net.apply(app.settings.wifiEnabled, app.settings.webEnabled);
  }

  // Длинное удержание НАЗАД в любом меню/редакторе — сразу на главный экран, независимо от глубины.
  if (ev == ButtonEvent::BackLong && menu.screen != Screen::Main) {
    const bool wasWifiScreen = menu.screen == Screen::WiFiScreen;
    menu.settingContext = SettingContext::None;
    menu.close();
    if (wasWifiScreen) net.apply(app.settings.wifiEnabled, app.settings.webEnabled);
    return;
  }

  // ---------- MAIN ----------
  if (menu.screen == Screen::Main) {
    if (up) {
      app.rows = clampRows(app.rows + 1);
      saveSoon();
      sound.click(app.settings.clickLevel);
    } else if (down) {
      app.rows = clampRows(app.rows - 1);
      saveSoon();
      sound.click(app.settings.clickLevel);
    } else if (ev == ButtonEvent::Ok) {
      beginNumberEdit(EditContext::Rows, app.rows, 4);
    } else if (ev == ButtonEvent::Back || ev == ButtonEvent::BackLong) {
      menu.open();
    }
    NetIcon icon = NetIcon::None;
    if (net.state() == Net::State::Connecting) {
      icon = NetIcon::Connecting;
    } else if (net.connected()) {
      icon = app.settings.webEnabled ? NetIcon::Web : NetIcon::HomeWifi;
    } else if (net.state() == Net::State::Ap) {
      icon = NetIcon::Ap;
    }
    OtaIcon otaIcon = OtaIcon::None;
    switch (net.otaPhase()) {
      case OtaPhase::Searching:   otaIcon = OtaIcon::Search; break;
      case OtaPhase::Downloading: otaIcon = OtaIcon::Download; break;
      default: break;
    }
    display.mainScreen(app, timerRemainingSec, app.settings.alertStep, battery.percent(), battery.valid(), icon, otaIcon);
    return;
  }

  // ---------- NUMBER EDITOR ----------
  if (menu.screen == Screen::NumberEdit) {
    if (up) {
      changeEditorDigit(+1);
      menu.touch();
    } else if (down) {
      changeEditorDigit(-1);
      menu.touch();
    } else if (ev == ButtonEvent::Ok) {
      const uint8_t digits = max<uint8_t>(digitCount(menu.editorValue), menu.editorMinDigits);
      if (menu.editorCursor + 1 < digits) ++menu.editorCursor;
      menu.touch();
    } else if (ev == ButtonEvent::Back) {
      if (menu.editorCursor > 0) --menu.editorCursor;
      menu.touch();
    } else if (ev == ButtonEvent::OkLong) {
      finishNumberEdit(true);
    } else if (ev == ButtonEvent::BackLong) {
      finishNumberEdit(false);
    }

    if (menu.screen == Screen::NumberEdit &&
        (uint32_t)(millis() - menu.lastInput) >= EDIT_TIMEOUT_MS)
      finishNumberEdit(false);

    if (menu.screen == Screen::NumberEdit) {
      display.numberEditor(app.settings.language, menu.breadcrumb,
        menu.editorValue, menu.editorCursor, menu.editorMinDigits);
    }
    return;
  }

  // ---------- TIMER TIME EDIT ----------
  if (menu.screen == Screen::TimeEdit) {
    if (up) changeTimeDigit(+1);
    else if (down) changeTimeDigit(-1);
    else if (ev == ButtonEvent::Ok) {
      if (menu.timeCursor < 3) ++menu.timeCursor;
      menu.touch();
    } else if (ev == ButtonEvent::Back) {
      if (menu.timeCursor > 0) --menu.timeCursor;
      menu.touch();
    } else if (ev == ButtonEvent::OkLong) {
      finishTimeEdit(true);
    } else if (ev == ButtonEvent::BackLong) {
      finishTimeEdit(false);
    }

    if (menu.screen == Screen::TimeEdit &&
        (uint32_t)(millis() - menu.lastInput) >= EDIT_TIMEOUT_MS)
      finishTimeEdit(false);

    if (menu.screen == Screen::TimeEdit) {
      display.timeEditor(app.settings.language,
        menu.breadcrumb,
        menu.timeHour, menu.timeMinute, menu.timeCursor);
    }
    return;
  }

  // ---------- ROOT ----------
  if (menu.screen == Screen::RootCarousel) {
    if (up) {
      menu.rootIndex = moveIn(menu.rootIndex, -1, ROOT_COUNT, app.settings.cyclic);
      menu.touch();
    } else if (down) {
      menu.rootIndex = moveIn(menu.rootIndex, +1, ROOT_COUNT, app.settings.cyclic);
      menu.touch();
    } else if (ev == ButtonEvent::Back || ev == ButtonEvent::BackLong) {
      menu.close();
    } else if (ev == ButtonEvent::Ok) {
      switch (menu.rootIndex) {
        case 0:
          if (app.settings.confirm) {
            menu.confirmType = 0; menu.confirmYes = true; menu.screen = Screen::Confirm;
          } else {
            app.rows = 0; targetFinishedBeeped = false; saveSoon(); acceptedAction(); menu.close();
          }
          break;
        case 1:
          menu.timerIndex = 0; menu.screen = Screen::TimerMenu; break;
        case 2:
          menu.alertIndex = 0; menu.screen = Screen::AlertMenu; break;
        case 3:
          menu.targetIndex = 0; menu.screen = Screen::TargetMenu; break;
        case 4:
          menu.screen = Screen::SlotSelect; break;
        case 5:
          menu.screen = Screen::SettingsList; break;
        case 6: {
          // Быстрый тумблер «Wi-Fi»: выключение гасит радио полностью (включая веб-сайт).
          const bool radioOn = app.settings.wifiEnabled || app.settings.webEnabled;
          if (radioOn) {
            app.settings.wifiEnabled = false;
            app.settings.webEnabled = false;
          } else {
            app.settings.wifiEnabled = true;
          }
          net.apply(app.settings.wifiEnabled, app.settings.webEnabled);
          saveSoon(); acceptedAction();
          break;
        }
        case 7:
          menu.logScroll = 0; // показываем последние сообщения
          menu.screen = Screen::LogScreen;
          break;
      }
      menu.touch();
    }
    showRoot();
    return;
  }

  // ---------- LOG ----------
  if (menu.screen == Screen::LogScreen) {
    const uint16_t total = appLog.count();
    const uint16_t maxScroll = (total > 8) ? (uint16_t)(total - 8) : 0;
    if (up) {
      if (menu.logScroll < maxScroll) ++menu.logScroll;
      menu.touch();
    } else if (down) {
      if (menu.logScroll > 0) --menu.logScroll;
      menu.touch();
    } else if (ev == ButtonEvent::Back || ev == ButtonEvent::BackLong) {
      menu.screen = Screen::RootCarousel; menu.rootIndex = 7; menu.touch();
    }
    showLogScreen();
    return;
  }

  // ---------- TIMER MENU ----------
  if (menu.screen == Screen::TimerMenu) {
    if (up) {
      menu.timerIndex = moveIn(menu.timerIndex, -1, 2, app.settings.cyclic);
      menu.touch();
    } else if (down) {
      menu.timerIndex = moveIn(menu.timerIndex, +1, 2, app.settings.cyclic);
      menu.touch();
    } else if (ev == ButtonEvent::Back || ev == ButtonEvent::BackLong) {
      menu.screen = Screen::RootCarousel; menu.rootIndex = 1; menu.touch();
    } else if (ev == ButtonEvent::Ok) {
      if (menu.timerIndex == 0) {
        if (app.settings.timerEnabled) {
          app.settings.timerEnabled = false;
          saveSoon(); acceptedAction();
        } else if (app.settings.timerPresetSec == 0) {
          sound.error(); // пресет 00:00 — запускать нечего
        } else {
          app.settings.timerEnabled = true;
          resetTimer();
          saveSoon(); acceptedAction();
        }
      } else {
        beginTimeEdit();
      }
      menu.touch();
    }
    showTimerMenu();
    return;
  }

  // ---------- TARGET MENU ----------
  if (menu.screen == Screen::TargetMenu) {
    if (up) {
      menu.targetIndex = moveIn(menu.targetIndex, -1, 3, app.settings.cyclic);
      menu.touch();
    } else if (down) {
      menu.targetIndex = moveIn(menu.targetIndex, +1, 3, app.settings.cyclic);
      menu.touch();
    } else if (ev == ButtonEvent::Back || ev == ButtonEvent::BackLong) {
      menu.screen = Screen::RootCarousel; menu.rootIndex = 3; menu.touch();
    } else if (ev == ButtonEvent::Ok) {
      if (menu.targetIndex == 0) {
        if (!app.settings.targetEnabled && app.settings.target == 0) {
          sound.error(); // цель 0 включать нечего — сначала задайте значение
        } else {
          app.settings.targetEnabled = !app.settings.targetEnabled;
          targetFinishedBeeped = false;
          saveSoon(); acceptedAction();
        }
      } else if (menu.targetIndex == 1) {
        beginNumberEdit(EditContext::Target, app.settings.target, 5);
      } else {
        menu.targetSlotIndex = 0;
        menu.screen = Screen::TargetSlotSelect;
      }
      menu.touch();
    }
    showTargetMenu();
    return;
  }

  // ---------- TARGET FROM SLOT ----------
  if (menu.screen == Screen::TargetSlotSelect) {
    if (up) {
      menu.targetSlotIndex = moveIn(menu.targetSlotIndex, -1, activeSlotCount(), app.settings.cyclic);
      menu.touch();
    } else if (down) {
      menu.targetSlotIndex = moveIn(menu.targetSlotIndex, +1, activeSlotCount(), app.settings.cyclic);
      menu.touch();
    } else if (ev == ButtonEvent::Back || ev == ButtonEvent::BackLong) {
      menu.screen = Screen::TargetMenu; menu.targetIndex = 2; menu.touch();
    } else if (ev == ButtonEvent::Ok) {
      if (app.slotValid[menu.targetSlotIndex]) {
        app.settings.target = app.slots[menu.targetSlotIndex];
        app.settings.targetEnabled = app.settings.target > 0;
        targetFinishedBeeped = false;
        saveSoon(); acceptedAction();
        menu.screen = Screen::TargetMenu;
      } else {
        sound.error();
      }
      menu.touch();
    }
    showTargetSlots();
    return;
  }

  // ---------- SLOTS ----------
  if (menu.screen == Screen::SlotSelect) {
    if (up) {
      menu.slotIndex = moveIn(menu.slotIndex, -1, activeSlotCount(), app.settings.cyclic);
      menu.touch();
    } else if (down) {
      menu.slotIndex = moveIn(menu.slotIndex, +1, activeSlotCount(), app.settings.cyclic);
      menu.touch();
    } else if (ev == ButtonEvent::Back || ev == ButtonEvent::BackLong) {
      menu.screen = Screen::RootCarousel; menu.rootIndex = 4; menu.touch();
    } else if (ev == ButtonEvent::Ok) {
      menu.slotActionIndex = 0; menu.screen = Screen::SlotActions; menu.touch();
    }
    showSlots();
    return;
  }

  if (menu.screen == Screen::SlotActions) {
    if (up) {
      menu.slotActionIndex = moveIn(menu.slotActionIndex, -1, 5, app.settings.cyclic);
      menu.touch();
    } else if (down) {
      menu.slotActionIndex = moveIn(menu.slotActionIndex, +1, 5, app.settings.cyclic);
      menu.touch();
    } else if (ev == ButtonEvent::Back || ev == ButtonEvent::BackLong) {
      menu.screen = Screen::SlotSelect; menu.touch();
    } else if (ev == ButtonEvent::Ok) {
      switch (menu.slotActionIndex) {
        case 0:
          app.slots[menu.slotIndex] = app.rows;
          app.slotValid[menu.slotIndex] = true;
          saveSoon(); acceptedAction();
          break;
        case 1:
          if (app.slotValid[menu.slotIndex]) {
            app.rows = app.slots[menu.slotIndex];
            saveSoon(); acceptedAction();
          } else sound.error();
          break;
        case 2:
          if (app.slotValid[menu.slotIndex]) {
            int32_t tmp = app.rows;
            app.rows = app.slots[menu.slotIndex];
            app.slots[menu.slotIndex] = tmp;
            saveSoon(); acceptedAction();
          } else sound.error();
          break;
        case 3:
          beginNumberEdit(EditContext::Slot,
            app.slotValid[menu.slotIndex] ? app.slots[menu.slotIndex] : 0,
            4, menu.slotIndex);
          break;
        case 4:
          if (app.settings.confirm) {
            menu.confirmType = 2; menu.confirmYes = true; menu.screen = Screen::Confirm;
          } else {
            app.slots[menu.slotIndex] = 0;
            app.slotValid[menu.slotIndex] = false;
            saveSoon(); acceptedAction();
          }
          break;
      }
      menu.touch();
    }
    showSlotActions();
    return;
  }

  // ---------- SETTINGS ----------
  if (menu.screen == Screen::SettingsList) {
    if (up) {
      menu.settingsIndex = moveIn(menu.settingsIndex, -1, SETTINGS_COUNT, app.settings.cyclic);
      menu.touch();
    } else if (down) {
      menu.settingsIndex = moveIn(menu.settingsIndex, +1, SETTINGS_COUNT, app.settings.cyclic);
      menu.touch();
    } else if (ev == ButtonEvent::Back || ev == ButtonEvent::BackLong) {
      menu.screen = Screen::RootCarousel; menu.rootIndex = 5; menu.touch();
    } else if (ev == ButtonEvent::Ok) {
      switch (menu.settingsIndex) {
        case 0: menu.displayIndex = 0; menu.screen = Screen::DisplayMenu; break;
        case 1: menu.soundIndex = 0; menu.screen = Screen::SoundMenu; break;
        case 2: menu.systemIndex = 0; menu.screen = Screen::SystemMenu; break;
        case 3: beginSetting(Setting::SensorLock); break;
        case 4: menu.powerIndex = 0; menu.screen = Screen::PowerMenu; break;
        case 5: beginSetting(Setting::FactoryReset); break;
      }
      menu.touch();
    }
    showSettings();
    return;
  }

  if (menu.screen == Screen::PowerMenu) {
    if (up) {
      menu.powerIndex = moveIn(menu.powerIndex, -1, POWER_COUNT, app.settings.cyclic);
      menu.touch();
    } else if (down) {
      menu.powerIndex = moveIn(menu.powerIndex, +1, POWER_COUNT, app.settings.cyclic);
      menu.touch();
    } else if (ev == ButtonEvent::Back || ev == ButtonEvent::BackLong) {
      menu.screen = Screen::SettingsList; menu.settingsIndex = 4; menu.touch();
    } else if (ev == ButtonEvent::Ok) {
      if (menu.powerIndex == 0) {
        menu.keepAliveIndex = 0;
        menu.screen = Screen::KeepAliveMenu;
      } else {
        menu.sleepIndex = 0;
        menu.screen = Screen::SleepMenu;
      }
      menu.touch();
    }
    showPowerMenu();
    return;
  }

  if (menu.screen == Screen::KeepAliveMenu) {
    if (up) {
      menu.keepAliveIndex = moveIn(menu.keepAliveIndex, -1, KEEPALIVE_COUNT, app.settings.cyclic);
      menu.touch();
    } else if (down) {
      menu.keepAliveIndex = moveIn(menu.keepAliveIndex, +1, KEEPALIVE_COUNT, app.settings.cyclic);
      menu.touch();
    } else if (ev == ButtonEvent::Back || ev == ButtonEvent::BackLong) {
      menu.screen = Screen::PowerMenu; menu.powerIndex = 0; menu.touch();
    } else if (ev == ButtonEvent::Ok) {
      menu.settingOrigin = Setting::Power;
      if (menu.keepAliveIndex == 0) {
        menu.settingContext = SettingContext::KeepAlive;
        menu.settingTemp = app.settings.keepAlive ? 1 : 0;
      } else if (menu.keepAliveIndex == 1) {
        menu.settingContext = SettingContext::KeepAlivePeriod;
        menu.settingTemp = 0;
        for (uint8_t i = 0; i < KA_PERIODS_COUNT; ++i)
          if (KA_PERIODS_SEC[i] == app.settings.keepAlivePeriodSec) { menu.settingTemp = i; break; }
      } else if (menu.keepAliveIndex == 2) {
        menu.settingContext = SettingContext::KeepAliveDuration;
        menu.settingTemp = 0;
        for (uint8_t i = 0; i < KA_DURATIONS_COUNT; ++i)
          if (KA_DURATIONS_MS[i] == app.settings.keepAliveDurationMs) { menu.settingTemp = i; break; }
      } else {
        menu.settingContext = SettingContext::KeepAlivePower;
        menu.settingTemp = constrain((int)app.settings.keepAlivePowerIdx, 0, (int)KA_POWERS_COUNT - 1);
      }
      menu.screen = Screen::SettingBool;
      menu.touch();
    }
    showKeepAliveMenu();
    return;
  }

  if (menu.screen == Screen::SleepMenu) {
    if (up) {
      menu.sleepIndex = moveIn(menu.sleepIndex, -1, SLEEP_COUNT, app.settings.cyclic);
      menu.touch();
    } else if (down) {
      menu.sleepIndex = moveIn(menu.sleepIndex, +1, SLEEP_COUNT, app.settings.cyclic);
      menu.touch();
    } else if (ev == ButtonEvent::Back || ev == ButtonEvent::BackLong) {
      menu.screen = Screen::PowerMenu; menu.powerIndex = 1; menu.touch();
    } else if (ev == ButtonEvent::Ok) {
      if (menu.sleepIndex == 0) {
        menu.settingOrigin = Setting::Sleep;
        menu.settingContext = SettingContext::SleepTimeout;
        menu.settingTemp = 0;
        for (uint8_t i = 0; i < SLEEP_OPTIONS_COUNT; ++i)
          if (SLEEP_OPTIONS_MIN[i] == app.settings.sleepMin) { menu.settingTemp = i; break; }
        menu.screen = Screen::SettingBool;
      } else {
        // Второй пункт спящего режима — зарезервирован под будущую настройку.
        sound.error();
      }
      menu.touch();
    }
    showSleepMenu();
    return;
  }

  if (menu.screen == Screen::DisplayMenu) {
    if (up) {
      menu.displayIndex = moveIn(menu.displayIndex, -1, DISPLAY_COUNT, app.settings.cyclic);
      menu.touch();
    } else if (down) {
      menu.displayIndex = moveIn(menu.displayIndex, +1, DISPLAY_COUNT, app.settings.cyclic);
      menu.touch();
    } else if (ev == ButtonEvent::Back || ev == ButtonEvent::BackLong) {
      menu.screen = Screen::SettingsList; menu.settingsIndex = 0; menu.touch();
    } else if (ev == ButtonEvent::Ok) {
      beginSetting(DISPLAY_SETTINGS[menu.displayIndex]);
    }
    showDisplayMenu();
    return;
  }

  if (menu.screen == Screen::SystemMenu) {
    if (up) {
      menu.systemIndex = moveIn(menu.systemIndex, -1, SYSTEM_COUNT, app.settings.cyclic);
      menu.touch();
    } else if (down) {
      menu.systemIndex = moveIn(menu.systemIndex, +1, SYSTEM_COUNT, app.settings.cyclic);
      menu.touch();
    } else if (ev == ButtonEvent::Back || ev == ButtonEvent::BackLong) {
      menu.screen = Screen::SettingsList; menu.settingsIndex = 2; menu.touch();
    } else if (ev == ButtonEvent::Ok) {
      beginSetting(SYSTEM_SETTINGS[menu.systemIndex]);
    }
    showSystemMenu();
    return;
  }

  if (menu.screen == Screen::SettingBool) {
    int maxChoice = 1;
    bool multiChoice = true;
    switch (menu.settingContext) {
      case SettingContext::MainDisplay:       maxChoice = 1; break;
      case SettingContext::Extra:             maxChoice = 2; break;
      case SettingContext::UpdateInterval:    maxChoice = UPDATE_INTERVALS_COUNT - 1; break;
      case SettingContext::KeepAlivePeriod:   maxChoice = KA_PERIODS_COUNT - 1; break;
      case SettingContext::KeepAliveDuration: maxChoice = KA_DURATIONS_COUNT - 1; break;
      case SettingContext::KeepAlivePower:    maxChoice = KA_POWERS_COUNT - 1; break;
      case SettingContext::SleepTimeout:      maxChoice = SLEEP_OPTIONS_COUNT - 1; break;
      default: multiChoice = false; break;
    }
    if (up || down) {
      if (multiChoice) {
        menu.settingTemp += up ? -1 : 1;
        menu.settingTemp = constrain(menu.settingTemp, 0, maxChoice);
      } else if (menu.settingContext == SettingContext::Language) {
        menu.settingTemp = up ? 0 : 1;
      } else {
        menu.settingTemp = menu.settingTemp ? 0 : 1;
      }
      menu.touch();
    } else if (ev == ButtonEvent::Back || ev == ButtonEvent::BackLong) {
      returnFromSetting();
    } else if (ev == ButtonEvent::Ok) {
      applySetting();
      returnFromSetting();
    }
    showSetting();
    return;
  }

  if (menu.screen == Screen::SettingSlider) {
    if (up) changeSetting(+1);
    else if (down) changeSetting(-1);
    else if (ev == ButtonEvent::Back || ev == ButtonEvent::BackLong) {
      returnFromSetting();
    } else if (ev == ButtonEvent::Ok) {
      applySetting();
      returnFromSetting();
    }
    showSetting();
    return;
  }

  // ---------- SOUND ----------
  if (menu.screen == Screen::SoundMenu) {
    if (up) {
      menu.soundIndex = moveIn(menu.soundIndex, -1, 4, app.settings.cyclic);
      menu.touch();
    } else if (down) {
      menu.soundIndex = moveIn(menu.soundIndex, +1, 4, app.settings.cyclic);
      menu.touch();
    } else if (ev == ButtonEvent::Back || ev == ButtonEvent::BackLong) {
      menu.screen = Screen::SettingsList; menu.settingsIndex = 1; menu.touch();
    } else if (ev == ButtonEvent::Ok) {
      if (menu.soundIndex == 0) {
        menu.screen = Screen::SoundToggle;
        menu.settingTemp = app.settings.mute ? 0 : 1;
        menu.soundKind = 0;
      } else if (menu.soundIndex == 1) {
        menu.screen = Screen::SoundToggle;
        menu.settingTemp = app.settings.saveSound ? 1 : 0;
        menu.soundKind = 1;
      } else if (menu.soundIndex == 2) {
        menu.screen = Screen::SoundToggle;
        menu.settingTemp = app.settings.sensorSound ? 1 : 0;
        menu.soundKind = 2;
      } else {
        menu.screen = Screen::SoundSlider;
        menu.settingTemp = app.settings.clickLevel;
      }
      menu.touch();
    }
    showSound();
    return;
  }

  if (menu.screen == Screen::SoundToggle) {
    if (up || down) {
      menu.settingTemp = menu.settingTemp ? 0 : 1;
      menu.touch();
    } else if (ev == ButtonEvent::Back || ev == ButtonEvent::BackLong) {
      menu.screen = Screen::SoundMenu; menu.touch();
    } else if (ev == ButtonEvent::Ok) {
      if (menu.soundKind == 0) {
        app.settings.mute = menu.settingTemp == 0;
        sound.setMute(app.settings.mute);
      } else if (menu.soundKind == 1) {
        app.settings.saveSound = menu.settingTemp != 0;
        sound.setSaveEnabled(app.settings.saveSound);
      } else {
        app.settings.sensorSound = menu.settingTemp != 0;
        sound.setSensorEnabled(app.settings.sensorSound);
      }
      saveSoon(); acceptedAction();
      menu.screen = Screen::SoundMenu;
      menu.touch();
    }
    showSoundToggle();
    return;
  }

  if (menu.screen == Screen::SoundSlider) {
    if (up) {
      menu.settingTemp = constrain(menu.settingTemp + 1, 1, 5);
      sound.previewClick((uint8_t)menu.settingTemp);
      menu.touch();
    } else if (down) {
      menu.settingTemp = constrain(menu.settingTemp - 1, 1, 5);
      sound.previewClick((uint8_t)menu.settingTemp);
      menu.touch();
    } else if (ev == ButtonEvent::Back || ev == ButtonEvent::BackLong) {
      menu.screen = Screen::SoundMenu; menu.touch();
    } else if (ev == ButtonEvent::Ok) {
      app.settings.clickLevel = constrain(menu.settingTemp, 1, 5);
      saveSoon(); acceptedAction();
      menu.screen = Screen::SoundMenu; menu.touch();
    }

    char selected[16];
    snprintf(selected, sizeof(selected), "%u / 5", (unsigned)menu.settingTemp);
    display.settingSlider(app.settings.language,
      menu.breadcrumb,
      1, 5, menu.settingTemp, false, selected);
    return;
  }

  // ---------- ALERT STEP ----------
  if (menu.screen == Screen::AlertMenu) {
    if (up) {
      menu.alertIndex = moveIn(menu.alertIndex, -1, 2, app.settings.cyclic);
      menu.touch();
    } else if (down) {
      menu.alertIndex = moveIn(menu.alertIndex, +1, 2, app.settings.cyclic);
      menu.touch();
    } else if (ev == ButtonEvent::Back || ev == ButtonEvent::BackLong) {
      menu.screen = Screen::RootCarousel; menu.rootIndex = 2; menu.touch();
    } else if (ev == ButtonEvent::Ok) {
      if (menu.alertIndex == 0) {
        if (app.settings.alertStep > 0) {
          app.settings.alertStep = 0;
        } else {
          app.settings.alertStep = app.settings.alertStepPreset > 0 ? app.settings.alertStepPreset : 1;
        }
        saveSoon(); acceptedAction();
      } else {
        beginNumberEdit(EditContext::AlertStep, app.settings.alertStep, 4);
      }
      menu.touch();
    }
    showAlertMenu();
    return;
  }

  // ---------- CONFIRM ----------
  if (menu.screen == Screen::Confirm) {
    if (up || down) {
      menu.confirmYes = up;
      menu.touch();
    } else if (ev == ButtonEvent::Back || ev == ButtonEvent::BackLong) {
      if (menu.confirmType == 0) {
        menu.screen = Screen::RootCarousel; menu.rootIndex = 0;
      } else if (menu.confirmType == 1) {
        menu.screen = Screen::SettingsList; menu.settingsIndex = 5;
      } else {
        menu.screen = Screen::SlotActions;
      }
      menu.touch();
    } else if (ev == ButtonEvent::Ok) {
      if (menu.confirmYes) {
        if (menu.confirmType == 0) {
          app.rows = 0; targetFinishedBeeped = false; saveSoon(); acceptedAction(); menu.screen = Screen::Main;
        } else if (menu.confirmType == 1) {
          // Полный сброс: настройки, счётчик, слоты, цель, таймер + Wi-Fi-данные и URL обновлений.
          memory.factoryReset(app);   // NVS "knitcnt": значения по умолчанию
          net.factoryReset();         // NVS "netcfg": SSID/пароль/URL обновлений
          display.setBrightness(app.settings.brightness);
          hall.setLockMs(app.settings.sensorLockMs);
          sound.setMute(app.settings.mute);
          sound.setSaveEnabled(app.settings.saveSound);
          sound.setSensorEnabled(app.settings.sensorSound);
          resetTimer();
          targetFinishedBeeped = false;
          // После сброса Wi-Fi/сайт/автообновление выключены — гасим радио и отменяем сессии.
          net.apply(app.settings.wifiEnabled, app.settings.webEnabled);
          appLog.add("Factory reset OK");
          menu.screen = Screen::Main;
        } else {
          app.slots[menu.slotIndex] = 0; app.slotValid[menu.slotIndex] = false; saveSoon(); acceptedAction(); menu.screen = Screen::SlotActions;
        }
      } else {
        if (menu.confirmType == 0) { menu.screen = Screen::RootCarousel; menu.rootIndex = 0; }
        else if (menu.confirmType == 1) { menu.screen = Screen::SettingsList; menu.settingsIndex = 5; }
        else menu.screen = Screen::SlotActions;
      }
      menu.touch();
    }
    showConfirm();
    return;
  }

  if (menu.screen == Screen::About) {
    if (ev == ButtonEvent::Back || ev == ButtonEvent::BackLong) {
      menu.screen = Screen::SystemMenu; menu.systemIndex = 6; menu.touch();
    }
    display.aboutScreen(app.settings.language, menu.breadcrumb, net.syncTime());
    return;
  }

  if (menu.screen == Screen::UpdateMenu) {
    if (up) {
      menu.updateIndex = moveIn(menu.updateIndex, -1, 4, app.settings.cyclic);
      menu.touch();
    } else if (down) {
      menu.updateIndex = moveIn(menu.updateIndex, +1, 4, app.settings.cyclic);
      menu.touch();
    } else if (ev == ButtonEvent::Back || ev == ButtonEvent::BackLong) {
      menu.screen = Screen::SystemMenu; menu.systemIndex = 5; menu.touch();
    } else if (ev == ButtonEvent::Ok) {
      if (menu.updateIndex == 0) {
        net.startCheck();
        const Net::OtaResult res = net.takeResult();
        if (res != Net::OtaResult::None) showOtaResult(res);
      } else if (menu.updateIndex == 1) {
        // Принудительное обновление: без проверки version.txt, сразу качаем прошивку.
        net.startForceUpdate();
        const Net::OtaResult res = net.takeResult();
        if (res != Net::OtaResult::None) showOtaResult(res);
      } else if (menu.updateIndex == 2) {
        menu.settingOrigin = Setting::Updates;
        menu.settingContext = SettingContext::AutoUpdate;
        menu.settingTemp = app.settings.autoUpdate ? 1 : 0;
        menu.screen = Screen::SettingBool;
      } else {
        menu.settingOrigin = Setting::Updates;
        menu.settingContext = SettingContext::UpdateInterval;
        int idx = 0;
        for (uint8_t i = 0; i < UPDATE_INTERVALS_COUNT; ++i)
          if (UPDATE_INTERVALS_MIN[i] == app.settings.updateIntervalMin) { idx = i; break; }
        menu.settingTemp = idx;
        menu.screen = Screen::SettingBool;
      }
      menu.touch();
    }
    showUpdateMenu();
    return;
  }

  if (menu.screen == Screen::Message) {
    if (ev == ButtonEvent::Back || ev == ButtonEvent::BackLong) {
      menu.screen = Screen::UpdateMenu; menu.touch();
    }
    display.message(app.settings.language, menu.breadcrumb, menu.msgLine1, menu.msgLine2);
    return;
  }

  if (menu.screen == Screen::WiFiScreen) {
    if (ev == ButtonEvent::Back || ev == ButtonEvent::BackLong) {
      menu.screen = Screen::SystemMenu; menu.systemIndex = 4;
      // Выход с экрана WI-FI возвращает радио к состоянию по настройкам.
      net.apply(app.settings.wifiEnabled, app.settings.webEnabled);
      menu.touch();
    } else if (ev == ButtonEvent::Ok) {
      // Короткое OK — своя точка доступа для ввода логина/пароля.
      net.startAp();
      menu.touch();
    } else if (ev == ButtonEvent::OkLong) {
      // Длинное OK — подключение к сохранённой сети.
      if (net.ssid().length() > 0) {
        net.connectSaved();
      } else {
        sound.error();
      }
      menu.touch();
    }

    char status[40];
    if (net.connected()) {
      snprintf(status, sizeof(status), "IP: %s", net.ip().c_str());
    } else if (net.state() == Net::State::Ap) {
      snprintf(status, sizeof(status), "%s", txt(app.settings.language, Txt::WIFI_AP_MODE));
    } else if (net.state() == Net::State::Connecting) {
      snprintf(status, sizeof(status), "%s", txt(app.settings.language, Txt::WIFI_CONNECTING));
    } else {
      snprintf(status, sizeof(status), "%s", txt(app.settings.language, Txt::WIFI_OFFLINE));
    }

    char ssidLine[48];
    char passLine[48];
    if (net.state() == Net::State::Ap) {
      // В режиме точки доступа показываем данные своей сети устройства.
      snprintf(ssidLine, sizeof(ssidLine),
               txt(app.settings.language, Txt::WIFI_SSID_FMT), WIFI_AP_NAME);
      snprintf(passLine, sizeof(passLine),
               txt(app.settings.language, Txt::WIFI_PASS_FMT), WIFI_AP_PASSWORD);
    } else {
      // Показываем сохранённую сеть (логин и пароль).
      snprintf(ssidLine, sizeof(ssidLine),
               txt(app.settings.language, Txt::WIFI_SSID_FMT),
               net.ssid().length() > 0 ? net.ssid().c_str() : "-");
      snprintf(passLine, sizeof(passLine),
               txt(app.settings.language, Txt::WIFI_PASS_FMT),
               net.pass().length() > 0 ? net.pass().c_str() : "-");
    }

    display.wifiScreen(app.settings.language, menu.breadcrumb,
      status, ssidLine, passLine,
      txt(app.settings.language, Txt::WIFI_HINT_AP),
      txt(app.settings.language, Txt::WIFI_HINT_OK_CONNECT));
    return;
  }
}
