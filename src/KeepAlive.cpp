#include "KeepAlive.h"
#include "Log.h"
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>

static const uint8_t KA_CHANNEL = 1;
static const uint8_t KA_BCAST[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
// Индексы совпадают с KA_POWERS_X10 из Config.h.
static const wifi_power_t KA_POWER_ENUM[] = {
  WIFI_POWER_8_5dBm, WIFI_POWER_11dBm, WIFI_POWER_13dBm,
  WIFI_POWER_15dBm, WIFI_POWER_17dBm, WIFI_POWER_19_5dBm
};
// Максимальный срез отправки за один проход loop(): кнопки/Холл/звук не замирают.
static const uint32_t KA_SLICE_MS = 15;

static volatile uint32_t s_sentOk = 0;
static volatile uint32_t s_sentFail = 0;
static uint8_t s_payload[ESP_NOW_MAX_DATA_LEN];

static void onEspNowSent(const uint8_t* mac, esp_now_send_status_t status) {
  (void)mac;
  if (status == ESP_NOW_SEND_SUCCESS) ++s_sentOk;
  else ++s_sentFail;
}

bool KeepAlive::startPulse(const Settings& st, Radio radio) {
  s_sentOk = 0;
  s_sentFail = 0;
  queued_ = 0;
  failed_ = 0;
  ownRadio_ = (radio == Radio::Off);
  useApIf_ = (radio == Radio::Ap);

  const uint8_t pi = constrain(st.keepAlivePowerIdx, (uint8_t)0, (uint8_t)(KA_POWERS_COUNT - 1));
  if (ownRadio_) {
    // Радио выключено — поднимаем Wi-Fi только на время импульса.
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    WiFi.setTxPower(KA_POWER_ENUM[pi]);
    esp_wifi_set_channel(KA_CHANNEL, WIFI_SECOND_CHAN_NONE);
  } else {
    // Wi-Fi уже работает (STA/AP) — не трогаем соединение, только меняем мощность на время импульса.
    savedTxPower_ = (int)WiFi.getTxPower();
    WiFi.setTxPower(KA_POWER_ENUM[pi]);
  }

  if (esp_now_init() != ESP_OK) {
    appLog.add("KA init failed");
    if (ownRadio_) { WiFi.disconnect(true); WiFi.mode(WIFI_OFF); }
    else WiFi.setTxPower((wifi_power_t)savedTxPower_);
    ownRadio_ = false;
    return false;
  }
  esp_now_register_send_cb(onEspNowSent);

  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, KA_BCAST, 6);
  // В общем режиме channel=0 — текущий канал STA/AP, чтобы не рвать соединение.
  peer.channel = ownRadio_ ? KA_CHANNEL : 0;
  peer.encrypt = false;
  peer.ifidx = useApIf_ ? WIFI_IF_AP : WIFI_IF_STA;
  const esp_err_t pe = esp_now_add_peer(&peer);
  if (pe != ESP_OK) {
    appLog.add("KA peer failed %d", (int)pe);
    esp_now_unregister_send_cb();
    esp_now_deinit();
    if (ownRadio_) { WiFi.disconnect(true); WiFi.mode(WIFI_OFF); }
    else WiFi.setTxPower((wifi_power_t)savedTxPower_);
    ownRadio_ = false;
    return false;
  }

  for (size_t i = 0; i < sizeof(s_payload); ++i) s_payload[i] = (uint8_t)(i * 7 + 1);

  durationMs_ = constrain((uint32_t)st.keepAliveDurationMs, 50UL, 2000UL);
  periodMs_ = (uint32_t)constrain(st.keepAlivePeriodSec, (uint8_t)1, (uint8_t)60) * 1000UL;
  pulseStart_ = millis();
  state_ = State::Sending;
  char pwr[8];
  const uint16_t px = KA_POWERS_X10[pi];
  if (px % 10 == 0) snprintf(pwr, sizeof(pwr), "%u", (unsigned)(px / 10));
  else snprintf(pwr, sizeof(pwr), "%u.%u", (unsigned)(px / 10), (unsigned)(px % 10));
  appLog.add("KA %s %lums %sdBm", ownRadio_ ? "own" : (useApIf_ ? "ap" : "sta"),
             (unsigned long)durationMs_, pwr);
  return true;
}

void KeepAlive::stopPulse(bool aborted) {
  const uint32_t elapsed = (uint32_t)(millis() - pulseStart_);
  esp_now_unregister_send_cb();
  esp_now_deinit();
  if (ownRadio_) {
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
  } else {
    // Возвращаем прежнюю мощность; Wi-Fi/соединение не трогаем.
    WiFi.setTxPower((wifi_power_t)savedTxPower_);
  }
  ownRadio_ = false;
  useApIf_ = false;
  state_ = State::Idle;
  nextPulseAt_ = millis() + periodMs_;
  if (aborted) appLog.add("KA abort %lums", (unsigned long)elapsed);
  else appLog.add("KA %lums q%lu ok%lu f%lu", (unsigned long)elapsed,
                  (unsigned long)queued_, (unsigned long)s_sentOk, (unsigned long)s_sentFail);
}

void KeepAlive::cancel() {
  if (state_ != State::Idle) stopPulse(true);
}

void KeepAlive::setSuspended(bool suspended) {
  if (suspended == suspended_) return;
  suspended_ = suspended;
  if (suspended_) {
    if (state_ != State::Idle) stopPulse(true);
  } else {
    enabledPrev_ = false; // после пробуждения первый импульс сразу
  }
}

void KeepAlive::update(const Settings& st, Radio radio) {
  if (suspended_) return;
  if (!st.keepAlive) {
    if (state_ != State::Idle) stopPulse(true);
    enabledPrev_ = false;
    return;
  }
  if (!enabledPrev_) {
    enabledPrev_ = true;
    nextPulseAt_ = millis(); // первый импульс сразу после включения
  }
  if (state_ == State::Idle) {
    if (radio == Radio::Busy) return; // идёт подключение — подождём, импульс не пропадает
    if ((int32_t)(millis() - nextPulseAt_) < 0) return;
    if (!startPulse(st, radio)) nextPulseAt_ = millis() + 1000UL; // ошибка инициализации — повтор через 1 с
    return;
  }

  const uint32_t now = millis();
  if ((uint32_t)(now - pulseStart_) >= durationMs_) {
    stopPulse(false);
    return;
  }

  // Неблокирующий срез: шлём пакеты не дольше KA_SLICE_MS, затем возвращаемся в loop().
  const uint32_t sliceStart = millis();
  while ((uint32_t)(millis() - pulseStart_) < durationMs_) {
    const esp_err_t e = esp_now_send(KA_BCAST, s_payload, sizeof(s_payload));
    if (e == ESP_OK) {
      ++queued_;
    } else {
      ++failed_;
      delay(1); // очередь драйвера заполнена — даём радио время отправить
    }
    if ((uint32_t)(millis() - sliceStart) >= KA_SLICE_MS) break;
  }
}
