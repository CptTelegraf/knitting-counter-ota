#include "Net.h"
#include "Texts.h"
#include "DisplayCore.h"
#include "KeepAlive.h"
#include "Log.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ArduinoOTA.h>
#include <Update.h>
#include <Preferences.h>
#include <time.h>

extern DisplayCore display;
extern KeepAlive keepAlive;

static WebServer server(80);
static DNSServer dnsServer;
static Preferences prefs;
static Net* self = nullptr;

static void row(String& h, const String& label, const String& value) {
  h += "<tr><td>"; h += label; h += "</td><td class='v'>"; h += value; h += "</td></tr>";
}

static String fmtLong(Language lang, Txt fmt, long v) {
  char b[32]; snprintf(b, sizeof(b), txt(lang, fmt), v); return String(b);
}

static String fmtDuration(uint32_t s) {
  char b[16];
  snprintf(b, sizeof(b), "%02lu:%02lu:%02lu",
           (unsigned long)(s / 3600UL), (unsigned long)((s / 60UL) % 60UL), (unsigned long)(s % 60UL));
  return String(b);
}

// Forward declarations of the web-form helpers (defined later in this file).
static void pageHead(String& h, const String& title);
static void fieldNum(String& h, const char* label, const char* name, long v, long mn, long mx);
static void fieldChk(String& h, const char* label, const char* name, bool v);
static void fieldSel(String& h, const char* label, const char* name, const char* const* opts, int n, int v);
static int sleepIndex(uint8_t min);
static void settingsFields(String& h, Language lang, const Settings& st);
static void parseSettingsFields(Settings& st);

void Net::begin() {
  self = this;

  prefs.begin("netcfg", false);
  ssid_ = prefs.getString("ssid", "");
  pass_ = prefs.getString("pass", "");
  versionUrl_ = prefs.getString("verurl", OTA_VERSION_URL);
  updateUrl_ = prefs.getString("fwurl", OTA_FIRMWARE_URL);
  prefs.end();

  ArduinoOTA.setHostname(OTA_HOSTNAME);
  ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.setPort(OTA_PORT);
  ArduinoOTA.onStart([]() { appLog.add("OTA push start"); self->otaBusy_ = true; });
  ArduinoOTA.onEnd([]() { appLog.add("OTA push end"); self->otaBusy_ = false; });
  ArduinoOTA.onProgress([](unsigned int p, unsigned int t) { (void)p; (void)t; });
  ArduinoOTA.onError([](ota_error_t e) { appLog.add("OTA push error %u", (unsigned)e); });
  // NOTE: WiFi.mode() + ArduinoOTA.begin() are deferred to wifiOn() so that the
  // Wi-Fi radio only powers up when the website/OTA is actually enabled.

  server.on("/", HTTP_GET, []() { self->handleRoot(); });
  server.on("/save", HTTP_POST, []() { self->handleSave(); });
  server.on("/update", HTTP_GET, []() { self->renderUpdateForm(); });
  server.on("/update", HTTP_POST,
    []() {
      server.sendHeader("Connection", "close");
      server.send(200, "text/plain", Update.hasError() ? "FAIL" : "OK");
      delay(300);
      ESP.restart();
    },
    []() {
      HTTPUpload& u = server.upload();
      if (u.status == UPLOAD_FILE_START) {
        appLog.add("OTA web upload start");
        if (!Update.begin(UPDATE_SIZE_UNKNOWN)) Update.printError(Serial);
      } else if (u.status == UPLOAD_FILE_WRITE) {
        if (Update.write(u.buf, u.currentSize) != u.currentSize) Update.printError(Serial);
      } else if (u.status == UPLOAD_FILE_END) {
        if (Update.end(true)) appLog.add("OTA web upload OK");
        else Update.printError(Serial);
      }
    });
  server.on("/settings", HTTP_GET, []() { self->renderSettings(); });
  server.on("/settings", HTTP_POST, []() { self->handleSaveSettings(); });
  server.on("/variables", HTTP_GET, []() { self->renderVariables(); });
  server.on("/variables", HTTP_POST, []() { self->handleSaveVariables(); });
  server.on("/update-url", HTTP_POST, []() { self->handleUpdateUrl(); });
  server.onNotFound([]() {
    server.sendHeader("Location", "/", true);
    server.send(302, "text/plain", "");
  });
}

void Net::factoryReset() {
  prefs.begin("netcfg", false);
  prefs.clear();
  prefs.end();
  ssid_ = "";
  pass_ = "";
  versionUrl_ = OTA_VERSION_URL;
  updateUrl_ = OTA_FIRMWARE_URL;
  timeSynced_ = false;
  syncTime_[0] = 0;
  lastCheck_ = millis();
  appLog.add("NET config cleared");
}

void Net::setSuspended(bool suspended) {
  if (suspended == suspended_) return;
  suspended_ = suspended;
  if (suspended_) {
    if (mode_ != State::Off) shutdown(); // гасим Wi-Fi/сайт/OTA и временные сессии
  } else {
    apply(wifiOn_, webOn_); // после пробуждения возвращаем радио к настройкам
  }
}

void Net::wifiOn() {
  keepAlive.cancel(); // если шёл keep-alive импульс — освобождаем радио
  if (wifiInit_) return;
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(WIFI_PS_MIN_MODEM);
  WiFi.setTxPower(WIFI_POWER_11dBm);
  WiFi.setHostname(OTA_HOSTNAME);
  WiFi.setAutoReconnect(true);
  ArduinoOTA.begin();
  wifiInit_ = true;
}

void Net::beginConnect() {
  keepAlive.cancel(); // если шёл общий keep-alive импульс (ESP-NOW поверх Wi-Fi) — завершаем до переподключения
  stopServer();
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(WIFI_PS_MIN_MODEM);   // light modem sleep for STA
  WiFi.disconnect();
  WiFi.begin(ssid_.c_str(), pass_.c_str());
  mode_ = State::Connecting;
  connectStart_ = millis();
  appLog.add("WiFi connecting %s", ssid_.c_str());
}

