#pragma once
#include <Arduino.h>
#include "Config.h"
#include "Texts.h"
#include "DisplayCore.h"
#include "MenuCore.h"

// Global objects owned by main.cpp.
extern AppState app;
extern MenuCore menu;
extern DisplayCore display;

// Menu item counts (shared with the navigation handlers in main.cpp).
constexpr uint8_t ROOT_COUNT = 8;
constexpr uint8_t SETTINGS_COUNT = 6;
constexpr uint8_t DISPLAY_COUNT = 4;
constexpr uint8_t SYSTEM_COUNT = 7;
constexpr uint8_t POWER_COUNT = 2;
constexpr uint8_t KEEPALIVE_COUNT = 4;
constexpr uint8_t SLEEP_COUNT = 2;

// Screen render functions (called from the loop screen handlers).
void showRoot();
void showTimerMenu();
void showTargetMenu();
void showTargetSlots();
void showSlots();
void showSlotActions();
void showSettings();
void showDisplayMenu();
void showSystemMenu();
void showSetting();
void showSound();
void showSoundToggle();
void showAlertMenu();
void showConfirm();
void showUpdateMenu();
void showPowerMenu();
void showKeepAliveMenu();
void showSleepMenu();
void showLogScreen();

// Число отображаемых слотов памяти (расширяется, когда занят последний).
uint8_t activeSlotCount();
