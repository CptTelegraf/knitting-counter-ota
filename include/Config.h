#pragma once
#include <Arduino.h>

// ---------- Hardware ----------
// Карта пинов (ESP32-C3 SuperMini):
//   GPIO0 — батарея (ADC1_CH0, делитель 2×100 кОм)
//   GPIO1 — кнопка ВНИЗ
//   GPIO2 — кнопка ВВЕРХ
//   GPIO3 — кнопка НАЗАД
//   GPIO4 — кнопка OK
//   GPIO6 — зуммер (пассивный)
//   GPIO7 — датчик Холла
//   GPIO8 — OLED SDA (I2C)
//   GPIO9 — OLED SCL (I2C)
constexpr uint8_t PIN_HALL = 7;
constexpr uint8_t PIN_BTN_UP = 2;
constexpr uint8_t PIN_BTN_DOWN = 1;
constexpr uint8_t PIN_BTN_BACK = 3;
constexpr uint8_t PIN_BTN_OK = 4;
constexpr uint8_t PIN_BATTERY_ADC = 0; // ADC1_CH0 (reads even with Wi-Fi on); divider 2x100k
constexpr uint8_t PIN_BUZZER = 6;
constexpr uint8_t PIN_OLED_SDA = 8;
constexpr uint8_t PIN_OLED_SCL = 9;
constexpr uint8_t OLED_ADDR = 0x3C;

constexpr bool BATTERY_MONITOR_ENABLED = true;
constexpr float BATTERY_DIVIDER_RATIO = 2.0f;
constexpr float BATTERY_CALIBRATION = 1.0f;
constexpr float BATTERY_ADC_FULL_SCALE_V = 3.04f; // полная шкала АЦП ESP32-C3 при 11 дБ (~3.0-3.1 В, НЕ 2.5 В) — откалибровано
constexpr float BATTERY_FULL_V = 4.20f;
constexpr float BATTERY_EMPTY_V = 3.35f;

// ---------- Timing ----------
constexpr uint32_t BUTTON_DEBOUNCE_MS = 45;
constexpr uint32_t BUTTON_RELEASE_DEBOUNCE_MS = 67;
constexpr uint32_t BUTTON_LONG_MS = 700;
constexpr uint32_t BUTTON_REPEAT_START_MS = 800;
constexpr uint32_t BUTTON_REPEAT_EVERY_MS = 1000;
constexpr uint32_t EDIT_TIMEOUT_MS = 10000;
constexpr uint32_t MENU_IDLE_MS = 60000;
constexpr uint32_t MARQUEE_DELAY_MS = 1500;
constexpr uint32_t MARQUEE_END_PAUSE_MS = 1000;
constexpr uint32_t MARQUEE_MS_PER_PX = 30; // постоянная скорость прокрутки (мс на пиксель)
constexpr uint32_t SPLASH_MS = 2000;
constexpr uint32_t NVS_SAVE_DELAY_MS = 350;

// ---------- Limits ----------
constexpr int32_t MAX_ROWS = 999999999;
constexpr int32_t MAX_TARGET = 999999999;
constexpr uint8_t MIN_SLOTS = 3;   // стартовое число слотов памяти
constexpr uint8_t MAX_SLOTS = 10;  // жёсткий предел хранилища
constexpr uint32_t MAX_TIMER_MINUTES = 5999; // 99:59
constexpr uint32_t MAX_TIMER_SEC = MAX_TIMER_MINUTES * 60UL;

