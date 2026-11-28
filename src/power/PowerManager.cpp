#include "PowerManager.h"

#include <algorithm>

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

void PowerManager::setBrightness(uint8_t level) {
  cfg_.brightFull = level;
  cfg_.brightDim = std::min<uint8_t>(cfg_.brightDim, level);
  if (!dimmed_ && !asleep_) M5.Display.setBrightness(level);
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

  // Этап 3: гасим экран. Будит его main по первому нажатию (и это нажатие
  // больше ничего не делает). В light sleep не уходим: он рвёт связь BLE-пульта
  // и USB, а с погашенным экраном и CPU на 80 МГц ток и так маленький.
  if (cfg_.sleepAfterMs && !asleep_ && idle >= cfg_.sleepAfterMs) {
    M5.Display.setBrightness(0);
    M5.Display.sleep();
    setCpu(cfg_.cpuIdleMhz);
    asleep_ = true;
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
