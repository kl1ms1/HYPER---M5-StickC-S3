// HYPER / Astra OS — точка входа. Связывает boot-анимацию, лаунчер, питание и ввод.
//
// Это каркас: плитки ниже — нейтральные категории с легальными примерами
// (пассивные сканеры, ИК-пульт). Логику модулей подключай в onOpen.
#include <M5Unified.h>

#ifndef HYPER_ROTATION
#define HYPER_ROTATION 3  // ландшафт; поворот задаётся в platformio.ini
#endif

#include "core/Input.h"
#include "ui/BootAnimation.h"
#include "ui/HomeScreen.h"
#include "power/PowerManager.h"

using hyper::Key;
namespace input = hyper::input;

static hyper::HomeScreen   home;
static hyper::PowerManager power;
static M5Canvas            canvas(&M5.Display);

static void buildLauncher() {
  // name, glyph, c1, c2 (RGB565), onOpen
  home.add({"Wi-Fi",     "W", 0x07FF, 0x2D1F, []{ /* TODO: пассивный скан сетей */ }});
  home.add({"Bluetooth", "B", 0x6D1F, 0x9B7F, []{ /* TODO: BLE-скан устройств   */ }});
  home.add({"Infrared",  "IR",0xFCC0, 0xFB2C, []{ /* TODO: запись/отправка своих пультов */ }});
  home.add({"Files",     "SD",0x27F5, 0x2D1F, []{ /* TODO: просмотр SD-карты */ }});
  home.add({"Clock",     "T", 0x8E7F, 0x6C7F, []{ /* TODO: часы/таймер */ }});
  home.add({"Settings",  "S", 0xCE59, 0x8410, []{ /* TODO: яркость/питание/тема */ }});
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
  M5.Display.setRotation(HYPER_ROTATION);            // ландшафт (боком) 240x135
  M5.Display.setBrightness(200);

  // До создания canvas лаунчера: анимации на время нужна своя память (~130 КБ).
  hyper::BootAnimation::play(M5.Display);

  canvas.setColorDepth(16);  // ui/Gfx рисует прямо в буфер холста
  canvas.createSprite(M5.Display.width(), M5.Display.height());
  power.begin();
  buildLauncher();
  refreshStatus();
}

void loop() {
  input::update();

  // Управление под 3 кнопки StickC S3.
  if (input::clicked(Key::Next))   { home.next(); power.notifyActivity(); }  // A: перебор иконок
  if (input::clicked(Key::Select)) { home.open(); power.notifyActivity(); }  // B: выбрать / войти

  // PWR: короткое — назад/домой; удержание ~2 c — выключение.
  if (input::clicked(Key::Back))        { home.home(); power.notifyActivity(); }
  if (input::heldFor(Key::Back, 2000))  { M5.Power.powerOff(); }

  power.update();

  static uint32_t lastStatus = 0;
  if (lgfx::millis() - lastStatus > 5000) { refreshStatus(); lastStatus = lgfx::millis(); }

  if (home.render(canvas)) canvas.pushSprite(0, 0);
  lgfx::delay(16);  // ~60 fps cap; экономит ток
}