// ---------- Defaults ----------
constexpr uint8_t DEF_START_DIGITS = 3;
// Спящий режим (Автовыключение): 0 = выкл, далее от 5 до 60 минут с шагом 5.
constexpr uint8_t DEF_SLEEP_MIN = 30; // по умолчанию 30 минут
constexpr uint8_t SLEEP_OPTIONS_MIN[] = { 0, 5, 10, 15, 20, 25, 30, 35, 40, 45, 50, 55, 60 };
constexpr uint8_t SLEEP_OPTIONS_COUNT = 13;
constexpr uint16_t DEF_SENSOR_LOCK_MS = 1000;
constexpr uint8_t DEF_BRIGHTNESS = 3; // средняя яркость (1..5)
constexpr bool DEF_CONFIRM = true;
constexpr bool DEF_MUTE = false;
constexpr bool DEF_SAVE_SOUND = true;
constexpr bool DEF_SENSOR_SOUND = true;
constexpr uint8_t DEF_CLICK_LEVEL = 3; // средняя громкость клика (1..5)
constexpr uint8_t DEF_ALERT_STEP = 0;
constexpr bool DEF_TIMER_ENABLED = false;
constexpr uint32_t DEF_TIMER_PRESET_SEC = 30UL * 60UL;
constexpr uint8_t DEF_MAIN_DISPLAY = 0;
constexpr bool DEF_WEB_ENABLED = false;
constexpr bool DEF_WIFI_ENABLED = false;
constexpr bool DEF_CYCLIC = false;
constexpr bool DEF_AUTO_UPDATE = false;
constexpr uint32_t DEF_UPDATE_INTERVAL_MIN = 360; // 6 часов

// ---------- Keep-alive (короткие импульсы тока через ESP-NOW) ----------
// По умолчанию включён с минимальными параметрами, проверенными на плате питания:
// период 20 с, длительность 100 мс, мощность 8.5 дБм.
constexpr bool DEF_KEEPALIVE = true;
constexpr uint8_t KA_PERIODS_SEC[] = { 5, 10, 20, 30 };
constexpr uint8_t KA_PERIODS_COUNT = 4;
constexpr uint16_t KA_DURATIONS_MS[] = { 100, 200, 300, 400, 500, 750, 1000 };
constexpr uint8_t KA_DURATIONS_COUNT = 7;
// Мощность TX в десятых долях дБм: 8.5, 11, 13, 15, 17, 19.5.
constexpr uint16_t KA_POWERS_X10[] = { 85, 110, 130, 150, 170, 195 };
constexpr uint8_t KA_POWERS_COUNT = 6;
constexpr uint8_t DEF_KA_PERIOD_SEC = 20;
constexpr uint16_t DEF_KA_DURATION_MS = 100;
constexpr uint8_t DEF_KA_POWER_IDX = 0; // 8.5 дБм

// ---------- Wi-Fi / OTA ----------
constexpr const char* WIFI_AP_NAME = "Knitting-Counter-Setup";
constexpr const char* WIFI_AP_PASSWORD = "12345678";
constexpr const char* OTA_HOSTNAME = "knitting-counter";
constexpr const char* OTA_PASSWORD = "knit2024";
constexpr uint16_t OTA_PORT = 3232;

// Периодичность автообновления (минуты) — допустимые значения.
constexpr uint32_t UPDATE_INTERVALS_MIN[] = { 10, 30, 60, 360, 720, 1440 };
constexpr uint8_t UPDATE_INTERVALS_COUNT = 6;

// Синхронизация времени по NTP.
constexpr long TIME_GMT_OFFSET_SEC = 3 * 3600; // UTC+3 (Москва)
constexpr int  TIME_DST_OFFSET_SEC = 0;

// ---------- Remote update (pull over HTTPS) ----------
// Version scheme: MAJOR*10000 + MINOR*100 + PATCH  (0.9.0 = 900, 0.9.6 = 906, 0.9.7 = 907).
// Bump FIRMWARE_VERSION and update version.txt in the repo to release a new build.
// The device compares FIRMWARE_VERSION against version.txt and self-updates.
constexpr uint32_t FIRMWARE_VERSION = 907; // 0.9.7
constexpr const char* OTA_VERSION_URL = "https://raw.githubusercontent.com/CptTelegraf/knitting-counter-ota/main/version.txt";
constexpr const char* OTA_FIRMWARE_URL = "https://raw.githubusercontent.com/CptTelegraf/knitting-counter-ota/main/firmware.bin";

#ifndef DEBUG_LEVEL
#define DEBUG_LEVEL 0
#endif

#if DEBUG_LEVEL > 0
#define DBG_PRINT(x) Serial.print(x)
#define DBG_PRINTLN(x) Serial.println(x)
#else
#define DBG_PRINT(x) do {} while (0)
#define DBG_PRINTLN(x) do {} while (0)
#endif

