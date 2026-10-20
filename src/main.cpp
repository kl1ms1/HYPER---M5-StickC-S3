// HYPER / Astra OS — точка входа. Связывает boot-анимацию, экраны, питание и ввод.
//
// Экраны вложены стопкой: главный экран -> подменю категории -> утилита.
// Плитка открывает не сразу инструмент, а список утилит этой категории, так
// что под одной плиткой живёт сколько угодно инструментов.
//
// Добавить утилиту: написать экран (наследник AppScreen), объявить его здесь и
// вписать строку в таблицу нужной категории.
#include <M5Unified.h>

#ifndef HYPER_ROTATION
#define HYPER_ROTATION 1  // ландшафт; поворот задаётся в platformio.ini
#endif

#include "apps/InfoApps.h"
#include "apps/ScanApps.h"
#include "apps/ToolApps.h"
#include "core/Input.h"
#include "core/Settings.h"
#include "power/PowerManager.h"
#include "ui/AppScreen.h"
#include "ui/BootAnimation.h"
#include "ui/HomeScreen.h"
#include "ui/MenuScreen.h"
#include "ui/ToolMenu.h"

using hyper::Key;
using hyper::settings;
using hyper::ToolEntry;
namespace input = hyper::input;

static hyper::HomeScreen   home;
static hyper::MenuScreen   menu;
static hyper::PowerManager power;
static M5Canvas            canvas(&M5.Display);

// Утилиты.
static hyper::WifiScanApp     wifiScan;
static hyper::WifiChannelsApp wifiChannels;
static hyper::BleScanApp      bleScan;
static hyper::ClockApp        clockApp;
static hyper::SysInfoApp      sysApp;
static hyper::TorchApp        torchApp;

// Подменю категорий.
static hyper::ToolMenu wifiMenu, bleMenu, irMenu, toolsMenu, systemMenu;

static const ToolEntry kWifiTools[] = {
    {"Scan networks", &wifiScan},
    {"Channel usage", &wifiChannels},
};
static const ToolEntry kBleTools[] = {
    {"Scan devices", &bleScan},
};
static const ToolEntry kIrTools[] = {
    // Только свои пульты: записать кнопку с родного пульта и повторить её.
    {"Send remote", nullptr, "soon"},
    {"Learn remote", nullptr, "soon"},
};
static const ToolEntry kToolsTools[] = {
    {"Torch", &torchApp},
    {"Clock", &clockApp},
};
static const ToolEntry kSystemTools[] = {
    {"Device info", &sysApp},
    {"Settings", &menu},
};

// Стопка открытых экранов: [0] — подменю, [1] — утилита внутри него.
static constexpr int kMaxDepth = 4;
static hyper::AppScreen* stack[kMaxDepth];
static int depth = 0;

static hyper::AppScreen* currentScreen() { return depth ? stack[depth - 1] : nullptr; }

static void pushScreen(hyper::AppScreen* app) {
  if (!app || depth >= kMaxDepth) return;
  stack[depth++] = app;
  app->clearExit();
  app->takeChild();  // на случай, если остался запрос с прошлого раза
  app->onEnter();
}

static void popScreen() {
  if (depth) --depth;
  if (depth) {
    stack[depth - 1]->onReveal();  // экран снизу снова виден — перерисовать
  } else {
    home.markDirty();
  }
}

static void buildMenus() {
  wifiMenu.setup("Wi-Fi", kWifiTools, sizeof(kWifiTools) / sizeof(*kWifiTools));
  bleMenu.setup("Bluetooth", kBleTools, sizeof(kBleTools) / sizeof(*kBleTools));
  irMenu.setup("Infrared", kIrTools, sizeof(kIrTools) / sizeof(*kIrTools));
  toolsMenu.setup("Tools", kToolsTools, sizeof(kToolsTools) / sizeof(*kToolsTools));
  systemMenu.setup("System", kSystemTools, sizeof(kSystemTools) / sizeof(*kSystemTools));
}

static void buildLauncher() {
  // name, glyph, c1, c2 (RGB565), onOpen
  home.add({"Wi-Fi",     "W", 0x07FF, 0x2D1F, []{ pushScreen(&wifiMenu); }});
  home.add({"Bluetooth", "B", 0x6D1F, 0x9B7F, []{ pushScreen(&bleMenu); }});
  home.add({"Infrared",  "IR",0xFCC0, 0xFB2C, []{ pushScreen(&irMenu); }});
  home.add({"Tools",     "U", 0x27F5, 0x2D1F, []{ pushScreen(&toolsMenu); }});
  home.add({"System",    "i", 0x8E7F, 0x6C7F, []{ pushScreen(&systemMenu); }});
  home.add({"Settings",  "S", 0xCE59, 0x8410, []{ pushScreen(&menu); }});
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
  buildMenus();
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

  hyper::AppScreen* cur = currentScreen();
  if (!cur) {
    if (fwd) home.next();
    if (back) home.prev();
    if (select) home.open();   // плитка открывает подменю
  } else {
    if (fwd) cur->onNext();
    if (back) cur->onPrev();
    if (select) {
      cur->onSelect();
      if (cur == &menu) applySettings();  // яркость и поворот — сразу
    }
    if (hyper::AppScreen* child = cur->takeChild()) pushScreen(child);
    if (cur->exitRequested()) {
      cur->clearExit();
      popScreen();
    }
  }

  // Удержание PWR ~2 c — выключение.
  if (input::heldFor(Key::Back, 2000)) M5.Power.powerOff();

  power.update();

  static uint32_t lastStatus = 0;
  if (lgfx::millis() - lastStatus > 5000) { refreshStatus(); lastStatus = lgfx::millis(); }

  hyper::AppScreen* draw = currentScreen();
  const bool drawn = draw ? draw->render(canvas) : home.render(canvas);
  if (drawn) canvas.pushSprite(0, 0);
  lgfx::delay(16);  // ~60 fps cap; экономит ток
}
