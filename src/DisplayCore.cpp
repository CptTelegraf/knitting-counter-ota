#include "DisplayCore.h"
#include "Texts.h"
#include "MenuCore.h"
#include "Log.h"
#include <string.h>

extern MenuCore menu; // якорь бегущей строки — время последней навигации

DisplayCore::DisplayCore()
  : oled(U8G2_R0, U8X8_PIN_NONE, PIN_OLED_SCL, PIN_OLED_SDA) {}

void DisplayCore::begin() {
  oled.begin();
  oled.setI2CAddress(OLED_ADDR << 1);
  setBrightness(DEF_BRIGHTNESS);
  oled.clearBuffer();
  oled.sendBuffer();
}

void DisplayCore::setBrightness(uint8_t level) {
  level = constrain(level, 1, 5);
  static const uint8_t contrast[5] = {15, 45, 90, 170, 255};
  oled.setContrast(contrast[level - 1]);
}

void DisplayCore::centerText(const char* text, int y) {
  oled.setFont(u8g2_font_unifont_t_cyrillic);
  int w = oled.getUTF8Width(text ? text : "");
  oled.drawUTF8(max(0, (128 - w) / 2), y, text ? text : "");
}

void DisplayCore::splash(Language lang) {
  oled.clearBuffer();
  centerText(txt(lang, Txt::SPLASH_SUBTITLE), 28);
  centerText(txt(lang, Txt::SPLASH_TITLE), 48);
  oled.sendBuffer();
}

void DisplayCore::drawTimer(uint32_t seconds) {
  uint32_t h = seconds / 3600UL;
  uint32_t m = (seconds / 60UL) % 60UL;
  uint32_t s = seconds % 60UL;
  char b[12];
  if (h > 0) snprintf(b, sizeof(b), "%lu:%02lu", (unsigned long)h, (unsigned long)m);
  else snprintf(b, sizeof(b), "%02lu:%02lu", (unsigned long)m, (unsigned long)s);
  oled.setFont(u8g2_font_6x10_tf);
  oled.drawStr(1, 9, b);
}

void DisplayCore::drawTargetCorner(Language lang, int32_t value) {
  char b[24];
  snprintf(b, sizeof(b), txt(lang, Txt::TARGET_CORNER_FMT), (long)max<int32_t>(0, value));
  oled.setFont(u8g2_font_6x12_t_cyrillic);
  int w = oled.getUTF8Width(b);
  oled.drawUTF8(126 - w, 12, b);
}

void DisplayCore::drawTitle(const char* text, int right) {
  if (!text || !*text) return;
  oled.setFont(u8g2_font_5x8_t_cyrillic);
  const int w = oled.getUTF8Width(text);
  const int areaW = right - 2;
  if (w <= areaW) {
    oled.drawUTF8(2, 9, text);
    return;
  }
  const int maxOffset = w - areaW;
  const uint32_t moveMs = (uint32_t)maxOffset * MARQUEE_MS_PER_PX;
  const uint32_t cycle = MARQUEE_DELAY_MS + moveMs + MARQUEE_END_PAUSE_MS;
  const uint32_t p = (uint32_t)(millis() - menu.lastInput) % cycle;
  int x = 2;
  if (p > MARQUEE_DELAY_MS && p < MARQUEE_DELAY_MS + moveMs)
    x -= (int)((uint32_t)maxOffset * (p - MARQUEE_DELAY_MS) / moveMs);
  else if (p >= MARQUEE_DELAY_MS + moveMs)
    x -= maxOffset;
  oled.setClipWindow(2, 0, right, 64);
  oled.drawUTF8(x, 9, text);
  oled.setMaxClipWindow();
}

void DisplayCore::drawBattery(uint8_t cells, bool valid) {
  const int x = 104, y = 53, w = 20, h = 9;
  oled.drawFrame(x, y, w, h);
  oled.drawBox(x + w, y + 3, 2, 3);
  if (!valid) {
    // Unconnected battery monitor: empty outline only.
    return;
  }
  cells = constrain(cells, 0, 4);
  for (uint8_t i = 0; i < 4; ++i) {
    if (i < cells) oled.drawBox(x + 2 + i * 4, y + 2, 3, 5);
    else oled.drawFrame(x + 2 + i * 4, y + 2, 3, 5);
  }
}

