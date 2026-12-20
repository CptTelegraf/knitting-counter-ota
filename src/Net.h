#pragma once
#include <Arduino.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include "Config.h"

class Net {
public:
  enum class State : uint8_t { Off, Connecting, Connected, Ap };

  void begin();
  void apply(bool wifi, bool web); // non-blocking: start connect/AP or shutdown
  void update();             // non-blocking state machine (call from loop)
  void startAp();            // enter AP config mode
  void connectSaved();       // connect to the saved network (long OK)
  bool connected() const;
  State state() const;
  String ip() const;
  String ssid() const;
  String pass() const;

  void setStatus(const AppState& s, uint32_t timerRemaining,
                 uint8_t batteryPercent, float batteryVoltage, bool batteryValid);

  void bind(AppState* app);            // pointer to live AppState (web writes)
  void setSaveHandler(void (*fn)());   // apply side effects + save after web change

  OtaPhase otaPhase() const { return otaPhase_; }
  void checkNow();                       // ручная проверка обновления
  bool updateFromUrl(const String& url); // download+flash firmware from URL
  const char* syncTime() const { return syncTime_; }
  String updateUrl() const { return updateUrl_; }
  String versionUrl() const { return versionUrl_; }

private:
  bool wifiOn_ = false;
  bool webOn_ = false;
  bool autoUpdOn_ = false;
  bool otaBusy_ = false;
  State mode_ = State::Off;
  uint32_t connectStart_ = 0;
  uint32_t apStart_ = 0;
  bool serverRunning_ = false;
  bool wifiInit_ = false;

  String ssid_;
  String pass_;

  AppState appState_;
  uint32_t timerRemaining_ = 0;
  uint8_t batteryPercent_ = 0;
  float batteryVoltage_ = 0.0f;
  bool batteryValid_ = false;

  AppState* app_ = nullptr;
  void (*saveHandler_)() = nullptr;

  String versionUrl_;
  String updateUrl_;
  uint32_t lastCheck_ = 0;

  OtaPhase otaPhase_ = OtaPhase::Idle;
  WiFiClientSecure* otaClient_ = nullptr;
  HTTPClient* otaHttp_ = nullptr;
  int otaLen_ = 0;
  size_t otaWritten_ = 0;
  char syncTime_[32] = {0};
  bool timeSynced_ = false;
  uint32_t lastTimeSyncTry_ = 0;

  void beginConnect();
  void startServices();
  void stopServer();
  void shutdown();
  void wifiOn();
  void handleRoot();
  void handleSave();
  void handleSaveSettings();
  void handleSaveVariables();
  void handleUpdateUrl();
  void renderRoot();
  void renderConfigForm();
  void renderUpdateForm();
  void renderSettings();
  void renderVariables();
  int checkVersion(const String& verUrl);
  void saveUpdateUrls();
  void otaPoll();
  void startDownload();
  void cleanupOta();
  void finishDownload();
};