void Net::startAp() {
  tempSession_ = false;
  wifiOn();
  stopServer();
  WiFi.mode(WIFI_AP);
  WiFi.setSleep(WIFI_PS_NONE);   // AP must stay awake to accept clients
  WiFi.softAP(WIFI_AP_NAME, WIFI_AP_PASSWORD, 1);
  delay(150);
  server.begin();
  dnsServer.start(53, "*", WiFi.softAPIP());
  serverRunning_ = true;
  mode_ = State::Ap;
  apStart_ = millis();
  appLog.add("WiFi AP %s", WiFi.softAPIP().toString().c_str());
}

void Net::connectSaved() {
  if (ssid_.length() == 0) return;
  tempSession_ = false;
  wifiOn();
  beginConnect();
}

void Net::startServices() {
  mode_ = State::Connected;
  uint32_t intervalMs = (uint32_t)appState_.settings.updateIntervalMin * 60000UL;
  lastCheck_ = millis() - (intervalMs - 30000UL); // первая проверка ~30с после подключения
  configTime(TIME_GMT_OFFSET_SEC, TIME_DST_OFFSET_SEC, "pool.ntp.org", "time.nist.gov");
  if (webOn_) {
    server.begin();
    serverRunning_ = true;
  }
  appLog.add("WiFi ok %s web=%d", WiFi.localIP().toString().c_str(), (int)webOn_);
}

void Net::stopServer() {
  if (serverRunning_) { server.stop(); serverRunning_ = false; }
  dnsServer.stop();
}

void Net::shutdown() {
  keepAlive.cancel(); // завершаем возможный общий импульс ESP-NOW до выключения Wi-Fi
  stopServer();
  if (otaPhase_ == OtaPhase::Searching || otaPhase_ == OtaPhase::Downloading) {
    if (otaPhase_ == OtaPhase::Downloading) Update.abort();
    cleanupOta();
    if (manualCheck_) { result_ = OtaResult::Error; manualCheck_ = false; }
  }
  forceUpdate_ = false;
  tempSession_ = false;
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);   // battery is on ADC1 (GPIO0), unaffected by Wi-Fi
  mode_ = State::Off;
  wifiInit_ = false;
  appLog.add("WiFi off");
}

void Net::apply(bool wifi, bool web) {
  wifiOn_ = wifi;
  webOn_ = web;
  const bool prevAuto = autoUpdOn_;
  autoUpdOn_ = (app_ != nullptr) ? app_->settings.autoUpdate : false;
  if (autoUpdOn_ && !prevAuto && app_ != nullptr) {
    // Первая автоматическая проверка — примерно через 30 с после включения автообновления.
    const uint32_t intervalMs = (uint32_t)app_->settings.updateIntervalMin * 60000UL;
    lastCheck_ = millis() - (intervalMs > 30000UL ? intervalMs - 30000UL : 0UL);
  }

  if (!wifiOn_ && !webOn_) {
    // Постоянное радио не нужно. Временная сессия автообновления (или ручной проверки)
    // доработает сама и выключит Wi-Fi в finishCheck()/shutdown().
    if (tempSession_ && !autoUpdOn_ && !manualCheck_) { shutdown(); return; } // автообновление выключили
    if (tempSession_ && (mode_ == State::Connecting || mode_ == State::Connected)) return;
    if (mode_ != State::Off) shutdown();
    return;
  }

  if (mode_ == State::Connected) {
    // Уже подключены — только включаем/выключаем веб-сервер по требованию.
    const bool wasTemp = tempSession_;
    tempSession_ = false; // временная сессия становится постоянной
    if (webOn_ && !serverRunning_) { server.begin(); serverRunning_ = true; }
    else if (!webOn_ && serverRunning_) { stopServer(); }
    if (wasTemp) configTime(TIME_GMT_OFFSET_SEC, TIME_DST_OFFSET_SEC, "pool.ntp.org", "time.nist.gov");
    return;
  }
  if (mode_ == State::Connecting) {
    if (tempSession_) tempSession_ = false; // постоянный Wi-Fi запрошен во время подключения
    return;
  }
  wifiOn();
  if (ssid_.length() == 0) startAp();
  else beginConnect();
}

void Net::update() {
  if (suspended_) return; // спящий режим: радио не трогаем, автообновление не запускаем
  switch (mode_) {
    case State::Connecting:
      if (WiFi.status() == WL_CONNECTED) {
        if (tempSession_) mode_ = State::Connected; // сессия только для проверки: без сервера и NTP
        else startServices();
      } else if ((uint32_t)(millis() - connectStart_) >= 15000UL) {
        appLog.add("WiFi connect timeout");
        if (manualCheck_) { result_ = OtaResult::NoInternet; manualCheck_ = false; }
        shutdown();
      }
      break;
    case State::Connected:
      if (!tempSession_) {
        server.handleClient();
        ArduinoOTA.handle();
        if (!timeSynced_ && (uint32_t)(millis() - lastTimeSyncTry_) >= 5000) {
          lastTimeSyncTry_ = millis();
          struct tm t;
          if (getLocalTime(&t, 0)) {
            snprintf(syncTime_, sizeof(syncTime_), "%02d.%02d.%04d %02d:%02d",
                     t.tm_mday, t.tm_mon + 1, t.tm_year + 1900, t.tm_hour, t.tm_min);
            timeSynced_ = true;
          }
        }
      }
      otaPoll();
      break;
    case State::Ap:
      dnsServer.processNextRequest();
      server.handleClient();
      if ((uint32_t)(millis() - apStart_) >= 180000UL) {
        if (wifiOn_ || webOn_) {
          apStart_ = millis(); // постоянный Wi-Fi/сайт без сохранённой сети — точка доступа остаётся
        } else {
          appLog.add("WiFi AP timeout");
          shutdown();
        }
      }
      break;
    default:
      maybeAutoCheck();
      break;
  }
}