void DisplayCore::drawLargeNumber(const char* text) {
  oled.setFont(u8g2_font_logisoso32_tn);
  int w = oled.getStrWidth(text ? text : "");
  if (w > 126) { oled.setFont(u8g2_font_logisoso28_tn); w = oled.getStrWidth(text ? text : ""); }
  if (w > 126) { oled.setFont(u8g2_font_logisoso24_tn); w = oled.getStrWidth(text ? text : ""); }
  oled.drawStr(max(0, (128 - w) / 2), 50, text ? text : "");
}

void DisplayCore::mainScreen(const AppState& s, uint32_t timerRemainingSec,
                             uint8_t alertStep, uint8_t batteryLevel, bool batteryValid,
                             NetIcon icon, OtaIcon otaIcon) {
  if (sleeping_) return;
  oled.clearBuffer();

  if (s.settings.timerEnabled) drawTimer(timerRemainingSec);
  if (s.settings.targetEnabled) drawTargetCorner(s.settings.language, s.settings.target);
  switch (icon) {
    case NetIcon::HomeWifi:   drawWifiIcon(58, 7); break;
    case NetIcon::Connecting: drawWifiConnecting(58, 7); break;
    case NetIcon::Ap:         drawApIcon(58, 7);   break;
    case NetIcon::Web:        drawWebIcon(58, 7);  break;
    default: break;
  }
  switch (otaIcon) {
    case OtaIcon::Search:   drawSearchIcon(74, 7); break;
    case OtaIcon::Download: drawDownloadIcon(74, 7); break;
    default: break;
  }

  // Alert step indicator in lower-left, battery in lower-right.
  if (alertStep > 0) {
    char a[24];
    snprintf(a, sizeof(a), txt(s.settings.language, Txt::ALERT_STEP_FMT), (unsigned)alertStep);
    oled.setFont(u8g2_font_5x8_t_cyrillic);
    oled.drawUTF8(2, 62, a);
  }

  char text[20] = {0};

  switch (s.settings.mainDisplay) {
    case MainDisplayMode::Count:
      snprintf(text, sizeof(text), "%ld", (long)max<int32_t>(0, s.rows));
      while (strlen(text) < s.settings.startDigits) {
        char temp[20]; snprintf(temp, sizeof(temp), "0%s", text); snprintf(text, sizeof(text), "%s", temp);
      }
      drawLargeNumber(text);
      break;

    case MainDisplayMode::Remaining: {
      int32_t value = s.settings.targetEnabled ? max<int32_t>(0, s.settings.target - s.rows) : 0;
      snprintf(text, sizeof(text), "%ld", (long)value);
      while (strlen(text) < s.settings.startDigits) {
        char temp[20]; snprintf(temp, sizeof(temp), "0%s", text); snprintf(text, sizeof(text), "%s", temp);
      }
      drawLargeNumber(text);
      break;
    }
  }

  // Дополнительный индикатор в нижней центральной области (только при заданной цели).
  if (s.settings.targetEnabled && s.settings.target > 0) {
    if (s.settings.mainExtra == ExtraIndicator::Progress) {
      int fill = constrain((int)(100LL * s.rows / s.settings.target), 0, 100);
      oled.drawFrame(44, 55, 52, 6);
      if (fill > 0) oled.drawBox(46, 57, max(1, (48 * fill) / 100), 2);
    } else if (s.settings.mainExtra == ExtraIndicator::Percent) {
      int pct = constrain((int)(100LL * s.rows / s.settings.target), 0, 100);
      char p[8];
      snprintf(p, sizeof(p), "%d%%", pct);
      oled.setFont(u8g2_font_5x8_t_cyrillic);
      int w = oled.getStrWidth(p);
      oled.drawStr((128 - w) / 2, 62, p);
    }
  }

  uint8_t cells = batteryValid ? (uint8_t)((batteryLevel + 24) / 25) : 0;
  drawBattery(cells, batteryValid);
  oled.sendBuffer();
}

