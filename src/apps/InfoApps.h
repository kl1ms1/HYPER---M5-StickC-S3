#pragma once
//
// Часы с секундомером и экран состояния системы.
//
// ClockApp — отдельный экран, а не список, поэтому кнопки значат своё:
//   OK — пуск/стоп секундомера, боковая — сброс, нижняя или удержание OK — выход.
// SysInfoApp — обычный список со строкой «Back» в конце.
//
#include "../ui/AppScreen.h"
#include "../ui/ListView.h"

namespace hyper {

class ClockApp : public AppScreen {
 public:
  void onEnter() override;
  void onReveal() override { dirty_ = true; }
  void onNext() override;                      // боковая — сброс секундомера
  void onPrev() override { requestExit(); }    // нижняя — выход
  void onSelect() override;                    // OK — пуск/стоп
  bool render(M5Canvas& g) override;

 private:
  uint32_t elapsed() const;            // мс на секундомере

  bool     running_ = false;
  uint32_t startedAt_ = 0;             // когда запустили
  uint32_t accumulated_ = 0;           // накоплено до последней паузы
  int      lastSecond_ = -1;           // чтобы не перерисовывать кадр зря
  uint32_t lastShown_ = 0;
  bool     dirty_ = true;
};

class SysInfoApp : public AppScreen {
 public:
  void onEnter() override;
  void onReveal() override { list_.markDirty(); }
  void onNext() override { list_.next(); }
  void onPrev() override { list_.prev(); }
  void onSelect() override;
  bool render(M5Canvas& g) override;

 private:
  void refresh();

  static constexpr int kRows = 7;  // шесть значений плюс «Back»
  ListView list_;
  char     values_[kRows][12] = {};
  uint32_t lastRefresh_ = 0;
};

}  // namespace hyper
