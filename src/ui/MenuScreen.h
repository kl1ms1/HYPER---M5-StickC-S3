#pragma once
//
// MenuScreen — вертикальный список настроек в духе Bruce: чёрный фон, выбранная
// строка подсвечена цветом темы, список плавно доезжает при переходе.
//
// Пункты берутся из таблицы настроек (core/Settings), поэтому экран не знает про
// конкретные настройки: добавил строку в таблицу — пункт появился сам.
// Последним идёт «Back» — выход на главный экран, потому что третья кнопка
// занята перемещением назад по списку.
//
#include <M5Unified.h>

#include "../core/Settings.h"
#include "AppScreen.h"
#include "Gfx.h"

namespace hyper {

class MenuScreen : public AppScreen {
 public:
  void onEnter() override { sel_ = 0; scroll_ = 0.f; dirty_ = true; }
  void onNext() override { step(+1); }
  void onPrev() override { step(-1); }
  void onSelect() override;   // переключить значение пункта или выйти

  void markDirty() { dirty_ = true; }

  bool render(M5Canvas& g) override;  // false — кадр не изменился

 private:
  static constexpr int kRows = kOptCount + 1;  // настройки плюс «Back»
  bool isBack(int i) const { return i >= kOptCount; }
  void step(int d) { sel_ = (sel_ + d + kRows) % kRows; dirty_ = true; }
  bool advanceScroll();

  int      sel_ = 0;
  float    scroll_ = 0.f;   // какой пункт сейчас в центре списка
  uint32_t lastFrame_ = 0;
  bool     dirty_ = true;
};

}  // namespace hyper