void DisplayCore::verticalList(Language lang, const char* title, const char* const* items,
                               uint8_t count, uint8_t selected,
                               const char* corner, bool savedIcon, bool numbered) {
  oled.clearBuffer();
  oled.setFont(u8g2_font_5x8_t_cyrillic);
  int cornerLeft = 128;
  if (corner) cornerLeft = 125 - oled.getStrWidth(corner);
  drawTitle(title, cornerLeft);
  if (corner) {
    int w = oled.getStrWidth(corner);
    oled.drawStr(125 - w, 9, corner);
  }

  oled.setFont(u8g2_font_unifont_t_cyrillic);
  int first = 0;
  if (count > 3) first = constrain((int)selected - 1, 0, (int)count - 3);
  const int y[3] = {26, 43, 60};

  for (int r = 0; r < 3; ++r) {
    int idx = first + r;
    if (idx >= count) break;
    const bool isSel = ((uint8_t)idx == selected);
    if (isSel) {
      oled.drawBox(2, y[r] - 14, 124, 16);
      oled.setDrawColor(0);
    }
    const int textX = numbered ? 20 : 6;
    const char* text = items[idx] ? items[idx] : "";
    if (numbered) {
      char num[8];
      snprintf(num, sizeof(num), "%u.", (unsigned)(idx + 1));
      oled.drawStr(6, y[r], num);
    }
    if (isSel) {
      int w = oled.getUTF8Width(text);
      int areaW = 125 - textX;
      if (w > areaW) {
        int maxOffset = w - areaW;
        uint32_t moveMs = (uint32_t)maxOffset * MARQUEE_MS_PER_PX;
        uint32_t cycle = MARQUEE_DELAY_MS + moveMs + MARQUEE_END_PAUSE_MS;
        uint32_t p = (uint32_t)(millis() - menu.lastInput) % cycle;
        int sx = textX;
        if (p > MARQUEE_DELAY_MS && p < MARQUEE_DELAY_MS + moveMs)
          sx -= (int)((uint32_t)maxOffset * (p - MARQUEE_DELAY_MS) / moveMs);
        else if (p >= MARQUEE_DELAY_MS + moveMs)
          sx -= maxOffset;
        oled.setDrawColor(1);
        oled.drawBox(textX, y[r] - 14, areaW, 16);
        oled.setDrawColor(0);
        oled.setClipWindow(textX, 0, 125, 64);
        oled.drawUTF8(sx, y[r], text);
        oled.setMaxClipWindow();
      } else {
        oled.drawUTF8(textX, y[r], text);
      }
    } else {
      oled.drawUTF8(textX, y[r], text);
    }
    oled.setDrawColor(1);
  }

  if (savedIcon) {
    oled.drawLine(115, 57, 118, 60);
    oled.drawLine(118, 60, 124, 53);
  }

  oled.sendBuffer();
}

void DisplayCore::confirmScreen(Language lang, const char* title, bool yes) {
  oled.clearBuffer();
  centerText(title, 13);
  oled.setFont(u8g2_font_unifont_t_cyrillic);

  if (yes) {
    oled.drawBox(4, 20, 120, 18);
    oled.setDrawColor(0);
    oled.drawUTF8(12, 34, txt(lang, Txt::CONFIRM_YES));
    oled.setDrawColor(1);
    oled.drawUTF8(12, 56, txt(lang, Txt::CONFIRM_NO));
  } else {
    oled.drawUTF8(12, 34, txt(lang, Txt::CONFIRM_YES));
    oled.drawBox(4, 39, 120, 18);
    oled.setDrawColor(0);
    oled.drawUTF8(12, 53, txt(lang, Txt::CONFIRM_NO));
    oled.setDrawColor(1);
  }
  oled.setFont(u8g2_font_5x8_t_cyrillic);
  oled.drawUTF8(2, 63, txt(lang, Txt::HINT_SELECT_OK));
  oled.sendBuffer();
}

