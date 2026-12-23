#pragma once
#include "Config.h"

// Centralized UI texts. All user-visible strings come from here via txt(lang, id).
// This keeps translations in one place instead of scattered inline pairs.

enum class Txt : uint16_t {
  APP_NAME,
  APP_VERSION,
  SPLASH_TITLE,
  SPLASH_SUBTITLE,
  MENU_TITLE,

  STATE_ON,
  STATE_OFF,
  CONFIRM_YES,
  CONFIRM_NO,

  ROOT_RESET,
  ROOT_TIMER,
  ROOT_TARGET,
  ROOT_MEMORY,
  ROOT_SETTINGS,
  ROOT_ALERT,
  ROOT_WIFI,
  ROOT_LOG,

  SETTINGS_TITLE,
  SET_LANGUAGE,
  SET_DIGITS,
  SET_SLEEP,
  SET_BRIGHTNESS,
  SET_SENSOR_LOCK,
  SET_CONFIRM,
  SET_MAIN_DISPLAY,
  SET_SOUND,
  SET_WIFI,
  SET_FACTORY_RESET,
  SET_ABOUT,

  TIMER_TITLE,
  TIMER_SET_TIME,

  TARGET_TITLE,
  TARGET_SET_VALUE,
  TARGET_FROM_SLOT,
  TARGET_FMT_SLOT_VAL,
  TARGET_FMT_SLOT_EMPTY,

  MEMORY_TITLE,
  SLOT_ACT_SAVE,
  SLOT_ACT_LOAD,
  SLOT_ACT_SWAP,
  SLOT_ACT_MANUAL,
  SLOT_ACT_DELETE,

  SOUND_TITLE,
  SOUND_MASTER,
  SOUND_SAVE,
  SOUND_SENSOR,
  SOUND_CLICK_VOLUME,

  ALERT_TITLE,
  ALERT_SET_STEP,
  ALERT_STEP_FMT,

  CONFIRM_RESET_ROWS,
  CONFIRM_FACTORY,
  CONFIRM_DELETE_SLOT,

  MAIN_MODE_COUNT,
  MAIN_MODE_REMAINING,
  MAIN_MODE_PROGRESS,
  MAIN_MODE_PERCENT,

  LANG_RU,
  LANG_EN,

  ABOUT_TITLE,
  ABOUT_LINE1,
  ABOUT_LINE2,
  ABOUT_LINE3,
  ABOUT_TIME_FMT,

  WIFI_TITLE,
  WIFI_AP_NAME,
  WIFI_CONNECTED,
  WIFI_DISCONNECTED,
  WIFI_IP_FMT,
  WIFI_OTA_HINT,

  FMT_SLEEP_MIN,
  TARGET_CORNER_FMT,

  HINT_EDIT_SAVE,
  HINT_EDIT_NEXT,
  HINT_SELECT_OK,
  HINT_CHANGE_OK,
  HINT_SLIDER_SAVE,
  HINT_BACK,

  SET_WEB,
  WIFI_OFFLINE,
  WIFI_CONNECTING,
  WIFI_HINT_AP,
  WEB_SECTION_COUNTER,
  WEB_SECTION_TIMER,
  WEB_SECTION_BATTERY,
  WEB_SECTION_SETTINGS,
  WEB_SECTION_SLOTS,
  WEB_SECTION_NETWORK,
  WEB_ROWS,
  WEB_TARGET,
  WEB_REMAINING,
  WEB_VOLTAGE,
  WEB_YES,
  WEB_NO,
  WEB_UPLOAD_FW,
  WEB_OTA_HINT,

  WIFI_AP_MODE,
  WIFI_AP_TITLE,
  WIFI_AP_SSID,
  WIFI_AP_PASS,
  WIFI_AP_SAVE,
  WIFI_SAVED,

  SET_CYCLIC,
  SET_UPDATES,

  SET_DISPLAY,
  SET_SYSTEM,
  DISPLAY_TITLE,
  SYSTEM_TITLE,

  SET_EXTRA,
  EXTRA_TITLE,
  EXTRA_NONE,
  EXTRA_PROGRESS,
  EXTRA_PERCENT,