bool Net::connected() const { return mode_ == State::Connected && WiFi.status() == WL_CONNECTED; }
Net::State Net::state() const { return mode_; }
String Net::ip() const { return WiFi.localIP().toString(); }
String Net::ssid() const { return ssid_; }
String Net::pass() const { return pass_; }

void Net::setStatus(const AppState& s, uint32_t timerRemaining,
                    uint8_t batteryPercent, float batteryVoltage, bool batteryValid) {
  appState_ = s;
  timerRemaining_ = timerRemaining;
  batteryPercent_ = batteryPercent;
  batteryVoltage_ = batteryVoltage;
  batteryValid_ = batteryValid;
}

void Net::handleRoot() {
  if (mode_ == State::Ap) renderConfigForm();
  else renderRoot();
}

void Net::handleSave() {
  if (server.hasArg("ssid")) ssid_ = server.arg("ssid");
  if (server.hasArg("pass")) pass_ = server.arg("pass");
  ssid_.trim();
  pass_.trim();

  prefs.begin("netcfg", false);
  prefs.putString("ssid", ssid_);
  prefs.putString("pass", pass_);
  prefs.end();

  server.send(200, "text/html", String("<meta charset='utf-8'>") + txt(appState_.settings.language, Txt::WIFI_SAVED));
  delay(300);

  if (ssid_.length() == 0) startAp();
  else if (wifiOn_ || webOn_ || mode_ == State::Ap) { tempSession_ = false; beginConnect(); }
  else shutdown();
}

void Net::renderRoot() {
  const Language lang = appState_.settings.language;
  const Settings& st = appState_.settings;

  String h;
  h.reserve(2600);
  h += "<!DOCTYPE html><html><head><meta charset='utf-8'>";
  h += "<meta name='viewport' content='width=device-width,initial-scale=1'>";
  h += "<meta http-equiv='refresh' content='3'>";
  h += "<title>"; h += txt(lang, Txt::APP_NAME); h += "</title>";
  h += "<style>body{font-family:sans-serif;margin:14px;background:#0f1115;color:#e8e8e8}"
       "h1{font-size:20px;margin:2px 0}h2{font-size:15px;margin:16px 0 6px;color:#8fd3ff}"
       "table{width:100%;border-collapse:collapse}td{padding:4px 6px;border-bottom:1px solid #262a33}"
       ".v{text-align:right;font-weight:600}.big{font-size:34px;font-weight:700;color:#ffd24a}"
       "a{color:#6cb6ff}</style></head><body>";

  h += "<h1>"; h += txt(lang, Txt::APP_NAME); h += " "; h += txt(lang, Txt::APP_VERSION); h += "</h1>";
  h += "<div class='big'>"; h += String(appState_.rows); h += "</div>";

  h += "<h2>"; h += txt(lang, Txt::WEB_SECTION_COUNTER); h += "</h2><table>";
  row(h, txt(lang, Txt::WEB_ROWS), String(appState_.rows));
  if (st.targetEnabled) {
    row(h, txt(lang, Txt::WEB_TARGET), String(st.target));
    int32_t rem = st.target - appState_.rows; if (rem < 0) rem = 0;
    row(h, txt(lang, Txt::WEB_REMAINING), String(rem));
    if (st.target > 0) {
      int32_t pct = (int32_t)((int64_t)appState_.rows * 100 / st.target);
      if (pct > 100) pct = 100; if (pct < 0) pct = 0;
      row(h, txt(lang, Txt::MAIN_MODE_PERCENT), String(pct) + "%");
    }
  }
  h += "</table>";

  h += "<h2>"; h += txt(lang, Txt::WEB_SECTION_TIMER); h += "</h2><table>";
  if (st.timerEnabled) row(h, txt(lang, Txt::WEB_REMAINING), fmtDuration(timerRemaining_));
  else row(h, txt(lang, Txt::STATE_OFF), txt(lang, Txt::WEB_NO));
  h += "</table>";

  h += "<h2>"; h += txt(lang, Txt::WEB_SECTION_BATTERY); h += "</h2><table>";
  if (batteryValid_) {
    row(h, txt(lang, Txt::MAIN_MODE_PERCENT), String(batteryPercent_) + "%");
    row(h, txt(lang, Txt::WEB_VOLTAGE), String(batteryVoltage_, 2) + " V");
  } else {
    row(h, txt(lang, Txt::WIFI_OFFLINE), "-");
  }
  h += "</table>";

  h += "<h2>"; h += txt(lang, Txt::WEB_SECTION_SETTINGS); h += "</h2><table>";
  row(h, txt(lang, Txt::SET_LANGUAGE), txt(lang, lang == Language::RU ? Txt::LANG_RU : Txt::LANG_EN));
  row(h, txt(lang, Txt::SET_DIGITS), String(st.startDigits));
  static const Txt modeTxt[4] = { Txt::MAIN_MODE_COUNT, Txt::MAIN_MODE_REMAINING, Txt::MAIN_MODE_PROGRESS, Txt::MAIN_MODE_PERCENT };
  row(h, txt(lang, Txt::SET_MAIN_DISPLAY), txt(lang, modeTxt[(uint8_t)st.mainDisplay]));
  row(h, txt(lang, Txt::SET_SLEEP), fmtLong(lang, Txt::FMT_SLEEP_MIN, st.sleepMin));
  {
    char b[16]; snprintf(b, sizeof(b), "%u / 5", (unsigned)st.brightness);
    row(h, txt(lang, Txt::SET_BRIGHTNESS), String(b));
  }
  row(h, txt(lang, Txt::SET_SENSOR_LOCK), String(st.sensorLockMs) + " ms");
  row(h, txt(lang, Txt::SET_CONFIRM), st.confirm ? txt(lang, Txt::WEB_YES) : txt(lang, Txt::WEB_NO));
  row(h, txt(lang, Txt::SOUND_MASTER), st.mute ? txt(lang, Txt::WEB_NO) : txt(lang, Txt::WEB_YES));
  row(h, txt(lang, Txt::SOUND_SAVE), st.saveSound ? txt(lang, Txt::WEB_YES) : txt(lang, Txt::WEB_NO));
  row(h, txt(lang, Txt::SOUND_SENSOR), st.sensorSound ? txt(lang, Txt::WEB_YES) : txt(lang, Txt::WEB_NO));
  {
    char b[16]; snprintf(b, sizeof(b), "%u / 5", (unsigned)st.clickLevel);
    row(h, txt(lang, Txt::SOUND_CLICK_VOLUME), String(b));
  }
  row(h, txt(lang, Txt::ALERT_TITLE), st.alertStep > 0 ? String(st.alertStep) : txt(lang, Txt::WEB_NO));
  row(h, txt(lang, Txt::SET_WEB), st.webEnabled ? txt(lang, Txt::WEB_YES) : txt(lang, Txt::WEB_NO));
  h += "</table>";

  h += "<h2>"; h += txt(lang, Txt::WEB_SECTION_SLOTS); h += "</h2><table>";
  for (uint8_t i = 0; i < MAX_SLOTS; ++i)
    row(h, String("S") + String(i + 1), appState_.slotValid[i] ? String(appState_.slots[i]) : "-");
  h += "</table>";

  h += "<h2>"; h += txt(lang, Txt::WEB_SECTION_NETWORK); h += "</h2><table>";
  row(h, txt(lang, Txt::WIFI_TITLE), connected() ? txt(lang, Txt::WIFI_CONNECTED) : txt(lang, Txt::WIFI_OFFLINE));
  row(h, "SSID", ssid_.length() ? ssid_ : "-");
  row(h, "IP", connected() ? ip() : String("-"));
  h += "</table>";

  h += "<p><a href='/settings'>"; h += txt(lang, Txt::SETTINGS_TITLE); h += "</a> | <a href='/variables'>"; h += txt(lang, Txt::WEB_ALL_VARS); h += "</a></p>";
  h += "<p><a href='/update'>"; h += txt(lang, Txt::WEB_UPLOAD_FW); h += "</a></p>";
  h += "<p style='color:#888'>"; h += txt(lang, Txt::WEB_OTA_HINT); h += "</p>";
  h += "</body></html>";

  server.send(200, "text/html", h);
}

