// HYPER — точка входа. Связывает лаунчер, питание и ввод.
//
// Это каркас: плитки ниже — нейтральные категории с легальными примерами
// (пассивные сканеры, ИК-пульт). Логику модулей подключай в onOpen.
#include <M5Unified.h>
#include "ui/HomeScreen.h"
#include "power/PowerManager.h"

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
  M5.Display.setRotation(1);                         // ландшафт (боком) 240x135
  canvas.createSprite(M5.Display.width(), M5.Display.height());

  power.begin();
  buildLauncher();
  refreshStatus();
}

void loop() {
  M5.update();

  // Управление под 3 кнопки StickC S3.
  if (M5.BtnA.wasClicked())   { home.next(); power.notifyActivity(); }  // A: перебор иконок
  if (M5.BtnB.wasClicked())   { home.open(); power.notifyActivity(); }  // B: выбрать / войти

  // PWR: короткое — назад/домой; удержание ~2 c — выключение.
  if (M5.BtnPWR.wasClicked())        { home.home(); power.notifyActivity(); }
  if (M5.BtnPWR.pressedFor(2000))    { M5.Power.powerOff(); }

  power.update();

  static uint32_t lastStatus = 0;
  if (millis() - lastStatus > 5000) { refreshStatus(); lastStatus = millis(); }

  if (home.render(canvas)) canvas.pushSprite(0, 0);
  delay(16);  // ~60 fps cap; экономит ток
}
