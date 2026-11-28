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

#include "apps/BleApps.h"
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

using hyper::Icon;
using hyper::Key;
using hyper::settings;
using hyper::ToolEntry;
namespace input = hyper::input;
namespace gfx = hyper::gfx;

static hyper::HomeScreen   home;
static hyper::MenuScreen   menu;
static hyper::PowerManager power;
static M5Canvas            canvas(&M5.Display);

// Утилиты.
static hyper::WifiScanApp     wifiScan;
static hyper::WifiChannelsApp wifiChannels;
static hyper::BleScanApp      bleScan;
static hyper::BleRemoteApp    bleRemote;
static hyper::BlePresenterApp blePresenter;
static hyper::BleBeaconApp    bleBeacon;
static hyper::ClockApp        clockApp;
static hyper::SysInfoApp      sysApp;
static hyper::TorchApp        torchApp;
static hyper::BootPreviewApp  bootPreview;

static void rebootNow();
static void powerOffNow();

// Подменю категорий.
static hyper::ToolMenu wifiMenu, bleMenu, irMenu, toolsMenu, systemMenu;

static const ToolEntry kWifiTools[] = {
    {"Scan networks", &wifiScan},
    {"Channel usage", &wifiChannels},
};
static const ToolEntry kBleTools[] = {
    {"Scan devices", &bleScan},
    {"Media remote", &bleRemote},
    {"Presenter", &blePresenter},
    {"Beacon", &bleBeacon},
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
    {"Boot preview", &bootPreview},
    {"Settings", &menu},
    {"Reboot", nullptr, "", rebootNow},
    {"Power off", nullptr, "", powerOffNow},
};

// Стопка открытых экранов: [0] — подменю, дальше — то, что открыто поверх.
static constexpr int kMaxDepth = 5;
static hyper::AppScreen* stack[kMaxDepth];
static int depth = 0;

static hyper::AppScreen* currentScreen() { return depth ? stack[depth - 1] : nullptr; }

static void redrawCurrent() {
  if (hyper::AppScreen* cur = currentScreen()) {
    cur->onReveal();
  } else {
    home.markDirty();
  }
}

static void pushScreen(hyper::AppScreen* app) {
  if (!app || depth >= kMaxDepth) return;
  stack[depth++] = app;
  app->clearExit();
  app->takeChild();  // на случай, если остался запрос с прошлого раза
  app->onEnter();
}

static void popScreen() {
  if (depth) --depth;
  redrawCurrent();  // экран снизу снова виден — перерисовать
}

template <size_t N>
static void setupMenu(hyper::ToolMenu& m, const char* title, const ToolEntry (&items)[N]) {
  m.setup(title, items, int(N));
}

static void buildMenus() {
  setupMenu(wifiMenu, "Wi-Fi", kWifiTools);
  setupMenu(bleMenu, "Bluetooth", kBleTools);
  setupMenu(irMenu, "Infrared", kIrTools);
  setupMenu(toolsMenu, "Tools", kToolsTools);
  setupMenu(systemMenu, "System", kSystemTools);
}

static void buildLauncher() {
  // name, icon, onOpen
  home.add({"Wi-Fi",     Icon::Wifi,      []{ pushScreen(&wifiMenu); }});
  home.add({"Bluetooth", Icon::Bluetooth, []{ pushScreen(&bleMenu); }});
  home.add({"Infrared",  Icon::Infrared,  []{ pushScreen(&irMenu); }});
  home.add({"Tools",     Icon::Tools,     []{ pushScreen(&toolsMenu); }});
  home.add({"System",    Icon::System,    []{ pushScreen(&systemMenu); }});
  home.add({"Settings",  Icon::Settings,  []{ pushScreen(&menu); }});
}

// Настройки, которые нужно применить к железу после изменения.
static void applySettings() {
  M5.Display.setRotation(settings.rotation());
  power.setBrightness(settings.brightness());
  power.setTimeouts(settings.dimAfterMs(), settings.sleepAfterMs());
}

static char clockBuf[6];
static void refreshStatus() {
  auto t = M5.Rtc.getTime();
  snprintf(clockBuf, sizeof(clockBuf), "%02d:%02d", t.hours, t.minutes);
  home.setClock(clockBuf);
  home.setBattery(power.batteryLevel());
}

// ---------------------------------------------------------------------------
// Системные окна: выключение и перезагрузка
// ---------------------------------------------------------------------------