enum class Language : uint8_t { RU = 0, EN = 1 };
enum class MainDisplayMode : uint8_t { Count = 0, Remaining = 1 };
enum class ExtraIndicator : uint8_t { None = 0, Progress = 1, Percent = 2 };
enum class NetIcon : uint8_t { None = 0, HomeWifi = 1, Ap = 2, Web = 3, Connecting = 4 };
enum class OtaIcon : uint8_t { None = 0, Search = 1, Download = 2 };
enum class OtaPhase : uint8_t { Idle = 0, Searching = 1, Downloading = 2, Finalizing = 3 };
enum class ButtonEvent : uint8_t { None = 0, Up, Down, UpRepeat, DownRepeat, Back, BackLong, Ok, OkLong };

enum class Screen : uint8_t {
  Main,
  RootCarousel,
  TimerMenu,
  TimeEdit,
  TargetMenu,
  TargetSlotSelect,
  SlotSelect,
  SlotActions,
  SettingsList,
  DisplayMenu,
  SystemMenu,
  SettingBool,
  SettingSlider,
  SoundMenu,
  SoundToggle,
  SoundSlider,
  AlertMenu,
  Confirm,
  NumberEdit,
  WiFiScreen,
  About,
  UpdateMenu,
  Message,
  PowerMenu,
  KeepAliveMenu,
  SleepMenu,
  LogScreen
};

enum class EditContext : uint8_t { Rows, Target, Slot, AlertStep };
enum class SettingContext : uint8_t {
  None, Language, Confirmation, MainDisplay, Extra, Slider, Web, Cyclic,
  AutoUpdate, UpdateInterval,
  KeepAlive, KeepAlivePeriod, KeepAliveDuration, KeepAlivePower,
  SleepTimeout
};

// Individual settings (reached from the Display / System / Power submenus or directly).
enum class Setting : uint8_t {
  Language, Digits, Sleep, Brightness, SensorLock, Confirm, MainDisplay, Extra,
  Web, WiFi, Cyclic, Updates, FactoryReset, About, Power
};

struct Settings {
  Language language = Language::RU;
  uint8_t startDigits = DEF_START_DIGITS;
  uint8_t sleepMin = DEF_SLEEP_MIN;
  uint8_t brightness = DEF_BRIGHTNESS;
  uint16_t sensorLockMs = DEF_SENSOR_LOCK_MS;
  bool confirm = DEF_CONFIRM;
  bool mute = DEF_MUTE;
  bool saveSound = DEF_SAVE_SOUND;
  bool sensorSound = DEF_SENSOR_SOUND;
  uint8_t clickLevel = DEF_CLICK_LEVEL;
  uint8_t alertStep = DEF_ALERT_STEP;
  uint8_t alertStepPreset = 0;
  bool timerEnabled = DEF_TIMER_ENABLED;
  uint32_t timerPresetSec = DEF_TIMER_PRESET_SEC;
  MainDisplayMode mainDisplay = static_cast<MainDisplayMode>(DEF_MAIN_DISPLAY);
  ExtraIndicator mainExtra = ExtraIndicator::None;
  bool targetEnabled = false;
  int32_t target = 0;
  bool webEnabled = DEF_WEB_ENABLED;
  bool wifiEnabled = DEF_WIFI_ENABLED;
  bool cyclic = DEF_CYCLIC;
  bool autoUpdate = DEF_AUTO_UPDATE;
  uint32_t updateIntervalMin = DEF_UPDATE_INTERVAL_MIN;
  bool keepAlive = DEF_KEEPALIVE;
  uint8_t keepAlivePeriodSec = DEF_KA_PERIOD_SEC;
  uint16_t keepAliveDurationMs = DEF_KA_DURATION_MS;
  uint8_t keepAlivePowerIdx = DEF_KA_POWER_IDX;
};

struct AppState {
  int32_t rows = 0;
  int32_t slots[MAX_SLOTS] = {0};
  bool slotValid[MAX_SLOTS] = {false};
  Settings settings;
};

inline const char* tr(Language lang, const char* ru, const char* en) {
  return lang == Language::RU ? ru : en;
}
