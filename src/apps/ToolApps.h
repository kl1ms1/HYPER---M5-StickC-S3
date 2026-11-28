#pragma once
//
// Мелкие утилиты, которым не нужен ни эфир, ни список.
//
// TorchApp — фонарик: экран заливается светом на полной яркости.
//   OK — сменить оттенок, боковая — яркость, нижняя или удержание OK — выход
//   (яркость вернётся своя).
// BootPreviewApp — показать заставку, выбранную в настройках, и вернуться.
//
#include "../ui/AppScreen.h"

namespace hyper {

class TorchApp : public AppScreen {
 public:
  void onEnter() override;
  void onReveal() override { dirty_ = true; }
  void onNext() override;    // боковая — следующая яркость
  void onPrev() override { onBack(); }
  void onSelect() override;  // OK — следующий оттенок
  void onBack() override;
  bool render(M5Canvas& g) override;

 private:
  uint8_t tint_ = 0;
  uint8_t level_ = 3;   // 0..3, начинаем с максимума
  bool    dirty_ = true;
};

class BootPreviewApp : public AppScreen {
 public:
  void onEnter() override { played_ = false; }
  bool render(M5Canvas& g) override;

 private:
  bool played_ = false;
};

}  // namespace hyper