  WIFI_SSID_FMT,
  WIFI_PASS_FMT,
  WIFI_HINT_OK_CONNECT,

  WEB_ALL_VARS,
  WEB_SAVE,
  WEB_SLOT_VALID,
  WEB_BACK,
  WEB_FW_URL,
  WEB_VER_URL,
  WEB_UPDATE_BY_URL,
  WEB_CHECK_UPDATE,
  WEB_FILE_UPLOAD,
  WEB_UPDATING,
  WEB_UP_TO_DATE,
  WEB_UPDATE_AVAILABLE,
  WEB_UPDATE_ERROR,
  OTA_CHECKING,
  OTA_UPDATING,

  UPDATES_TITLE,
  UPD_CHECK,
  UPD_FORCE,
  UPD_AUTO,
  UPD_INTERVAL,
  UPD_MIN,
  UPD_HOUR,
  MSG_NO_INTERNET,
  MSG_NO_UPDATE,

  SET_POWER,
  POWER_TITLE,
  KA_TITLE,
  KA_PERIOD,
  KA_DURATION,
  KA_POWER,
  KA_FMT_SEC,
  KA_FMT_MS,
  KA_FMT_DBM,
  SLEEP_MODE,
  SLEEP_RESERVED,
  LOG_TITLE,
  LOG_EMPTY,

  COUNT
};

