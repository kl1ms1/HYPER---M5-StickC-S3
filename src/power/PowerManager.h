#pragma once
//
// PowerManager — энергосбережение для HYPER на M5StickC S3 (ESP32-S3 + M5Unified).
//
// Стратегия (по нарастанию экономии при простое):
//   1) полная яркость, рабочая частота CPU;
//   2) через dimAfterMs   — приглушаем экран;
//   3) через sleepAfterMs — гасим экран (просыпаемся по кнопке);
//   4) deepSleep()        — ручной глубокий сон (минимальное потребление).
// Любой ввод (кнопка) сбрасывает таймер простоя через notifyActivity().
//
#include <M5Unified.h>

namespace hyper {

struct PowerConfig {
  uint8_t  brightFull   = 200;   // рабочая яркость (0..255)
  uint8_t  brightDim    = 40;    // приглушённая яркость
  uint32_t dimAfterMs   = 15000; // до приглушения
  uint32_t sleepAfterMs = 45000; // до гашения + light sleep
  uint32_t cpuActiveMhz = 240;   // частота под нагрузкой
  uint32_t cpuIdleMhz   = 80;    // частота в простое (меньше ток)
};

class PowerManager {
 public:
  void begin(const PowerConfig& cfg = PowerConfig{});

  // Вызывай каждый кадр из loop(). Управляет диммером/сном по таймеру простоя.
  void update();

  // Сбрось таймер простоя (на любое нажатие кнопки / активность).
  void notifyActivity();

  // Рабочая яркость из настроек: к ней экран возвращается после приглушения.
  void setBrightness(uint8_t level);

  // Поменять таймауты на ходу (из настроек). 0 — ступень отключена.
  void setTimeouts(uint32_t dimAfterMs, uint32_t sleepAfterMs);

  // Ручной глубокий сон. wakePin < 0 — проснуться только по кнопке питания (PMIC).
  void deepSleep(int wakePin = -1);

  int  batteryLevel() const { return M5.Power.getBatteryLevel(); } // 0..100, -1 если нет данных
  bool isCharging()   const { return M5.Power.isCharging(); }
  bool isDimmed()     const { return dimmed_; }
  bool isAsleep()     const { return asleep_; }

 private:
  void setCpu(uint32_t mhz);

  PowerConfig cfg_;
  uint32_t lastActivity_ = 0;
  bool     dimmed_ = false;
  bool     asleep_ = false;
  uint32_t curMhz_ = 0;
};

}  // namespace hyper
