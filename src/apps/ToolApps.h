#pragma once
//
// Мелкие утилиты, которым не нужен ни эфир, ни список.
//
// TorchApp — фонарик: экран заливается светом на полной яркости.
//   B — сменить оттенок, A — яркость, PWR — выход (яркость вернётся своя).
//
#include "../ui/AppScreen.h"

namespace hyper {

class TorchApp : public AppScreen {
 public:
  void onEnter() override;
  void onNext() override;    // A — следующая яркость
  void onPrev() override;    // PWR — выход
  void onSelect() override;  // B — следующий оттенок
  bool render(M5Canvas& g) override;

 private:
  uint8_t tint_ = 0;
  uint8_t level_ = 3;   // 0..3, начинаем с максимума
  bool    dirty_ = true;
};

}  // namespace hyper