void DisplayCore::toggleScreen(Language lang, const char* title, bool current, bool selected, bool savedIcon) {
  oled.clearBuffer();
  drawTitle(title, 126);

  oled.setFont(u8g2_font_unifont_t_cyrillic);
  const char* on = txt(lang, Txt::STATE_ON);   // "Включено"
  const char* off = txt(lang, Txt::STATE_OFF); // "Выключено"

  const int yTop = 26;   // baseline of the top option
  const int yBot = 46;   // baseline of the bottom option
  const int tx = 22;     // text x (after the checkmark column)

  const bool chkTop = current;    // checkmark next to the saved state
  const bool chkBot = !current;
  const bool selTop = selected;   // highlight next to the temporary selection
  const bool selBot = !selected;

  // Top option ("Включено")
  if (selTop) {
    oled.drawBox(4, yTop - 14, 120, 18);
    oled.setDrawColor(0);
    if (chkTop) drawCheck(9, yTop - 5);
    oled.drawUTF8(tx, yTop, on);
    oled.setDrawColor(1);
  } else {
    if (chkTop) drawCheck(9, yTop - 5);
    oled.drawUTF8(tx, yTop, on);
  }

  // Bottom option ("Выключено")
  if (selBot) {
    oled.drawBox(4, yBot - 14, 120, 18);
    oled.setDrawColor(0);
    if (chkBot) drawCheck(9, yBot - 5);
    oled.drawUTF8(tx, yBot, off);
    oled.setDrawColor(1);
  } else {
    if (chkBot) drawCheck(9, yBot - 5);
    oled.drawUTF8(tx, yBot, off);
  }

  oled.setFont(u8g2_font_5x8_t_cyrillic);
  oled.drawUTF8(2, 61, txt(lang, Txt::HINT_CHANGE_OK));
  if (savedIcon) {
    oled.drawLine(115, 55, 118, 58);
    oled.drawLine(118, 58, 124, 51);
  }
  oled.sendBuffer();
}

void DisplayCore::drawCheck(int x, int yc) {
  oled.drawLine(x, yc - 1, x + 4, yc + 3);
  oled.drawLine(x + 4, yc + 3, x + 10, yc - 5);
}

void DisplayCore::drawWifiIcon(int cx, int cy) {
  oled.drawDisc(cx, cy + 3, 2);
  oled.drawCircle(cx, cy, 2, U8G2_DRAW_UPPER_RIGHT | U8G2_DRAW_UPPER_LEFT);
  oled.drawCircle(cx, cy, 5, U8G2_DRAW_UPPER_RIGHT | U8G2_DRAW_UPPER_LEFT);
}

void DisplayCore::drawApIcon(int cx, int cy) {
  oled.drawDisc(cx, cy, 2);
  oled.drawCircle(cx, cy, 4, U8G2_DRAW_ALL);
  oled.drawCircle(cx, cy, 6, U8G2_DRAW_ALL);
}

void DisplayCore::drawWebIcon(int cx, int cy) {
  oled.drawCircle(cx, cy, 6, U8G2_DRAW_ALL);
  oled.drawHLine(cx - 6, cy, 13);
  oled.drawVLine(cx, cy - 6, 13);
}

void DisplayCore::drawWifiConnecting(int cx, int cy) {
  uint32_t s = (millis() / 250) % 4; // 0..3 — фаза анимации подключения
  oled.drawDisc(cx, cy + 3, 2);
  if (s >= 1) oled.drawCircle(cx, cy, 2, U8G2_DRAW_UPPER_RIGHT | U8G2_DRAW_UPPER_LEFT);
  if (s >= 2) oled.drawCircle(cx, cy, 5, U8G2_DRAW_UPPER_RIGHT | U8G2_DRAW_UPPER_LEFT);
}

void DisplayCore::drawSearchIcon(int cx, int cy) {
  oled.drawCircle(cx - 2, cy - 2, 4, U8G2_DRAW_ALL);
  oled.drawLine(cx + 2, cy + 2, cx + 6, cy + 6);
}

