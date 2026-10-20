#include "PowerManager.h"

#if defined(ARDUINO)
#include <esp32-hal-cpu.h>   // setCpuFrequencyMhz
#include <esp_sleep.h>
#endif

namespace hyper {

void PowerManager::begin(const PowerConfig& cfg) {
  cfg_ = cfg;
  M5.Display.setBrightness(cfg_.brightFull);
  setCpu(cfg_.cpuActiveMhz);
  lastActivity_ = lgfx::millis();
  dimmed_ = asleep_ = false;
}

void PowerManager::setCpu(uint32_t mhz) {
  if (mhz == curMhz_) return;
#if defined(ARDUINO)
  setCpuFrequencyMhz(mhz);   // снижает ток ядра в простое
#endif
  curMhz_ = mhz;
}

void PowerManager::setTimeouts(uint32_t dimAfterMs, uint32_t sleepAfterMs) {
  cfg_.dimAfterMs = dimAfterMs;
  cfg_.sleepAfterMs = sleepAfterMs;
  notifyActivity();  // начинаем отсчёт заново по новым правилам
}

void PowerManager::notifyActivity() {
  lastActivity_ = lgfx::millis();
  if (dimmed_ || asleep_) {
    M5.Display.wakeup();
    M5.Display.setBrightness(cfg_.brightFull);
    setCpu(cfg_.cpuActiveMhz);
    dimmed_ = asleep_ = false;
  }
}

void PowerManager::update() {
  const uint32_t idle = lgfx::millis() - lastActivity_;

  // Этап 2: приглушение экрана + сброс частоты.
  if (cfg_.dimAfterMs && !dimmed_ && !asleep_ && idle >= cfg_.dimAfterMs) {
    M5.Display.setBrightness(cfg_.brightDim);
    setCpu(cfg_.cpuIdleMhz);
    dimmed_ = true;
  }

  // Этап 3: гасим экран и уходим в light sleep до нажатия кнопки.
  if (cfg_.sleepAfterMs && !asleep_ && idle >= cfg_.sleepAfterMs) {
    M5.Display.setBrightness(0);
    M5.Display.sleep();
    asleep_ = true;

#if defined(ARDUINO)
    // Разбудить по любой из кнопок StickC. Таймер на 1 c как страховка,
    // чтобы цикл периодически оживал и мог, например, дослать уведомление.
    esp_sleep_enable_timer_wakeup(1000000ULL);
    // (кнопки пробуждают через свои GPIO — настраивается под конкретный борд)
    esp_light_sleep_start();

    // Проснулись: ждём реальное нажатие, иначе снова задремлем на след. апдейте.
    M5.update();
    if (M5.BtnA.isPressed() || M5.BtnB.isPressed()) notifyActivity();
#endif  // в эмуляторе просто гасим экран; любой клик в loop() разбудит
  }
}

void PowerManager::deepSleep(int wakePin) {
  M5.Display.setBrightness(0);
  M5.Display.sleep();
#if defined(ARDUINO)
  if (wakePin >= 0) {
    esp_sleep_enable_ext0_wakeup((gpio_num_t)wakePin, 0);
  }
#else
  (void)wakePin;
#endif
  M5.Power.deepSleep();   // максимальная экономия; выход = ресет
}

}  // namespace hyper
