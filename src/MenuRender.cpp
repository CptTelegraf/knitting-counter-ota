#include "MenuRender.h"

static const Txt ROOT_ITEMS[] = {
  Txt::ROOT_RESET, Txt::ROOT_TIMER, Txt::ROOT_TARGET,
  Txt::ROOT_MEMORY, Txt::ROOT_SETTINGS, Txt::ROOT_ALERT, Txt::ROOT_WIFI
};

static const Txt SETTINGS_ITEMS[] = {
  Txt::SET_DISPLAY, Txt::SET_SOUND, Txt::SET_SYSTEM, Txt::SET_SENSOR_LOCK, Txt::SET_FACTORY_RESET
};

static const Txt DISPLAY_ITEMS[] = {
  Txt::SET_BRIGHTNESS, Txt::SET_SLEEP, Txt::SET_MAIN_DISPLAY, Txt::SET_DIGITS, Txt::SET_EXTRA
};

static const Txt SYSTEM_ITEMS[] = {
  Txt::SET_LANGUAGE, Txt::SET_CONFIRM, Txt::SET_CYCLIC, Txt::SET_WEB,
  Txt::SET_WIFI, Txt::SET_UPDATES, Txt::SET_ABOUT
};

static bool savedIconVisible() {
  return (int32_t)(menu.actionSavedUntil - millis()) > 0;
}

uint8_t activeSlotCount() {
  uint8_t highest = 0;
  for (uint8_t i = 0; i < MAX_SLOTS; ++i) {
    if (app.slotValid[i]) highest = i + 1;
  }
  uint8_t n = MIN_SLOTS;
  if (highest + 1 > n) n = highest + 1;
  if (n > MAX_SLOTS) n = MAX_SLOTS;
  return n;
}

void showRoot() {
  const char* list[ROOT_COUNT];
  for (uint8_t i = 0; i < ROOT_COUNT; ++i)
    list[i] = txt(app.settings.language, ROOT_ITEMS[i]);
  // Последний пункт — быстрый тумблер Wi-Fi с текущим состоянием.
  char wifiItem[24];
  snprintf(wifiItem, sizeof(wifiItem), "%s: %s",
           txt(app.settings.language, Txt::ROOT_WIFI),
           txt(app.settings.language, app.settings.wifiEnabled ? Txt::STATE_ON : Txt::STATE_OFF));
  list[ROOT_COUNT - 1] = wifiItem;
  display.verticalList(app.settings.language,
    menu.breadcrumb,
    list, ROOT_COUNT, menu.rootIndex, nullptr, false, true);
}

void showTimerMenu() {
  char state[24];
  snprintf(state, sizeof(state), "%s",
           txt(app.settings.language,
               app.settings.timerEnabled ? Txt::STATE_ON : Txt::STATE_OFF));
  const char* items[2] = {
    state,
    txt(app.settings.language, Txt::TIMER_SET_TIME)
  };
  char corner[12];
  snprintf(corner, sizeof(corner), "%02lu:%02lu",
           (unsigned long)(app.settings.timerPresetSec / 3600UL),
           (unsigned long)((app.settings.timerPresetSec / 60UL) % 60UL));
  display.verticalList(app.settings.language,
    menu.breadcrumb,
    items, 2, menu.timerIndex, corner, savedIconVisible(), true);
}

void showTargetMenu() {
  char state[24];
  snprintf(state, sizeof(state), "%s",
           txt(app.settings.language,
               app.settings.targetEnabled ? Txt::STATE_ON : Txt::STATE_OFF));
  const char* items[3] = {
    state,
    txt(app.settings.language, Txt::TARGET_SET_VALUE),
    txt(app.settings.language, Txt::TARGET_FROM_SLOT)
  };
  char corner[16];
  snprintf(corner, sizeof(corner), "%ld", (long)app.settings.target);
  display.verticalList(app.settings.language,
    menu.breadcrumb,
    items, 3, menu.targetIndex, corner, savedIconVisible(), true);
}

void showTargetSlots() {
  static char items[MAX_SLOTS][32];
  const uint8_t n = activeSlotCount();
  for (uint8_t i = 0; i < n; ++i) {
    if (app.slotValid[i])
      snprintf(items[i], sizeof(items[i]), txt(app.settings.language, Txt::TARGET_FMT_SLOT_VAL), i + 1, (long)app.slots[i]);
    else
      snprintf(items[i], sizeof(items[i]), txt(app.settings.language, Txt::TARGET_FMT_SLOT_EMPTY), i + 1);
  }
  const char* list[MAX_SLOTS];
  for (uint8_t i = 0; i < n; ++i) list[i] = items[i];
  char corner[8]; snprintf(corner, sizeof(corner), "S%u", menu.targetSlotIndex + 1);
  display.verticalList(app.settings.language,
    menu.breadcrumb,
    list, n, menu.targetSlotIndex, corner);
}