void DisplayCore::drawDownloadIcon(int cx, int cy) {
  oled.drawVLine(cx, cy - 5, 7);
  oled.drawLine(cx - 3, cy - 2, cx, cy + 1);
  oled.drawLine(cx + 3, cy - 2, cx, cy + 1);
  oled.drawHLine(cx - 4, cy + 3, 9);
}

void DisplayCore::otaScreen(const char* status, int percent) {
  oled.clearBuffer();
  oled.setFont(u8g2_font_5x8_t_cyrillic);
  const char* t = status ? status : "";
  int w = oled.getUTF8Width(t);
  oled.drawUTF8(max(0, (128 - w) / 2), 26, t);
  if (percent >= 0) {
    int p = constrain(percent, 0, 100);
    oled.drawFrame(14, 38, 100, 14);
    oled.drawBox(16, 40, (96 * p) / 100, 10);
    char b[8];
    snprintf(b, sizeof(b), "%d%%", p);
    int bw = oled.getStrWidth(b);
    oled.drawStr((128 - bw) / 2, 60, b);
  }
  oled.sendBuffer();
}

void DisplayCore::wifiScreen(Language lang, const char* title, const char* status,
                             const char* ssidLine, const char* passLine,
                             const char* hint1, const char* hint2) {
  oled.clearBuffer();
  drawTitle(title, 126);
  oled.setFont(u8g2_font_5x8_t_cyrillic);

  const char* lines[5] = { status, ssidLine, passLine, hint1, hint2 };
  const int ys[5] = { 22, 33, 44, 55, 63 };
  for (int i = 0; i < 5; ++i) {
    const char* t = lines[i] ? lines[i] : "";
    int w = oled.getUTF8Width(t);
    oled.drawUTF8(max(0, (128 - w) / 2), ys[i], t);
  }
  oled.sendBuffer();
}

void DisplayCore::choiceList(Language lang, const char* title, const char* const* items,
                             uint8_t count, uint8_t selected, uint8_t current) {
  oled.clearBuffer();
  drawTitle(title, 126);

  oled.setFont(u8g2_font_unifont_t_cyrillic);
  int first = 0;
  if (count > 3) first = constrain((int)selected - 1, 0, (int)count - 3);
  const int y[3] = {26, 43, 60};

  for (int r = 0; r < 3; ++r) {
    int idx = first + r;
    if (idx >= count) break;
    const bool isSel = ((uint8_t)idx == selected);
    if (isSel) {
      oled.drawBox(2, y[r] - 14, 124, 16);
      oled.setDrawColor(0);
    }
    if ((uint8_t)idx == current) drawCheck(9, y[r] - 5);
    const char* text = items[idx] ? items[idx] : "";
    if (isSel) {
      int w = oled.getUTF8Width(text);
      int areaW = 125 - 22;
      if (w > areaW) {
        int maxOffset = w - areaW;
        uint32_t moveMs = (uint32_t)maxOffset * MARQUEE_MS_PER_PX;
        uint32_t cycle = MARQUEE_DELAY_MS + moveMs + MARQUEE_END_PAUSE_MS;
        uint32_t p = (uint32_t)(millis() - menu.lastInput) % cycle;
        int sx = 22;
        if (p > MARQUEE_DELAY_MS && p < MARQUEE_DELAY_MS + moveMs)
          sx -= (int)((uint32_t)maxOffset * (p - MARQUEE_DELAY_MS) / moveMs);
        else if (p >= MARQUEE_DELAY_MS + moveMs)
          sx -= maxOffset;
        oled.setDrawColor(1);
        oled.drawBox(22, y[r] - 14, areaW, 16);
        oled.setDrawColor(0);
        oled.setClipWindow(22, 0, 125, 64);
        oled.drawUTF8(sx, y[r], text);
        oled.setMaxClipWindow();
      } else {
        oled.drawUTF8(22, y[r], text);
      }
    } else {
      oled.drawUTF8(22, y[r], text);
    }
    oled.setDrawColor(1);
  }

  oled.sendBuffer();
}