void Net::renderConfigForm() {
  const Language lang = appState_.settings.language;
  String h;
  h = "<!DOCTYPE html><html><head><meta charset='utf-8'>";
  h += "<meta name='viewport' content='width=device-width,initial-scale=1'>";
  h += "<style>body{font-family:sans-serif;background:#0f1115;color:#eee;margin:16px}"
       "input{width:100%;padding:9px;margin:4px 0;box-sizing:border-box;background:#1a1d24;color:#eee;border:1px solid #333}"
       "input[type=submit]{background:#2f6bff;border:none;color:#fff;font-size:16px}</style>";
  h += "<title>"; h += txt(lang, Txt::WIFI_AP_TITLE); h += "</title></head><body>";
  h += "<h2>"; h += txt(lang, Txt::WIFI_AP_TITLE); h += "</h2>";
  h += "<form method='POST' action='/save'>";
  h += txt(lang, Txt::WIFI_AP_SSID); h += "<br><input name='ssid' value='"; h += ssid_; h += "'>";
  h += "<br>"; h += txt(lang, Txt::WIFI_AP_PASS); h += "<br><input name='pass' type='password'>";
  h += "<br><br><input type='submit' value='"; h += txt(lang, Txt::WIFI_AP_SAVE); h += "'>";
  h += "</form></body></html>";
  server.send(200, "text/html", h);
}

void Net::renderUpdateForm() {
  const Language lang = appState_.settings.language;
  String h;
  pageHead(h, txt(lang, Txt::WEB_UPLOAD_FW));
  h += "<h1>" + String(txt(lang, Txt::WEB_UPLOAD_FW)) + "</h1>";

  h += "<h2>" + String(txt(lang, Txt::WEB_FILE_UPLOAD)) + "</h2>";
  h += "<form method='POST' action='/update' enctype='multipart/form-data'>";
  h += "<input type='file' name='update' accept='.bin'><br><br>";
  h += "<input type='submit' value='Upload' style='font-size:16px'>";
  h += "</form><p style='color:#888'>firmware.bin (.pio/build)</p>";

  h += "<h2>" + String(txt(lang, Txt::WEB_UPDATE_BY_URL)) + "</h2>";
  h += "<form method='POST' action='/update-url'>";
  h += "<label>" + String(txt(lang, Txt::WEB_FW_URL)) + "</label>";
  h += "<input type='text' name='firmware' value='" + updateUrl_ + "'>";
  h += "<label>" + String(txt(lang, Txt::WEB_VER_URL)) + "</label>";
  h += "<input type='text' name='version' value='" + versionUrl_ + "'>";
  h += "<div style='display:flex;gap:8px;margin-top:8px'>";
  h += "<button type='submit' name='action' value='save' style='flex:1;padding:10px;background:#2f6bff;border:none;color:#fff;border-radius:4px'>" + String(txt(lang, Txt::WEB_SAVE)) + "</button>";
  h += "<button type='submit' name='action' value='check' style='flex:1;padding:10px;background:#2f6bff;border:none;color:#fff;border-radius:4px'>" + String(txt(lang, Txt::WEB_CHECK_UPDATE)) + "</button>";
  h += "<button type='submit' name='action' value='update' style='flex:1;padding:10px;background:#2f6bff;border:none;color:#fff;border-radius:4px'>" + String(txt(lang, Txt::WEB_UPLOAD_FW)) + "</button>";
  h += "</div>";
  h += "</form>";

  h += "<p><a href='/'>«</a></p>";
  h += "</body></html>";
  server.send(200, "text/html", h);
}

