#include "Memory.h"

static constexpr const char* NS = "knitcnt";
// 8: изменены заводские значения по умолчанию (keep-alive включён: 20 с / 100 мс / 8.5 дБм) —
// при первом запуске новой прошивки сохранённые настройки сбрасываются к новым дефолтам.
// 9: спящий режим по умолчанию 30 мин; миграция с 8 без сброса.
// 10: старые значения «Режим сна» (5/10/20 мин гасили только экран) больше не переносятся
//     в новое «Автовыключение» (там они гасят ещё keep-alive и Wi-Fi) — принудительно 30 мин.
static constexpr uint8_t NVS_VERSION = 10;

bool Memory::begin() {
  return prefs.begin(NS, false);
}

void Memory::setDefaults(AppState& s) {
  s = AppState{};
}

void Memory::load(AppState& s) {
  setDefaults(s);

  // Structure version guard: reset if the stored data belongs to a different
  // NVS layout (NVS_VERSION is bumped whenever the field layout changes).
  const uint8_t stored = prefs.getUChar("ver", 0);
  bool migrateSleep = false;
  if (stored != 0 && stored != NVS_VERSION) {
    if (stored == 8 || stored == 9) {
      // Плавная миграция: сохраняем счётчик/слоты/настройки, только обновляем версию
      // и приводим sleep к новому безопасному значению по умолчанию (30 мин).
      migrateSleep = true;
      prefs.putUChar("ver", NVS_VERSION);
    } else {
      DBG_PRINT("[NVS] version mismatch (");
      DBG_PRINT(stored);
      DBG_PRINTLN(") -> reset");
      prefs.clear();
      writeAll(s);
      return;
    }
  }

  s.rows = constrain(prefs.getLong("rows", 0), 0L, (long)MAX_ROWS);

  for (uint8_t i = 0; i < MAX_SLOTS; ++i) {
    char k[10];
    snprintf(k, sizeof(k), "slot%u", i);
    s.slots[i] = constrain(prefs.getLong(k, 0), 0L, (long)MAX_ROWS);
    snprintf(k, sizeof(k), "valid%u", i);
    s.slotValid[i] = prefs.getBool(k, false);
  }

  s.settings.language = prefs.getBool("en", false) ? Language::EN : Language::RU;
  s.settings.startDigits = constrain(prefs.getUChar("digits", DEF_START_DIGITS), (uint8_t)2, (uint8_t)5);

  {
    const uint8_t sl = prefs.getUChar("sleep", DEF_SLEEP_MIN);
    bool ok = false;
    for (uint8_t i = 0; i < SLEEP_OPTIONS_COUNT; ++i)
      if (SLEEP_OPTIONS_MIN[i] == sl) { ok = true; break; }
    // При миграции со старых версий всегда ставим новый дефолт 30 мин:
    // раньше «Режим сна» только гасил экран, теперь это полное автовыключение.
    if (!ok || migrateSleep) s.settings.sleepMin = DEF_SLEEP_MIN;
    else s.settings.sleepMin = sl;
  }

  s.settings.brightness = constrain(prefs.getUChar("bright", DEF_BRIGHTNESS), (uint8_t)1, (uint8_t)5);
  s.settings.sensorLockMs = constrain(prefs.getUShort("lock", DEF_SENSOR_LOCK_MS), (uint16_t)0, (uint16_t)5000);
  s.settings.confirm = prefs.getBool("confirm", DEF_CONFIRM);
  s.settings.mute = prefs.getBool("mute", DEF_MUTE);
  s.settings.saveSound = prefs.getBool("saveSound", DEF_SAVE_SOUND);
  s.settings.sensorSound = prefs.getBool("sensorSound", DEF_SENSOR_SOUND);
  s.settings.clickLevel = constrain(prefs.getUChar("click", DEF_CLICK_LEVEL), (uint8_t)1, (uint8_t)5);

  s.settings.alertStep = constrain(prefs.getUChar("alert", DEF_ALERT_STEP), (uint8_t)0, (uint8_t)255);
  s.settings.alertStepPreset = constrain(prefs.getUChar("alertpre", 0), (uint8_t)0, (uint8_t)255);

  s.settings.timerEnabled = prefs.getBool("tmren", DEF_TIMER_ENABLED);
  s.settings.timerPresetSec = min<uint32_t>(prefs.getULong("tmrpre", DEF_TIMER_PRESET_SEC), MAX_TIMER_SEC);

  uint8_t md = prefs.getUChar("mainmd", DEF_MAIN_DISPLAY);
  s.settings.mainDisplay = (md <= 1) ? static_cast<MainDisplayMode>(md) : MainDisplayMode::Count;
  uint8_t me = prefs.getUChar("mainextra", 0);
  s.settings.mainExtra = (me <= 2) ? static_cast<ExtraIndicator>(me) : ExtraIndicator::None;

  s.settings.target = constrain(prefs.getLong("target", 0), 0L, (long)MAX_TARGET);
  s.settings.targetEnabled = prefs.getBool("ten", s.settings.target > 0) && s.settings.target > 0;
  s.settings.webEnabled = prefs.getBool("weben", DEF_WEB_ENABLED);
  s.settings.wifiEnabled = prefs.getBool("wifien", DEF_WIFI_ENABLED);
  s.settings.cyclic = prefs.getBool("cyclic", DEF_CYCLIC);
  s.settings.autoUpdate = prefs.getBool("autoupd", DEF_AUTO_UPDATE);
  s.settings.updateIntervalMin = constrain(prefs.getULong("updint", DEF_UPDATE_INTERVAL_MIN), 10UL, 1440UL);

  s.settings.keepAlive = prefs.getBool("kaen", DEF_KEEPALIVE);
  {
    const uint8_t v = prefs.getUChar("kaper", DEF_KA_PERIOD_SEC);
    bool ok = false;
    for (uint8_t i = 0; i < KA_PERIODS_COUNT; ++i) if (KA_PERIODS_SEC[i] == v) { ok = true; break; }
    s.settings.keepAlivePeriodSec = ok ? v : DEF_KA_PERIOD_SEC;
  }
  {
    const uint16_t v = prefs.getUShort("kadur", DEF_KA_DURATION_MS);
    bool ok = false;
    for (uint8_t i = 0; i < KA_DURATIONS_COUNT; ++i) if (KA_DURATIONS_MS[i] == v) { ok = true; break; }
    s.settings.keepAliveDurationMs = ok ? v : DEF_KA_DURATION_MS;
  }
  s.settings.keepAlivePowerIdx = constrain(prefs.getUChar("kapwr", DEF_KA_POWER_IDX), (uint8_t)0, (uint8_t)(KA_POWERS_COUNT - 1));
}