void showSlots() {
  static char items[MAX_SLOTS][32];
  const uint8_t n = activeSlotCount();
  for (uint8_t i = 0; i < n; ++i) {
    if (app.slotValid[i])
      snprintf(items[i], sizeof(items[i]), txt(app.settings.language, Txt::TARGET_FMT_SLOT_VAL), i + 1, (long)app.slots[i]);
    else
      snprintf(items[i], sizeof(items[i]), txt(app.settings.language, Txt::TARGET_FMT_SLOT_EMPTY), i + 1);
  }
  const char* list[MAX_SLOTS];
  for (uint8_t i = 0; i < n; ++i) list[i] = items[i];
  char corner[8]; snprintf(corner, sizeof(corner), "S%u", menu.slotIndex + 1);
  display.verticalList(app.settings.language,
    menu.breadcrumb,
    list, n, menu.slotIndex, corner, savedIconVisible());
}

void showSlotActions() {
  const char* list[5] = {
    txt(app.settings.language, Txt::SLOT_ACT_SAVE),
    txt(app.settings.language, Txt::SLOT_ACT_LOAD),
    txt(app.settings.language, Txt::SLOT_ACT_SWAP),
    txt(app.settings.language, Txt::SLOT_ACT_MANUAL),
    txt(app.settings.language, Txt::SLOT_ACT_DELETE)
  };
  char corner[8]; snprintf(corner, sizeof(corner), "S%u", menu.slotIndex + 1);
  display.verticalList(app.settings.language,
    menu.breadcrumb,
    list, 5, menu.slotActionIndex, corner, savedIconVisible(), true);
}


void showSettings() {
  const char* list[SETTINGS_COUNT];
  for (uint8_t i = 0; i < SETTINGS_COUNT; ++i)
    list[i] = txt(app.settings.language, SETTINGS_ITEMS[i]);
  display.verticalList(app.settings.language,
    menu.breadcrumb,
    list, SETTINGS_COUNT, menu.settingsIndex, nullptr, (int32_t)(menu.actionSavedUntil - millis()) > 0, true);
}

void showDisplayMenu() {
  const char* list[DISPLAY_COUNT];
  for (uint8_t i = 0; i < DISPLAY_COUNT; ++i)
    list[i] = txt(app.settings.language, DISPLAY_ITEMS[i]);
  display.verticalList(app.settings.language,
    menu.breadcrumb,
    list, DISPLAY_COUNT, menu.displayIndex, nullptr, false, true);
}

void showSystemMenu() {
  const char* list[SYSTEM_COUNT];
  for (uint8_t i = 0; i < SYSTEM_COUNT; ++i)
    list[i] = txt(app.settings.language, SYSTEM_ITEMS[i]);
  display.verticalList(app.settings.language,
    menu.breadcrumb,
    list, SYSTEM_COUNT, menu.systemIndex, nullptr, false, true);
}