void DisplayCore::numberEditor(Language lang, const char* title, int32_t value,
                               uint8_t cursor, uint8_t fixedDigits, bool saveHint) {
  oled.clearBuffer();
  drawTitle(title, 126);

  // Always render the requested field width (4 digits for rows/slots, 5 for target).
  char s[16];
  snprintf(s, sizeof(s), "%ld", (long)max<int32_t>(0, value));
  size_t len = strlen(s);
  while (len < fixedDigits && len < sizeof(s)-1) {
    memmove(s + 1, s, len + 1);
    s[0] = '0';
    ++len;
  }
  uint8_t digits = (uint8_t)len;
  if (digits == 0) { strcpy(s, "0"); digits = 1; }
  if (cursor >= digits) cursor = digits - 1;

  oled.setFont(u8g2_font_logisoso32_tn);
  int w = oled.getStrWidth(s);
  if (w > 126) { oled.setFont(u8g2_font_logisoso28_tn); w = oled.getStrWidth(s); }
  int x0 = max(0, (128 - w) / 2);
  oled.drawStr(x0, 49, s);

  int fromLeft = digits - 1 - cursor;
  String left(s);
  left = left.substring(0, fromLeft);
  String one(s);
  one = one.substring(fromLeft, fromLeft + 1);
  int x = x0 + oled.getStrWidth(left.c_str());
  int dw = max(6, (int)oled.getStrWidth(one.c_str()));
  oled.drawBox(x, 51, dw - 1, 4);

  oled.setFont(u8g2_font_5x8_t_cyrillic);
  if (saveHint)
    oled.drawUTF8(2, 62, txt(lang, Txt::HINT_EDIT_SAVE));
  oled.drawUTF8(94, 62, txt(lang, Txt::HINT_BACK));
  oled.sendBuffer();
}

void DisplayCore::timeEditor(Language lang, const char* title, uint8_t hour,
                             uint8_t minute, uint8_t cursor, bool saveHint) {
  oled.clearBuffer();
  drawTitle(title, 126);

  char s[6];
  snprintf(s, sizeof(s), "%02u:%02u", hour, minute);

  oled.setFont(u8g2_font_logisoso28_tn);
  int w = oled.getStrWidth(s);
  int x0 = max(0, (128 - w) / 2);
  oled.drawStr(x0, 47, s);

  // Cursor map: 0=min units -> string index 4; 1=min tens -> 3;
  // 2=hour units -> 1; 3=hour tens -> 0. This deliberately skips ':'
  static const uint8_t indexFromLeft[4] = {4, 3, 1, 0};
  uint8_t idx = indexFromLeft[min<uint8_t>(cursor, 3)];
  String prefix(s);
  prefix = prefix.substring(0, idx);
  char one[2] = {s[idx], '\0'};
  int x = x0 + oled.getStrWidth(prefix.c_str());
  int dw = max(6, (int)oled.getStrWidth(one));
  oled.drawBox(x, 50, dw - 1, 4);

  oled.setFont(u8g2_font_5x8_t_cyrillic);
  oled.drawUTF8(2, 62, saveHint ? txt(lang, Txt::HINT_EDIT_NEXT) : "");
  oled.drawUTF8(91, 62, txt(lang, Txt::HINT_BACK));
  oled.sendBuffer();
}

void DisplayCore::settingSlider(Language lang, const char* title,
                                int32_t minValue, int32_t maxValue, int32_t value,
                                bool tenth, const char* selectedText) {
  oled.clearBuffer();
  drawTitle(title, 126);

  char l[16], r[16];
  if (tenth) {
    snprintf(l, sizeof(l), "%ld.%ld", (long)(minValue / 10), (long)(abs(minValue % 10)));
    snprintf(r, sizeof(r), "%ld.%ld", (long)(maxValue / 10), (long)(abs(maxValue % 10)));
  } else {
    snprintf(l, sizeof(l), "%ld", (long)minValue);
    snprintf(r, sizeof(r), "%ld", (long)maxValue);
  }
  oled.drawStr(3, 22, l);
  int rw = oled.getStrWidth(r);
  oled.drawStr(125 - rw, 22, r);

  oled.drawHLine(9, 35, 110);
  oled.drawVLine(9, 31, 9);
  oled.drawVLine(119, 31, 9);

  int x = 9;
  if (maxValue > minValue)
    x += (int)((int64_t)(value - minValue) * 110LL / (maxValue - minValue));
  x = constrain(x, 9, 119);
  oled.drawDisc(x, 35, 4);

  oled.setFont(u8g2_font_unifont_t_cyrillic);
  const char* st = selectedText ? selectedText : "";
  int sw = oled.getUTF8Width(st);
  oled.drawUTF8(max(0, (128 - sw) / 2), 52, st);

  oled.setFont(u8g2_font_5x8_t_cyrillic);
  oled.drawUTF8(2, 63, txt(lang, Txt::HINT_SLIDER_SAVE));
  oled.sendBuffer();
}