// ---------- Web configuration forms ----------
static void pageHead(String& h, const String& title) {
  h += "<!DOCTYPE html><html><head><meta charset='utf-8'>";
  h += "<meta name='viewport' content='width=device-width,initial-scale=1'>";
  h += "<title>" + title + "</title>";
  h += "<style>body{font-family:sans-serif;margin:14px;background:#0f1115;color:#e8e8e8}"
       "h1{font-size:20px;margin:2px 0}h2{font-size:15px;margin:14px 0 6px;color:#8fd3ff}"
       "label{display:block;margin:6px 0 2px;color:#9aa4b2}"
       "input,select{width:100%;padding:7px;margin:0 0 6px;box-sizing:border-box;background:#1a1d24;color:#eee;border:1px solid #333;border-radius:4px}"
       "input[type=checkbox]{width:auto}"
       "input[type=submit]{background:#2f6bff;border:none;color:#fff;font-size:16px;padding:10px;margin-top:8px;cursor:pointer}"
       "a{color:#6cb6ff}</style></head><body>";
}

static void fieldNum(String& h, const char* label, const char* name, long v, long mn, long mx) {
  h += "<label>" + String(label) + "</label>";
  h += "<input type='number' name='" + String(name) + "' value='" + String(v) + "' min='" + String(mn) + "' max='" + String(mx) + "'>";
}

static void fieldChk(String& h, const char* label, const char* name, bool v) {
  h += "<label style='display:flex;align-items:center;gap:8px;margin:8px 0'>";
  h += "<input type='checkbox' name='" + String(name) + "' value='1'" + (v ? " checked" : "") + ">";
  h += String(label) + "</label>";
}

static void fieldSel(String& h, const char* label, const char* name, const char* const* opts, int n, int v) {
  h += "<label>" + String(label) + "</label>";
  h += "<select name='" + String(name) + "'>";
  for (int i = 0; i < n; ++i)
    h += "<option value='" + String(i) + "'" + (i == v ? " selected" : "") + ">" + String(opts[i]) + "</option>";
  h += "</select>";
}

static int sleepIndex(uint8_t min) {
  for (uint8_t i = 0; i < SLEEP_OPTIONS_COUNT; ++i)
    if (SLEEP_OPTIONS_MIN[i] == min) return i;
  return 0;
}

static void settingsFields(String& h, Language lang, const Settings& st) {
  const char* langOpts[2] = { txt(lang, Txt::LANG_RU), txt(lang, Txt::LANG_EN) };
  fieldSel(h, txt(lang, Txt::SET_LANGUAGE), "lang", langOpts, 2, (int)st.language);

  fieldNum(h, txt(lang, Txt::SET_DIGITS), "digits", st.startDigits, 2, 5);

  char sleepLabels[SLEEP_OPTIONS_COUNT][4];
  const char* sleepOpts[SLEEP_OPTIONS_COUNT];
  for (uint8_t i = 0; i < SLEEP_OPTIONS_COUNT; ++i) {
    snprintf(sleepLabels[i], sizeof(sleepLabels[i]), "%u", (unsigned)SLEEP_OPTIONS_MIN[i]);
    sleepOpts[i] = sleepLabels[i];
  }
  fieldSel(h, txt(lang, Txt::SET_SLEEP), "sleep", sleepOpts, SLEEP_OPTIONS_COUNT, sleepIndex(st.sleepMin));

  fieldNum(h, txt(lang, Txt::SET_BRIGHTNESS), "brightness", st.brightness, 1, 5);
  fieldNum(h, txt(lang, Txt::SET_SENSOR_LOCK), "sensorlock", st.sensorLockMs, 0, 5000);

  fieldChk(h, txt(lang, Txt::SET_CONFIRM), "confirm", st.confirm);
  fieldChk(h, txt(lang, Txt::SOUND_MASTER), "sound", !st.mute);
  fieldChk(h, txt(lang, Txt::SOUND_SAVE), "savesound", st.saveSound);
  fieldChk(h, txt(lang, Txt::SOUND_SENSOR), "sensorsound", st.sensorSound);

  fieldNum(h, txt(lang, Txt::SOUND_CLICK_VOLUME), "click", st.clickLevel, 1, 5);
  fieldNum(h, txt(lang, Txt::ALERT_TITLE), "alertstep", st.alertStep, 0, 255);

  fieldChk(h, txt(lang, Txt::TIMER_TITLE), "timeren", st.timerEnabled);
  fieldNum(h, txt(lang, Txt::TIMER_SET_TIME), "timermin", (long)(st.timerPresetSec / 60UL), 0, (long)MAX_TIMER_MINUTES);

  const char* mainOpts[2] = { txt(lang, Txt::MAIN_MODE_COUNT), txt(lang, Txt::MAIN_MODE_REMAINING) };
  fieldSel(h, txt(lang, Txt::SET_MAIN_DISPLAY), "maindisplay", mainOpts, 2, (int)st.mainDisplay);

  const char* extraOpts[3] = { txt(lang, Txt::EXTRA_NONE), txt(lang, Txt::EXTRA_PROGRESS), txt(lang, Txt::EXTRA_PERCENT) };
  fieldSel(h, txt(lang, Txt::SET_EXTRA), "extra", extraOpts, 3, (int)st.mainExtra);

  fieldChk(h, txt(lang, Txt::ROOT_WIFI), "wifi", st.wifiEnabled);
  fieldChk(h, txt(lang, Txt::SET_WEB), "web", st.webEnabled);
  fieldChk(h, txt(lang, Txt::SET_CYCLIC), "cyclic", st.cyclic);

  fieldChk(h, txt(lang, Txt::TARGET_TITLE), "targeten", st.targetEnabled);
  fieldNum(h, txt(lang, Txt::WEB_TARGET), "target", st.target, 0, (long)MAX_TARGET);
}