inline const char* txt(Language lang, Txt id) {
  const bool ru = (lang == Language::RU);
  switch (id) {
    case Txt::APP_NAME: return ru ? "Счетовод" : "Knitting Counter";
    case Txt::APP_VERSION: return "v0.9.7";
    case Txt::SPLASH_TITLE: return ru ? "КОМП v0.9.7" : "COUNTER v0.9.7";
    case Txt::SPLASH_SUBTITLE: return ru ? "ВЯЗАЛЬНЫЙ" : "KNITTING";
    case Txt::MENU_TITLE: return ru ? "МЕНЮ" : "MENU";

    case Txt::STATE_ON: return ru ? "Включено" : "Enabled";
    case Txt::STATE_OFF: return ru ? "Выключено" : "Disabled";
    case Txt::CONFIRM_YES: return ru ? "ДА" : "YES";
    case Txt::CONFIRM_NO: return ru ? "НЕТ" : "NO";

    case Txt::ROOT_RESET: return ru ? "Сбросить ряды" : "RESET ROWS";
    case Txt::ROOT_TIMER: return ru ? "Временной таймер" : "TIME TIMER";
    case Txt::ROOT_TARGET: return ru ? "Цель по рядам" : "ROW TARGET";
    case Txt::ROOT_MEMORY: return ru ? "Память" : "MEMORY";
    case Txt::ROOT_SETTINGS: return ru ? "Настройки устройства" : "DEVICE SETTINGS";
    case Txt::ROOT_ALERT: return ru ? "Сигнал через шаги" : "STEP SIGNAL";
    case Txt::ROOT_WIFI: return "Wi-Fi";
    case Txt::ROOT_LOG: return ru ? "Лог" : "Log";

    case Txt::SETTINGS_TITLE: return ru ? "НАСТРОЙКИ" : "SETTINGS";
    case Txt::SET_LANGUAGE: return ru ? "Язык" : "LANGUAGE";
    case Txt::SET_DIGITS: return ru ? "Разрядность" : "START DIGITS";
    case Txt::SET_SLEEP: return ru ? "Автовыключение" : "Auto power-off";
    case Txt::SET_BRIGHTNESS: return ru ? "Яркость" : "SCREEN BRIGHT";
    case Txt::SET_SENSOR_LOCK: return ru ? "Пауза датчика" : "SENSOR LOCK";
    case Txt::SET_CONFIRM: return ru ? "Подтверждения" : "CONFIRMATION";
    case Txt::SET_MAIN_DISPLAY: return ru ? "Главный экран" : "MAIN DISPLAY";
    case Txt::SET_SOUND: return ru ? "Звук" : "SOUND";
    case Txt::SET_WIFI: return "WI-FI";
    case Txt::SET_FACTORY_RESET: return ru ? "Сброс настроек" : "FACTORY RESET";
    case Txt::SET_ABOUT: return ru ? "О программе" : "ABOUT";

    case Txt::TIMER_TITLE: return ru ? "ВРЕМЕННОЙ ТАЙМЕР" : "TIME TIMER";
    case Txt::TIMER_SET_TIME: return ru ? "Задать время" : "Set time";

    case Txt::TARGET_TITLE: return ru ? "ЦЕЛЬ ПО РЯДАМ" : "ROW TARGET";
    case Txt::TARGET_SET_VALUE: return ru ? "Задать значение" : "Set value";
    case Txt::TARGET_FROM_SLOT: return ru ? "Из слота" : "From slot";
    case Txt::TARGET_FMT_SLOT_VAL: return ru ? "Слот %u   %ld" : "Slot %u   %ld";
    case Txt::TARGET_FMT_SLOT_EMPTY: return ru ? "Слот %u   ---" : "Slot %u   ---";

    case Txt::MEMORY_TITLE: return ru ? "ПАМЯТЬ" : "MEMORY";
    case Txt::SLOT_ACT_SAVE: return ru ? "Сохранить" : "Save";
    case Txt::SLOT_ACT_LOAD: return ru ? "Загрузить" : "Load";
    case Txt::SLOT_ACT_SWAP: return ru ? "Поменять" : "Swap";
    case Txt::SLOT_ACT_MANUAL: return ru ? "Ввести вруч." : "Manual input";
    case Txt::SLOT_ACT_DELETE: return ru ? "Удалить" : "Delete";

    case Txt::SOUND_TITLE: return ru ? "ЗВУК" : "SOUND";
    case Txt::SOUND_MASTER: return ru ? "Общий звук" : "Master sound";
    case Txt::SOUND_SAVE: return ru ? "Звук сохранения" : "Save sound";
    case Txt::SOUND_SENSOR: return ru ? "Звук датчика" : "Sensor sound";
    case Txt::SOUND_CLICK_VOLUME: return ru ? "Громкость клика" : "Click volume";

    case Txt::ALERT_TITLE: return ru ? "СИГНАЛ ЧЕРЕЗ ШАГИ" : "STEP SIGNAL";
    case Txt::ALERT_SET_STEP: return ru ? "Задать шаг" : "Set step";
    case Txt::ALERT_STEP_FMT: return ru ? "Шаг %u" : "Step %u";

    case Txt::CONFIRM_RESET_ROWS: return ru ? "Сбросить ряды?" : "Reset rows?";
    case Txt::CONFIRM_FACTORY: return ru ? "Сбросить настройки?" : "Factory reset?";
    case Txt::CONFIRM_DELETE_SLOT: return ru ? "Удалить слот?" : "Delete slot?";

    case Txt::MAIN_MODE_COUNT: return ru ? "Счётчик" : "Count";
    case Txt::MAIN_MODE_REMAINING: return ru ? "Осталось" : "Remaining";
    case Txt::MAIN_MODE_PROGRESS: return ru ? "Прогресс" : "Progress";
    case Txt::MAIN_MODE_PERCENT: return ru ? "Процент" : "Percent";

    case Txt::LANG_RU: return ru ? "Русский" : "Russian";
    case Txt::LANG_EN: return "English";

    case Txt::ABOUT_TITLE: return ru ? "О ПРОГРАММЕ" : "ABOUT";
    case Txt::ABOUT_LINE1: return ru ? "Название: Счетовод" : "Name: Knitting Counter";
    case Txt::ABOUT_LINE2: return ru ? "Версия: 0.9.7" : "Version: 0.9.7";
    case Txt::ABOUT_LINE3: return ru ? "Автор: Савинецкий С.В." : "Author: S.V. Savinetskiy";
    case Txt::ABOUT_TIME_FMT: return ru ? "Время: %s" : "Time: %s";

    case Txt::WIFI_TITLE: return "WI-FI";
    case Txt::WIFI_AP_NAME: return "Knitting-Counter-Setup";
    case Txt::WIFI_CONNECTED: return ru ? "Подключено" : "Connected";
    case Txt::WIFI_DISCONNECTED: return ru ? "Точка доступа" : "Access point";
    case Txt::WIFI_IP_FMT: return "IP: %s";
    case Txt::WIFI_OTA_HINT: return ru ? "OTA по Wi-Fi активен" : "OTA over Wi-Fi active";

    case Txt::FMT_SLEEP_MIN: return ru ? "%ld мин" : "%ld min";
    case Txt::TARGET_CORNER_FMT: return ru ? "Цель %ld" : "Target %ld";

    case Txt::HINT_EDIT_SAVE: return ru ? "Удерж. OK = сохр." : "Hold OK = save";
    case Txt::HINT_EDIT_NEXT: return ru ? "Удерж. OK = сохр." : "Hold OK = save";
    case Txt::HINT_SELECT_OK: return ru ? "Вверх/Вниз выбрать  OK" : "Up/Down select  OK";
    case Txt::HINT_CHANGE_OK: return ru ? "Вверх/Вниз изменить  OK" : "Up/Down change  OK";
    case Txt::HINT_SLIDER_SAVE: return ru ? "Вверх/Вниз выбор  OK" : "Up/Down select  OK";
    case Txt::HINT_BACK: return ru ? "НАЗАД" : "BACK";

    case Txt::SET_WEB: return ru ? "Веб-сайт" : "WEBSITE";
    case Txt::WIFI_OFFLINE: return ru ? "Не подключено" : "Offline";
    case Txt::WIFI_CONNECTING: return ru ? "Подключение..." : "Connecting...";
    case Txt::WIFI_HINT_AP: return ru ? "OK=точка доступа" : "OK=access point";
    case Txt::WEB_SECTION_COUNTER: return ru ? "Счётчик" : "Counter";
    case Txt::WEB_SECTION_TIMER: return ru ? "Таймер" : "Timer";
    case Txt::WEB_SECTION_BATTERY: return ru ? "Батарея" : "Battery";
    case Txt::WEB_SECTION_SETTINGS: return ru ? "Настройки" : "Settings";
    case Txt::WEB_SECTION_SLOTS: return ru ? "Слоты памяти" : "Memory slots";
    case Txt::WEB_SECTION_NETWORK: return ru ? "Сеть" : "Network";
    case Txt::WEB_ROWS: return ru ? "Ряды" : "Rows";
    case Txt::WEB_TARGET: return ru ? "Цель" : "Target";
    case Txt::WEB_REMAINING: return ru ? "Осталось" : "Remaining";
    case Txt::WEB_VOLTAGE: return ru ? "Напряжение" : "Voltage";
    case Txt::WEB_YES: return ru ? "Да" : "Yes";
    case Txt::WEB_NO: return ru ? "Нет" : "No";
    case Txt::WEB_UPLOAD_FW: return ru ? "Обновить прошивку" : "Update firmware";
    case Txt::WEB_OTA_HINT: return ru ? "OTA: PlatformIO/VSCode" : "OTA: PlatformIO/VSCode";

    case Txt::WIFI_AP_MODE: return ru ? "Точка доступа" : "Access point";
    case Txt::WIFI_AP_TITLE: return ru ? "Настройка Wi-Fi" : "Wi-Fi Setup";
    case Txt::WIFI_AP_SSID: return ru ? "Сеть (SSID)" : "Network (SSID)";
    case Txt::WIFI_AP_PASS: return ru ? "Пароль" : "Password";
    case Txt::WIFI_AP_SAVE: return ru ? "Сохранить" : "Save";
    case Txt::WIFI_SAVED: return ru ? "Сохранено. Подключаюсь..." : "Saved. Connecting...";

    case Txt::SET_CYCLIC: return ru ? "Меню по кругу" : "Wrap menu";
    case Txt::SET_UPDATES: return ru ? "Обновления" : "Updates";

    case Txt::SET_DISPLAY: return ru ? "Экран" : "Display";
    case Txt::SET_SYSTEM: return ru ? "Система" : "System";
    case Txt::DISPLAY_TITLE: return ru ? "ЭКРАН" : "DISPLAY";
    case Txt::SYSTEM_TITLE: return ru ? "СИСТЕМА" : "SYSTEM";

    case Txt::SET_EXTRA: return ru ? "Экран-дополнительно" : "Display extras";
    case Txt::EXTRA_TITLE: return ru ? "ЭКРАН-ДОПОЛНИТЕЛЬНО" : "DISPLAY EXTRAS";
    case Txt::EXTRA_NONE: return ru ? "Пусто" : "Nothing";
    case Txt::EXTRA_PROGRESS: return ru ? "Полоса прогресса" : "Progress bar";
    case Txt::EXTRA_PERCENT: return ru ? "Процент" : "Percent";

    case Txt::WIFI_SSID_FMT: return ru ? "Сеть: %s" : "Network: %s";
    case Txt::WIFI_PASS_FMT: return ru ? "Пароль: %s" : "Password: %s";
    case Txt::WIFI_HINT_OK_CONNECT: return ru ? "Удерж.OK=подключение" : "Hold OK=connect";

    case Txt::WEB_ALL_VARS: return ru ? "Все переменные" : "All variables";
    case Txt::WEB_SAVE: return ru ? "Сохранить" : "Save";
    case Txt::WEB_SLOT_VALID: return ru ? "заполнен" : "filled";
    case Txt::WEB_BACK: return ru ? "Назад" : "Back";
    case Txt::WEB_FW_URL: return ru ? "URL прошивки" : "Firmware URL";
    case Txt::WEB_VER_URL: return ru ? "URL версии" : "Version URL";
    case Txt::WEB_UPDATE_BY_URL: return ru ? "Обновление по URL" : "Update by URL";
    case Txt::WEB_CHECK_UPDATE: return ru ? "Проверить обновление" : "Check for update";
    case Txt::WEB_FILE_UPLOAD: return ru ? "Загрузка файла" : "File upload";
    case Txt::WEB_UPDATING: return ru ? "Обновление... устройство перезагрузится" : "Updating... device will reboot";
    case Txt::WEB_UP_TO_DATE: return ru ? "Обновлений нет" : "Up to date";
    case Txt::WEB_UPDATE_AVAILABLE: return ru ? "Доступна новая версия" : "Update available";
    case Txt::WEB_UPDATE_ERROR: return ru ? "Ошибка проверки обновления" : "Update check failed";

    case Txt::OTA_CHECKING: return ru ? "Поиск обновления..." : "Checking for update...";
    case Txt::OTA_UPDATING: return ru ? "Идет обновление..." : "Updating...";

    case Txt::UPDATES_TITLE: return ru ? "ОБНОВЛЕНИЯ" : "UPDATES";
    case Txt::UPD_CHECK: return ru ? "Проверить обновление" : "Check for update";
    case Txt::UPD_FORCE: return ru ? "Принудительно" : "Force update";
    case Txt::UPD_AUTO: return ru ? "Автообновления" : "Auto-update";
    case Txt::UPD_INTERVAL: return ru ? "Периодичность" : "Interval";
    case Txt::UPD_MIN: return ru ? "мин" : "min";
    case Txt::UPD_HOUR: return ru ? "ч" : "h";
    case Txt::MSG_NO_INTERNET: return ru ? "Нет подключения к интернету" : "No internet connection";
    case Txt::MSG_NO_UPDATE: return ru ? "Обновлений нет" : "No updates";

    case Txt::SET_POWER: return ru ? "Питание" : "Power";
    case Txt::POWER_TITLE: return ru ? "ПИТАНИЕ" : "POWER";
    case Txt::KA_TITLE: return "Keep-alive";
    case Txt::KA_PERIOD: return ru ? "Периодичность" : "Interval";
    case Txt::KA_DURATION: return ru ? "Длительность" : "Duration";
    case Txt::KA_POWER: return ru ? "Мощность" : "Power";
    case Txt::KA_FMT_SEC: return ru ? "%u с" : "%u s";
    case Txt::KA_FMT_MS: return ru ? "%u мс" : "%u ms";
    case Txt::KA_FMT_DBM: return ru ? "%s дБм" : "%s dBm";
    case Txt::SLEEP_MODE: return ru ? "Спящий режим" : "Sleep mode";
    case Txt::SLEEP_RESERVED: return ru ? "Резерв" : "Reserved";
    case Txt::LOG_TITLE: return ru ? "ЛОГ" : "LOG";
    case Txt::LOG_EMPTY: return ru ? "Лог пуст" : "Log is empty";

    default: return "";
  }
}