void DisplayCore::message(Language lang, const char* title, const char* line1, const char* line2) {
  oled.clearBuffer();
  drawTitle(title, 126);
  oled.setFont(u8g2_font_unifont_t_cyrillic);
  int w1 = oled.getUTF8Width(line1 ? line1 : "");
  oled.drawUTF8(max(0, (128 - w1) / 2), 37, line1 ? line1 : "");
  int w2 = oled.getUTF8Width(line2 ? line2 : "");
  oled.drawUTF8(max(0, (128 - w2) / 2), 54, line2 ? line2 : "");
  oled.sendBuffer();
}

void DisplayCore::aboutScreen(Language lang, const char* title, const char* syncTime) {
  oled.clearBuffer();
  drawTitle(title, 126);

  oled.setFont(u8g2_font_5x8_t_cyrillic);
  const char* lines[4];
  int n = 3;
  lines[0] = txt(lang, Txt::ABOUT_LINE1);
  lines[1] = txt(lang, Txt::ABOUT_LINE2);
  lines[2] = txt(lang, Txt::ABOUT_LINE3);
  char timeLine[32];
  if (syncTime && syncTime[0]) {
    snprintf(timeLine, sizeof(timeLine), txt(lang, Txt::ABOUT_TIME_FMT), syncTime);
    lines[3] = timeLine;
    n = 4;
  }
  const int ys[4] = { 26, 40, 54, 62 };
  for (int i = 0; i < n; ++i) {
    int w = oled.getUTF8Width(lines[i]);
    oled.drawUTF8(max(0, (128 - w) / 2), ys[i], lines[i]);
  }
  oled.sendBuffer();
}

void DisplayCore::logScreen(Language lang, const char* title, const LogBuffer& log, uint16_t scrollFromBottom) {
  oled.clearBuffer();
  // Самый мелкий шрифт с кириллицей: строка ~32 символа, 8 строк лога + заголовок.
  oled.setFont(u8g2_font_4x6_t_cyrillic);
  oled.drawUTF8(2, 6, title ? title : "");

  const uint16_t total = log.count();
  if (total == 0) {
    oled.drawUTF8(2, 16, txt(lang, Txt::LOG_EMPTY));
    oled.sendBuffer();
    return;
  }

  const uint16_t visible = 8;
  uint16_t maxScroll = (total > visible) ? (uint16_t)(total - visible) : 0;
  if (scrollFromBottom > maxScroll) scrollFromBottom = maxScroll;
  const uint16_t top = (total > visible) ? (uint16_t)(total - visible - scrollFromBottom) : 0;

  for (uint16_t r = 0; r < visible; ++r) {
    const uint16_t idx = (uint16_t)(top + r);
    if (idx >= total) break;
    const uint32_t ms = log.timeMs(idx);
    char line[96];
    snprintf(line, sizeof(line), "%lu:%02lu %s",
             (unsigned long)(ms / 60000UL), (unsigned long)((ms / 1000UL) % 60UL),
             log.text(idx));
    oled.drawUTF8(2, (uint8_t)(14 + r * 7), line);
  }
  oled.sendBuffer();
}

void DisplayCore::sleep() {
  if (!sleeping_) { oled.setPowerSave(1); sleeping_ = true; }
}

void DisplayCore::wake() {
  if (sleeping_) { oled.setPowerSave(0); sleeping_ = false; }
}