static void parseSettingsFields(Settings& st) {
  if (server.hasArg("lang")) st.language = (server.arg("lang").toInt() == 1) ? Language::EN : Language::RU;
  if (server.hasArg("digits")) st.startDigits = (uint8_t)constrain(server.arg("digits").toInt(), 2L, 5L);
  if (server.hasArg("sleep")) {
    const long idx = constrain(server.arg("sleep").toInt(), 0L, (long)SLEEP_OPTIONS_COUNT - 1);
    st.sleepMin = SLEEP_OPTIONS_MIN[idx];
  }
  if (server.hasArg("brightness")) st.brightness = (uint8_t)constrain(server.arg("brightness").toInt(), 1L, 5L);
  if (server.hasArg("sensorlock")) st.sensorLockMs = (uint16_t)constrain(server.arg("sensorlock").toInt(), 0L, 5000L);
  st.confirm = server.hasArg("confirm");
  st.mute = !server.hasArg("sound");
  st.saveSound = server.hasArg("savesound");
  st.sensorSound = server.hasArg("sensorsound");
  if (server.hasArg("click")) st.clickLevel = (uint8_t)constrain(server.arg("click").toInt(), 1L, 5L);
  if (server.hasArg("alertstep")) {
    st.alertStep = (uint8_t)constrain(server.arg("alertstep").toInt(), 0L, 255L);
    if (st.alertStep > 0) st.alertStepPreset = st.alertStep;
  }
  st.timerEnabled = server.hasArg("timeren");
  if (server.hasArg("timermin")) st.timerPresetSec = (uint32_t)constrain((long)server.arg("timermin").toInt(), 0L, (long)MAX_TIMER_MINUTES) * 60UL;
  if (server.hasArg("maindisplay")) st.mainDisplay = (MainDisplayMode)constrain(server.arg("maindisplay").toInt(), 0L, 1L);
  if (server.hasArg("extra")) st.mainExtra = (ExtraIndicator)constrain(server.arg("extra").toInt(), 0L, 2L);
  st.wifiEnabled = server.hasArg("wifi");
  st.webEnabled = server.hasArg("web");
  st.cyclic = server.hasArg("cyclic");
  if (server.hasArg("target")) st.target = (int32_t)constrain(server.arg("target").toInt(), 0L, (long)MAX_TARGET);
  st.targetEnabled = server.hasArg("targeten") && st.target > 0;
}

void Net::bind(AppState* app) { app_ = app; }
void Net::setSaveHandler(void (*fn)()) { saveHandler_ = fn; }

void Net::renderSettings() {
  const Language lang = appState_.settings.language;
  String h;
  pageHead(h, txt(lang, Txt::SETTINGS_TITLE));
  h += "<h1>" + String(txt(lang, Txt::SETTINGS_TITLE)) + "</h1>";
  h += "<form method='POST' action='/settings'>";
  settingsFields(h, lang, appState_.settings);
  h += "<input type='submit' value='" + String(txt(lang, Txt::WEB_SAVE)) + "'>";
  h += "</form>";
  h += "<p><a href='/'>«</a> <a href='/variables'>" + String(txt(lang, Txt::WEB_ALL_VARS)) + "</a></p>";
  h += "</body></html>";
  server.send(200, "text/html", h);
}

void Net::handleSaveSettings() {
  if (!app_) { server.send(500, "text/plain", "no app"); return; }
  parseSettingsFields(app_->settings);
  server.sendHeader("Location", "/settings", true);
  server.send(302, "text/plain", "");
  if (saveHandler_) saveHandler_();
}

void Net::renderVariables() {
  const Language lang = appState_.settings.language;
  const AppState& a = appState_;
  String h;
  pageHead(h, txt(lang, Txt::WEB_ALL_VARS));
  h += "<h1>" + String(txt(lang, Txt::WEB_ALL_VARS)) + "</h1>";
  h += "<form method='POST' action='/variables'>";

  h += "<h2>" + String(txt(lang, Txt::WEB_SECTION_COUNTER)) + "</h2>";
  fieldNum(h, txt(lang, Txt::WEB_ROWS), "rows", a.rows, 0, (long)MAX_ROWS);

  h += "<h2>" + String(txt(lang, Txt::WEB_SECTION_SLOTS)) + "</h2>";
  for (uint8_t i = 0; i < MAX_SLOTS; ++i) {
    String nm = "slot" + String(i);
    String nmv = "slotvalid" + String(i);
    String lbl = "S" + String(i + 1);
    h += "<label>" + lbl + "</label>";
    h += "<div style='display:flex;gap:8px;align-items:center'>";
    h += "<input type='number' name='" + nm + "' value='" + String(a.slots[i]) + "' min='0' max='" + String((long)MAX_ROWS) + "' style='flex:1'>";
    h += "<label style='display:flex;align-items:center;gap:4px;margin:0'><input type='checkbox' name='" + nmv + "' value='1'" + (a.slotValid[i] ? " checked" : "") + ">" + String(txt(lang, Txt::WEB_SLOT_VALID)) + "</label>";
    h += "</div>";
  }

  h += "<h2>" + String(txt(lang, Txt::SETTINGS_TITLE)) + "</h2>";
  settingsFields(h, lang, a.settings);

  h += "<input type='submit' value='" + String(txt(lang, Txt::WEB_SAVE)) + "'>";
  h += "</form>";
  h += "<p><a href='/'>«</a> <a href='/settings'>" + String(txt(lang, Txt::SETTINGS_TITLE)) + "</a></p>";
  h += "</body></html>";
  server.send(200, "text/html", h);
}

