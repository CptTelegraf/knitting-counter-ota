#pragma once
#include <Arduino.h>
#include <U8g2lib.h>
#include "Config.h"

class LogBuffer;

class DisplayCore {
public:
  DisplayCore();
  void begin();
  void setBrightness(uint8_t level);
  void splash(Language lang);

  void mainScreen(const AppState& s, uint32_t timerRemainingSec,
                  uint8_t alertStep, uint8_t batteryLevel, bool batteryValid,
                  NetIcon icon = NetIcon::None, OtaIcon otaIcon = OtaIcon::None);
  void verticalList(Language lang, const char* title, const char* const* items,
                    uint8_t count, uint8_t selected,
                    const char* corner = nullptr, bool savedIcon = false,
                    bool numbered = false);
  void confirmScreen(Language lang, const char* title, bool yes);
  void toggleScreen(Language lang, const char* title, bool current, bool selected, bool savedIcon = false);
  void choiceList(Language lang, const char* title, const char* const* items,
                  uint8_t count, uint8_t selected, uint8_t current);
  void numberEditor(Language lang, const char* title, int32_t value,
                    uint8_t cursor, uint8_t fixedDigits, bool saveHint = true);
  void timeEditor(Language lang, const char* title, uint8_t hour, uint8_t minute,
                  uint8_t cursor, bool saveHint = true);
  void settingSlider(Language lang, const char* title,
                     int32_t minValue, int32_t maxValue, int32_t value,
                     bool tenth, const char* selectedText);
  void message(Language lang, const char* title, const char* line1, const char* line2);
  void wifiScreen(Language lang, const char* title, const char* status,
                  const char* ssidLine, const char* passLine,
                  const char* hint1, const char* hint2);
  void otaScreen(const char* status, int percent);
  void aboutScreen(Language lang, const char* title, const char* syncTime = nullptr);
  void logScreen(Language lang, const char* title, const LogBuffer& log, uint16_t scrollFromBottom);
  void sleep();
  void wake();
  bool sleeping() const { return sleeping_; }

private:
  U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled;
  bool sleeping_ = false;
  void centerText(const char* text, int y);
  void drawBattery(uint8_t cells, bool valid);
  void drawLargeNumber(const char* text);
  void drawTimer(uint32_t seconds);
  void drawTargetCorner(Language lang, int32_t value);
  void drawTitle(const char* text, int right);
  void drawCheck(int x, int yc);
  void drawWifiIcon(int cx, int cy);
  void drawApIcon(int cx, int cy);
  void drawWebIcon(int cx, int cy);
  void drawWifiConnecting(int cx, int cy);
  void drawSearchIcon(int cx, int cy);
  void drawDownloadIcon(int cx, int cy);
};