// Окошко поверх текущего экрана: заголовок, подпись и полоска прогресса.
static void drawDialog(const char* title, const char* text, float progress) {
  gfx::Surface s = gfx::surfaceOf(canvas);
  if (!s) return;
  const gfx::Rgb accent = settings.accent();
  const float cx = s.w * 0.5f, cy = s.h * 0.5f;
  const float x0 = cx - 92.f, x1 = cx + 92.f, y0 = cy - 34.f, y1 = cy + 34.f;
  gfx::fillRoundRect(s, x0, y0, x1, y1, 6.f, gfx::kBlack, 1.f);
  gfx::strokeRoundRect(s, x0, y0, x1, y1, 6.f, 2.f, accent, 1.f);
  hyper::icons::draw(s, Icon::Power, x0 + 22.f, cy - 10.f, 24.f, accent);
  gfx::textAA(canvas, title, x0 + 40.f, cy - 13.f, gfx::kUiBoldFont, 0.66f, gfx::kInk,
              gfx::Align::Left);
  gfx::textAA(canvas, text, x0 + 40.f, cy + 6.f, gfx::kUiFont, 0.48f, gfx::kInkDim,
              gfx::Align::Left);
  if (progress >= 0.f) {
    gfx::strokeRoundRect(s, x0 + 12.f, cy + 18.f, x1 - 12.f, cy + 25.f, 3.f, 1.f, gfx::kInkDim,
                         0.8f);
    const float p = gfx::clamp01(progress);
    if (p > 0.02f)
      gfx::fillRoundRect(s, x0 + 14.f, cy + 20.f, x0 + 14.f + (x1 - x0 - 28.f) * p, cy + 23.f,
                         1.5f, accent, 1.f);
  }
  canvas.pushSprite(0, 0);
}

static void powerOffNow() {
  drawDialog("Power off", "bye!", -1.f);
  lgfx::delay(600);
  M5.Display.setBrightness(0);
  M5.Power.powerOff();
}

static void rebootNow() {
  drawDialog("Reboot", "see you in a second", -1.f);
  lgfx::delay(500);
#if defined(ARDUINO)
  ESP.restart();
#else
  redrawCurrent();  // в эмуляторе перезагружать нечего
#endif
}

// Удержание нижней кнопки: сначала появляется окно, полоска заполняется, и
// когда дошла до конца — выключение. Отпустил раньше — окно закрылось.
static constexpr uint32_t kPowerHoldShow = 700;   // мс до появления окна
static constexpr uint32_t kPowerHoldFull = 2300;  // мс от появления до выключения

static bool handlePowerHold() {
  static bool shown = false;
  const uint32_t held = input::heldMs(Key::Prev);
  if (held >= kPowerHoldShow) {
    const float p = float(held - kPowerHoldShow) / float(kPowerHoldFull);
    if (p >= 1.f) powerOffNow();
    drawDialog("Power off", "keep holding PWR", p);
    shown = true;
    return true;
  }
  if (shown) {
    shown = false;
    input::flush();
    redrawCurrent();
  }
  return false;
}

// ---------------------------------------------------------------------------

void setup() {
  auto cfg = M5.config();
  M5.begin(cfg);
  input::begin();   // сразу: снять с нижней кнопки аппаратную перезагрузку

  settings.begin();
  M5.Display.setRotation(settings.rotation());       // ландшафт (боком) 240x135
  M5.Display.setBrightness(settings.brightness());

  // До создания canvas лаунчера: анимации на время нужна своя память (~65 КБ).
  hyper::BootAnimation::play(M5.Display, settings.bootSpeed(), settings.bootStyle());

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

  // Экран погас — первое нажатие только будит его и больше ничего не делает.
  if (power.isAsleep()) {
    if (input::anyPressed()) {
      power.notifyActivity();
      input::flush();
      redrawCurrent();
    }
    power.update();
    lgfx::delay(16);
    return;
  }

  // Bruce-раскладка (см. core/Input): OK — передняя, вниз — боковая (держишь —
  // листает сама), вверх — нижняя. Удержание OK — назад.
  const bool next = input::clicked(Key::Next) || input::repeated(Key::Next);
  const bool prev = input::clicked(Key::Prev);
  const bool select = input::clicked(Key::Select);
  const bool back = input::longPressed(Key::Select);
  if (next || prev || select || back || input::isDown(Key::Prev)) power.notifyActivity();

  hyper::AppScreen* cur = currentScreen();
  if (!cur) {
    if (next) home.next();
    if (prev) home.prev();
    if (select) home.open();   // плитка открывает подменю
  } else {
    if (next) cur->onNext();
    if (prev) cur->onPrev();
    if (select) {
      cur->onSelect();
      if (cur == &menu) applySettings();  // яркость и поворот — сразу
    }
    if (back) cur->onBack();
    if (hyper::AppScreen* child = cur->takeChild()) pushScreen(child);
    if (cur->exitRequested()) {
      cur->clearExit();
      // Закрывается экран из середины стопки (подменю ушло вместе с утилитой)
      // — снимаем всё, что над ним.
      while (depth && stack[depth - 1] != cur) --depth;
      popScreen();
    }
  }

  power.update();

  static uint32_t lastStatus = 0;
  if (lgfx::millis() - lastStatus > 5000) { refreshStatus(); lastStatus = lgfx::millis(); }

  if (handlePowerHold()) {
    lgfx::delay(16);
    return;
  }

  hyper::AppScreen* draw = currentScreen();
  const bool drawn = draw ? draw->render(canvas) : home.render(canvas);
  // Экран мог закрыться прямо во время отрисовки (предпросмотр заставки).
  if (draw && draw->exitRequested() && draw == currentScreen()) {
    draw->clearExit();
    popScreen();
  }
  if (drawn) canvas.pushSprite(0, 0);
  lgfx::delay(16);  // ~60 fps cap; экономит ток
}