void Net::handleSaveVariables() {
  if (!app_) { server.send(500, "text/plain", "no app"); return; }
  AppState& a = *app_;
  parseSettingsFields(a.settings);
  if (server.hasArg("rows")) a.rows = (int32_t)constrain(server.arg("rows").toInt(), 0L, (long)MAX_ROWS);
  for (uint8_t i = 0; i < MAX_SLOTS; ++i) {
    String nm = "slot" + String(i);
    if (server.hasArg(nm)) a.slots[i] = (int32_t)constrain(server.arg(nm).toInt(), 0L, (long)MAX_ROWS);
    String nmv = "slotvalid" + String(i);
    a.slotValid[i] = server.hasArg(nmv);
  }
  server.sendHeader("Location", "/variables", true);
  server.send(302, "text/plain", "");
  if (saveHandler_) saveHandler_();
}

void Net::otaPoll() {
  if (otaPhase_ == OtaPhase::Downloading) {
    if (otaClient_) {
      int avail = otaClient_->available();
      if (avail > 0) {
        uint8_t buf[1024];
        size_t toRead = min((size_t)avail, sizeof(buf));
        int r = otaClient_->read(buf, toRead);
        if (r > 0) {
          Update.write(buf, (size_t)r);
          otaWritten_ += (size_t)r;
        }
      }
    }
    bool done = otaWritten_ >= (size_t)otaLen_;
    bool closed = otaClient_ && !otaClient_->connected() && otaClient_->available() == 0;
    if (done || closed) finishDownload();
    return;
  }

  if (otaPhase_ == OtaPhase::Searching) {
    if (forceUpdate_) {
      // Принудительное обновление: скачиваем прошивку без сравнения версий.
      appLog.add("OTA force: download");
      startDownload();
      if (otaPhase_ == OtaPhase::Idle) { appLog.add("OTA download start failed"); finishCheck(false); }
      return;
    }
    const int r = (versionUrl_.length() > 0) ? checkVersion(versionUrl_) : -1;
    if (r > 0) {
      appLog.add("OTA new version: download");
      startDownload();
      if (otaPhase_ == OtaPhase::Idle) { appLog.add("OTA download start failed"); finishCheck(false); }
    } else {
      appLog.add(r == 0 ? "OTA up to date" : "OTA check error %d", r);
      finishCheck(r == 0);
    }
    return;
  }

  if (otaPhase_ == OtaPhase::Idle) {
    if (otaBusy_) return;
    if (tempSession_) {
      // Сессия только для проверки: стартуем сразу, если результат ещё кому-то нужен.
      if (autoUpdOn_ || manualCheck_) {
        lastCheck_ = millis();
        otaPhase_ = OtaPhase::Searching;
      } else {
        finishCheck(false);
      }
      return;
    }
    if (manualCheck_) {
      lastCheck_ = millis();
      otaPhase_ = OtaPhase::Searching;
      return;
    }
    if (!autoUpdOn_ || versionUrl_.length() == 0) return;
    const uint32_t intervalMs = (uint32_t)appState_.settings.updateIntervalMin * 60000UL;
    if ((uint32_t)(millis() - lastCheck_) >= intervalMs) {
      lastCheck_ = millis();
      otaPhase_ = OtaPhase::Searching;
    }
  }
}

void Net::finishCheck(bool upToDate) {
  otaPhase_ = OtaPhase::Idle;
  forceUpdate_ = false;
  if (manualCheck_) {
    result_ = upToDate ? OtaResult::UpToDate : OtaResult::Error;
    manualCheck_ = false;
  }
  if (tempSession_) {
    // Радио поднималось только на время проверки.
    tempSession_ = false;
    if (!wifiOn_ && !webOn_) shutdown();
  }
}

void Net::maybeAutoCheck() {
  if (!autoUpdOn_ || wifiOn_ || webOn_) return;
  if (keepAlive.busy()) return; // не отбираем радио у keep-alive импульса
  if (otaBusy_ || manualCheck_ || otaPhase_ != OtaPhase::Idle) return;
  if (versionUrl_.length() == 0) return;
  const uint32_t intervalMs = (uint32_t)appState_.settings.updateIntervalMin * 60000UL;
  if ((uint32_t)(millis() - lastCheck_) < intervalMs) return;
  lastCheck_ = millis();
  if (ssid_.length() == 0) return; // нет сохранённой сети — проверять не через что
  appLog.add("OTA auto check");
  tempSession_ = true;
  wifiOn();
  beginConnect();
}

void Net::startCheck() {
  if (versionUrl_.length() == 0) { result_ = OtaResult::Error; return; }
  if (manualCheck_) return;
  if (otaPhase_ == OtaPhase::Idle && mode_ != State::Connecting) appLog.add("OTA manual check");
  if (otaPhase_ == OtaPhase::Searching) { manualCheck_ = true; forceUpdate_ = false; return; } // уже идёт автопроверка
  if (otaPhase_ == OtaPhase::Downloading || otaPhase_ == OtaPhase::Finalizing) return;
  manualCheck_ = true;
  forceUpdate_ = false;
  if (mode_ == State::Connected) {
    lastCheck_ = millis();
    otaPhase_ = OtaPhase::Searching;
    return;
  }
  if (mode_ == State::Connecting) return; // проверим сразу после подключения
  if (mode_ == State::Ap || ssid_.length() == 0) {
    manualCheck_ = false;
    result_ = OtaResult::NoInternet;
    return;
  }
  // Радио выключено — поднимаем его только на время проверки.
  tempSession_ = true;
  wifiOn();
  beginConnect();
}

