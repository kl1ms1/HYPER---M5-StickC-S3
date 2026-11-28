#pragma once
//
// MenuScreen — список настроек: слева название, справа текущее значение, OK
// меняет его по кругу.
//
// Экран показывает тот набор настроек, который ему дали (setup), поэтому из
// одного класса собрано всё дерево настроек в духе приложения MNTM на Flipper:
// Interface -> Graphics / Main Menu / Desktop / Boot, Sound, Misc.
// Последним идёт «Back»; выйти можно и удержанием OK.
//
#include <M5Unified.h>

#include "../core/Settings.h"
#include "AppScreen.h"
#include "ListView.h"

namespace hyper {

class MenuScreen : public AppScreen {
 public:
  // opts должен жить не меньше экрана (обычно static-таблица).
  void setup(const char* title, const Opt* opts, int count) {
    title_ = title;
    opts_ = opts;
    count_ = count;
  }

  void onEnter() override { list_.reset(); }
  void onReveal() override { list_.markDirty(); }
  void onNext() override { list_.next(); }
  void onPrev() override { list_.prev(); }
  void onSelect() override;   // переключить значение пункта или выйти
  bool changesSettings() const override { return true; }

  void markDirty() { list_.markDirty(); }

  bool render(M5Canvas& g) override;  // false — кадр не изменился

 private:
  const char* title_ = "Settings";
  const Opt*  opts_ = kMenuOrder;
  int         count_ = kOptCount;
  ListView    list_;
};

}  // namespace hyper
