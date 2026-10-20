// HYPER / Astra OS — точка входа. Связывает boot-анимацию, экраны, питание и ввод.
//
// Приложения — отдельные экраны (ui/AppScreen). Главный экран отдаёт им
// управление, они просят выход сами. Добавить приложение: создать экран,
// объявить его здесь и добавить плитку в buildLauncher().
#include <M5Unified.h>

#ifndef HYPER_ROTATION
#define HYPER_ROTATION 1  // ландшафт; поворот задаётся в platformio.ini
#endif

#include "apps/InfoApps.h"
#include "apps/ScanApps.h"
#include "core/Input.h"
#include "core/Settings.h"
#include "power/PowerManager.h"
#include "ui/AppScreen.h"
#include "ui/BootAnimation.h"
#include "ui/HomeScreen.h"
#include "ui/MenuScreen.h"

using hyper::Key;
using hyper::settings;
namespace input = hyper::input;

static hyper::HomeScreen   home;
static hyper::MenuScreen   menu;
static hyper::WifiScanApp  wifiApp;
static hyper::BleScanApp   bleApp;
static hyper::ClockApp     clockApp;
static hyper::SysInfoApp   sysApp;
static hyper::PowerManager power;
static M5Canvas            canvas(&M5.Display);

// nullptr — показан главный экран.
static hyper::AppScreen* current = nullptr;

static void openApp(hyper::AppScreen* app) {
  current = app;
  app->clearExit();
  app->onEnter();
}

static void buildLauncher() {
  // name, glyph, c1, c2 (RGB565), onOpen
  home.add({"Wi-Fi",     "W", 0x07FF, 0x2D1F, []{ openApp(&wifiApp); }});
  home.add({"Bluetooth", "B", 0x6D1F, 0x9B7F, []{ openApp(&bleApp); }});
  home.add({"Infrared",  "IR",0xFCC0, 0xFB2C, []{ /* TODO: свои ИК-пульты */ }});
  home.add({"System",    "i", 0x27F5, 0x2D1F, []{ openApp(&sysApp); }});
  home.add({"Clock",     "T", 0x8E7F, 0x6C7F, []{ openApp(&clockApp); }});
  home.add({"Settings",  "S", 0xCE59, 0x8410, []{ openApp(&menu); }});
}

// Настройки, которые нужно применить к железу после изменения.
static void applySettings() {
  M5.Display.setRotation(settings.rotation());
  M5.Display.setBrightness(settings.brightness());
  power.setTimeouts(settings.dimAfterMs(), settings.sleepAfterMs());
}

static char clockBuf[6];
static void refreshStatus() {
  auto t = M5.Rtc.getTime();
  snprintf(clockBuf, sizeof(clockBuf), "%02d:%02d", t.hours, t.minutes);
  home.setClock(clockBuf);
  home.setBattery(power.batteryLevel());
}

void setup() {
  auto cfg = M5.config();
  M5.begin(cfg);

  settings.begin();
  M5.Display.setRotation(settings.rotation());       // ландшафт (боком) 240x135
  M5.Display.setBrightness(settings.brightness());

  // До создания canvas лаунчера: анимации на время нужна своя память (~130 КБ).
  hyper::BootAnimation::play(M5.Display, settings.bootSpeed());

  canvas.setColorDepth(16);  // ui/Gfx рисует прямо в буфер холста
  canvas.createSprite(M5.Display.width(), M5.Display.height());
  power.begin();
  applySettings();
  buildLauncher();
  refreshStatus();
}

void loop() {
  input::update();

  // Управление под 3 кнопки StickC S3: A — вперёд, PWR — назад, B — выбрать.
  // Короткое нажатие PWR листает назад, а не возвращает в начало списка.
  const bool fwd = input::clicked(Key::Next);
  const bool back = input::clicked(Key::Back);
  const bool select = input::clicked(Key::Select);
  if (fwd || back || select) power.notifyActivity();

  if (!current) {
    if (fwd) home.next();
    if (back) home.prev();
    if (select) home.open();   // может открыть приложение и поменять current
  } else {
    if (fwd) current->onNext();
    if (back) current->onPrev();
    if (select) {
      current->onSelect();
      if (current == &menu) applySettings();  // яркость и поворот — сразу
    }
    if (current->exitRequested()) {
      current->clearExit();
      current = nullptr;
      home.markDirty();
    }
  }

  // Удержание PWR ~2 c — выключение.
  if (input::heldFor(Key::Back, 2000)) M5.Power.powerOff();

  power.update();

  static uint32_t lastStatus = 0;
  if (lgfx::millis() - lastStatus > 5000) { refreshStatus(); lastStatus = lgfx::millis(); }

  const bool drawn = current ? current->render(canvas) : home.render(canvas);
  if (drawn) canvas.pushSprite(0, 0);
  lgfx::delay(16);  // ~60 fps cap; экономит ток
}