void showSetting() {
  if (menu.settingContext == SettingContext::Language) {
    const char* list[2] = {
      txt(app.settings.language, Txt::LANG_RU),
      txt(app.settings.language, Txt::LANG_EN)
    };
    display.choiceList(app.settings.language,
      menu.breadcrumb,
      list, 2, (uint8_t)menu.settingTemp,
      (app.settings.language == Language::EN) ? 1 : 0);
    return;
  }

  if (menu.settingContext == SettingContext::Confirmation) {
    display.toggleScreen(app.settings.language,
      menu.breadcrumb,
      app.settings.confirm, menu.settingTemp != 0, savedIconVisible());
    return;
  }

  if (menu.settingContext == SettingContext::MainDisplay) {
    const char* list[2] = {
      txt(app.settings.language, Txt::MAIN_MODE_COUNT),
      txt(app.settings.language, Txt::MAIN_MODE_REMAINING)
    };
    display.choiceList(app.settings.language,
      menu.breadcrumb,
      list, 2, (uint8_t)menu.settingTemp,
      (uint8_t)app.settings.mainDisplay);
    return;
  }

  if (menu.settingContext == SettingContext::Extra) {
    const char* list[3] = {
      txt(app.settings.language, Txt::EXTRA_NONE),
      txt(app.settings.language, Txt::EXTRA_PROGRESS),
      txt(app.settings.language, Txt::EXTRA_PERCENT)
    };
    display.choiceList(app.settings.language,
      menu.breadcrumb,
      list, 3, (uint8_t)menu.settingTemp,
      (uint8_t)app.settings.mainExtra);
    return;
  }

  if (menu.settingContext == SettingContext::Web) {
    display.toggleScreen(app.settings.language,
      menu.breadcrumb,
      app.settings.webEnabled, menu.settingTemp != 0, savedIconVisible());
    return;
  }

  if (menu.settingContext == SettingContext::Cyclic) {
    display.toggleScreen(app.settings.language,
      menu.breadcrumb,
      app.settings.cyclic, menu.settingTemp != 0, savedIconVisible());
    return;
  }

  int32_t mn = 0, mx = 20; bool tenth = false; char selected[32]; selected[0] = 0;
  switch (menu.settingOrigin) {
    case Setting::Digits: mn = 2; mx = 5; snprintf(selected, sizeof(selected), "%ld", (long)menu.settingTemp); break;
    case Setting::Sleep: mn = 0; mx = 20; snprintf(selected, sizeof(selected), txt(app.settings.language, Txt::FMT_SLEEP_MIN), (long)menu.settingTemp); break;
    case Setting::Brightness: mn = 1; mx = 5; snprintf(selected, sizeof(selected), "%ld / 5", (long)menu.settingTemp); break;
    case Setting::SensorLock: mn = 0; mx = 50; tenth = true; snprintf(selected, sizeof(selected), "%ld.%ld s", (long)(menu.settingTemp / 10), (long)(menu.settingTemp % 10)); break;
    default: break;
  }
  display.settingSlider(app.settings.language,
    menu.breadcrumb, mn, mx, menu.settingTemp, tenth, selected);
}


void showSound() {
  const char* list[4] = {
    txt(app.settings.language, Txt::SOUND_MASTER),
    txt(app.settings.language, Txt::SOUND_SAVE),
    txt(app.settings.language, Txt::SOUND_SENSOR),
    txt(app.settings.language, Txt::SOUND_CLICK_VOLUME)
  };
  display.verticalList(app.settings.language,
    menu.breadcrumb,
    list, 4, menu.soundIndex, nullptr, false, true);
}

void showSoundToggle() {
  bool current;
  switch (menu.soundKind) {
    case 0: current = !app.settings.mute; break;
    case 1: current = app.settings.saveSound; break;
    default: current = app.settings.sensorSound; break;
  }
  display.toggleScreen(app.settings.language, menu.breadcrumb, current, menu.settingTemp != 0, savedIconVisible());
}

void showAlertMenu() {
  char state[24];
  snprintf(state, sizeof(state), "%s",
    txt(app.settings.language,
        app.settings.alertStep > 0 ? Txt::STATE_ON : Txt::STATE_OFF));
  const char* items[2] = {
    state,
    txt(app.settings.language, Txt::ALERT_SET_STEP)
  };
  char corner[16]; snprintf(corner, sizeof(corner), "%u", app.settings.alertStep);
  display.verticalList(app.settings.language,
    menu.breadcrumb,
    items, 2, menu.alertIndex, corner, savedIconVisible(), true);
}

void showConfirm() {
  const char* title = menu.confirmType == 0
    ? txt(app.settings.language, Txt::CONFIRM_RESET_ROWS)
    : menu.confirmType == 1
      ? txt(app.settings.language, Txt::CONFIRM_FACTORY)
      : txt(app.settings.language, Txt::CONFIRM_DELETE_SLOT);
  display.confirmScreen(app.settings.language, title, menu.confirmYes);
}

static const char* updateIntervalLabel(Language lang, uint32_t min) {
  static char b[16];
  if (min < 60) snprintf(b, sizeof(b), "%lu %s", (unsigned long)min, txt(lang, Txt::UPD_MIN));
  else snprintf(b, sizeof(b), "%lu %s", (unsigned long)(min / 60), txt(lang, Txt::UPD_HOUR));
  return b;
}

void showUpdateMenu() {
  char autoState[28];
  snprintf(autoState, sizeof(autoState), "%s: %s",
           txt(app.settings.language, Txt::UPD_AUTO),
           txt(app.settings.language, app.settings.autoUpdate ? Txt::STATE_ON : Txt::STATE_OFF));
  char intLabel[28];
  snprintf(intLabel, sizeof(intLabel), "%s: %s",
           txt(app.settings.language, Txt::UPD_INTERVAL),
           updateIntervalLabel(app.settings.language, app.settings.updateIntervalMin));
  const char* items[3] = {
    txt(app.settings.language, Txt::UPD_CHECK),
    autoState,
    intLabel
  };
  display.verticalList(app.settings.language,
    menu.breadcrumb,
    items, 3, menu.updateIndex, nullptr, false, true);
}

