#pragma once
//
// MenuScreen — список настроек в духе Bruce: чёрный фон, выбранная строка
// подсвечена цветом темы, справа текущее значение, OK меняет его по кругу.
//
// Пункты берутся из таблицы настроек (core/Settings), поэтому экран не знает про
// конкретные настройки: добавил строку в таблицу — пункт появился сам.
// Последним идёт «Back»; выйти можно и удержанием OK.
//
#include <M5Unified.h>

#include "../core/Settings.h"
#include "AppScreen.h"
#include "ListView.h"

namespace hyper {

class MenuScreen : public AppScreen {
 public:
  void onEnter() override { list_.reset(); }
  void onReveal() override { list_.markDirty(); }
  void onNext() override { list_.next(); }
  void onPrev() override { list_.prev(); }
  void onSelect() override;   // переключить значение пункта или выйти

  void markDirty() { list_.markDirty(); }

  bool render(M5Canvas& g) override;  // false — кадр не изменился

 private:
  static constexpr int kRows = kOptCount + 1;  // настройки плюс «Back»
  ListView list_;
};

}  // namespace hyper