void Memory::writeAll(const AppState& s) {
  prefs.putUChar("ver", NVS_VERSION);
  prefs.putLong("rows", s.rows);

  for (uint8_t i = 0; i < MAX_SLOTS; ++i) {
    char k[10];
    snprintf(k, sizeof(k), "slot%u", i);
    prefs.putLong(k, s.slots[i]);
    snprintf(k, sizeof(k), "valid%u", i);
    prefs.putBool(k, s.slotValid[i]);
  }

  prefs.putBool("en", s.settings.language == Language::EN);
  prefs.putUChar("digits", s.settings.startDigits);
  prefs.putUChar("sleep", s.settings.sleepMin);
  prefs.putUChar("bright", s.settings.brightness);
  prefs.putUShort("lock", s.settings.sensorLockMs);
  prefs.putBool("confirm", s.settings.confirm);
  prefs.putBool("mute", s.settings.mute);
  prefs.putBool("saveSound", s.settings.saveSound);
  prefs.putBool("sensorSound", s.settings.sensorSound);
  prefs.putUChar("click", s.settings.clickLevel);
  prefs.putUChar("alert", s.settings.alertStep);
  prefs.putUChar("alertpre", s.settings.alertStepPreset);
  prefs.putBool("tmren", s.settings.timerEnabled);
  prefs.putULong("tmrpre", s.settings.timerPresetSec);
  prefs.putUChar("mainmd", (uint8_t)s.settings.mainDisplay);
  prefs.putUChar("mainextra", (uint8_t)s.settings.mainExtra);
  prefs.putLong("target", s.settings.target);
  prefs.putBool("ten", s.settings.targetEnabled);
  prefs.putBool("weben", s.settings.webEnabled);
  prefs.putBool("wifien", s.settings.wifiEnabled);
  prefs.putBool("cyclic", s.settings.cyclic);
  prefs.putBool("autoupd", s.settings.autoUpdate);
  prefs.putULong("updint", s.settings.updateIntervalMin);
  prefs.putBool("kaen", s.settings.keepAlive);
  prefs.putUChar("kaper", s.settings.keepAlivePeriodSec);
  prefs.putUShort("kadur", s.settings.keepAliveDurationMs);
  prefs.putUChar("kapwr", s.settings.keepAlivePowerIdx);
}

void Memory::requestSave(const AppState&) {
  pending = true;
  pendingAt = millis() + NVS_SAVE_DELAY_MS;
}

void Memory::service(const AppState& s) {
  if (pending && (int32_t)(millis() - pendingAt) >= 0) {
    writeAll(s);
    pending = false;
  }
}

void Memory::saveNow(const AppState& s) {
  writeAll(s);
  pending = false;
}

void Memory::factoryReset(AppState& s) {
  prefs.clear();
  setDefaults(s);
  writeAll(s);
}