void Net::startForceUpdate() {
  if (updateUrl_.length() == 0) { result_ = OtaResult::Error; return; }
  if (manualCheck_) return;
  if (otaPhase_ == OtaPhase::Idle && mode_ != State::Connecting) appLog.add("OTA force update");
  if (otaPhase_ == OtaPhase::Searching) { manualCheck_ = true; forceUpdate_ = true; return; } // перехватываем текущую проверку
  if (otaPhase_ == OtaPhase::Downloading || otaPhase_ == OtaPhase::Finalizing) return;
  manualCheck_ = true;
  forceUpdate_ = true;
  if (mode_ == State::Connected) {
    lastCheck_ = millis();
    otaPhase_ = OtaPhase::Searching;
    return;
  }
  if (mode_ == State::Connecting) return; // скачаем сразу после подключения
  if (mode_ == State::Ap || ssid_.length() == 0) {
    manualCheck_ = false;
    forceUpdate_ = false;
    result_ = OtaResult::NoInternet;
    return;
  }
  // Радио выключено — поднимаем его только на время обновления.
  tempSession_ = true;
  wifiOn();
  beginConnect();
}

Net::OtaResult Net::takeResult() {
  const OtaResult r = result_;
  result_ = OtaResult::None;
  return r;
}

bool Net::otaUiActive() const {
  if (otaPhase_ == OtaPhase::Downloading || otaPhase_ == OtaPhase::Finalizing) return true;
  return manualCheck_ && (otaPhase_ == OtaPhase::Searching || mode_ == State::Connecting);
}

int Net::otaPercent() const {
  if (otaPhase_ != OtaPhase::Downloading || otaLen_ <= 0) return -1;
  const long p = (long)((uint64_t)otaWritten_ * 100ULL / (uint64_t)otaLen_);
  return (int)constrain(p, 0L, 100L);
}

void Net::startDownload() {
  otaClient_ = new WiFiClientSecure();
  otaClient_->setInsecure();
  otaHttp_ = new HTTPClient();
  otaHttp_->setTimeout(30000);
  if (!otaHttp_->begin(*otaClient_, updateUrl_)) { cleanupOta(); return; }
  int code = otaHttp_->GET();
  if (code != HTTP_CODE_OK) { cleanupOta(); return; }
  otaLen_ = otaHttp_->getSize();
  if (otaLen_ <= 0 || !Update.begin((size_t)otaLen_)) { cleanupOta(); return; }
  otaWritten_ = 0;
  otaPhase_ = OtaPhase::Downloading;
  appLog.add("OTA downloading %d B", (int)otaLen_);
}

void Net::cleanupOta() {
  if (otaHttp_) { otaHttp_->end(); delete otaHttp_; otaHttp_ = nullptr; }
  if (otaClient_) { delete otaClient_; otaClient_ = nullptr; }
  otaLen_ = 0;
  otaWritten_ = 0;
  otaPhase_ = OtaPhase::Idle;
}

void Net::finishDownload() {
  bool ok = (otaWritten_ == (size_t)otaLen_) && Update.end(true);
  if (otaHttp_) { otaHttp_->end(); delete otaHttp_; otaHttp_ = nullptr; }
  if (otaClient_) { delete otaClient_; otaClient_ = nullptr; }
  otaLen_ = 0;
  otaWritten_ = 0;
  if (ok) {
    otaPhase_ = OtaPhase::Finalizing;
    appLog.add("OTA installed, reboot");
    display.otaScreen(txt(appState_.settings.language, Txt::OTA_UPDATING), -1);
    delay(600);
    ESP.restart();
  } else {
    appLog.add("OTA download failed");
    finishCheck(false);
  }
}

int Net::checkVersion(const String& verUrl) {
  if (verUrl.length() == 0) return -1;
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.setTimeout(10000);
  if (!http.begin(client, verUrl)) return -1;
  int code = http.GET();
  if (code != HTTP_CODE_OK) { http.end(); return -1; }
  String body = http.getString();
  http.end();
  long remote = body.toInt();
  if (remote <= 0) return -1;
  return (remote > (long)FIRMWARE_VERSION) ? 1 : 0;
}

bool Net::updateFromUrl(const String& url) {
  if (url.length() == 0) return false;
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.setTimeout(30000);
  if (!http.begin(client, url)) return false;
  int code = http.GET();
  if (code != HTTP_CODE_OK) { http.end(); return false; }
  int len = http.getSize();
  if (len <= 0) { http.end(); return false; }
  if (!Update.begin((size_t)len)) { http.end(); return false; }
  size_t written = Update.writeStream(*http.getStreamPtr());
  bool ok = (written == (size_t)len) && Update.end(true);
  http.end();
  appLog.add("OTA URL update %s", ok ? "OK" : "FAIL");
  return ok;
}

void Net::saveUpdateUrls() {
  prefs.begin("netcfg", false);
  prefs.putString("verurl", versionUrl_);
  prefs.putString("fwurl", updateUrl_);
  prefs.end();
}

void Net::handleUpdateUrl() {
  const Language lang = appState_.settings.language;
  String fw = server.arg("firmware"); fw.trim();
  String ver = server.arg("version"); ver.trim();
  String action = server.arg("action");

  if (action == "save") {
    versionUrl_ = ver;
    updateUrl_ = fw;
    saveUpdateUrls();
    server.sendHeader("Location", "/update", true);
    server.send(302, "text/plain", "");
    return;
  }

  if (action == "check") {
    int r = checkVersion(ver.length() ? ver : versionUrl_);
    String msg;
    if (r > 0) msg = txt(lang, Txt::WEB_UPDATE_AVAILABLE);
    else if (r == 0) msg = txt(lang, Txt::WEB_UP_TO_DATE);
    else msg = txt(lang, Txt::WEB_UPDATE_ERROR);
    server.send(200, "text/html", String("<meta charset='utf-8'>") + msg + " <a href='/update'>«</a>");
    return;
  }

  if (action == "update") {
    String url = fw.length() ? fw : updateUrl_;
    if (url.length() == 0) { server.send(400, "text/plain", "empty url"); return; }
    server.send(200, "text/html", String("<meta charset='utf-8'>") + txt(lang, Txt::WEB_UPDATING));
    delay(200);
    if (updateFromUrl(url)) { delay(300); ESP.restart(); }
    return;
  }

  server.sendHeader("Location", "/update", true);
  server.send(302, "text/plain", "");
}


