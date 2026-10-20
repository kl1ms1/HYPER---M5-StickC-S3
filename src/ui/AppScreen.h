#pragma once
//
// AppScreen — общий вид экрана приложения.
//
// Главный экран отдаёт управление приложению, и дальше все нажатия приходят
// сюда. Смысл кнопок один и тот же везде: A — вперёд, PWR — назад,
// B — выбрать. Выйти на главный экран приложение просит само, вызвав
// requestExit() — обычно это пункт «Back» в конце списка. Экран может открыть
// поверх себя другой экран через openChild(): так категория открывает утилиту.
//
#include <M5Unified.h>

namespace hyper {

class AppScreen {
 public:
  virtual ~AppScreen() = default;

  virtual void onEnter() {}   // приложение открыли
  virtual void onReveal() {}  // закрылось то, что было открыто поверх
  virtual void onNext() {}    // Btn A
  virtual void onPrev() {}    // Btn PWR, короткое
  virtual void onSelect() {}  // Btn B

  // false — кадр не изменился и отправлять его на экран не нужно.
  virtual bool render(M5Canvas& g) = 0;

  bool exitRequested() const { return exit_; }
  void clearExit() { exit_ = false; }

  // Экран, который этот экран просит открыть поверх себя (подменю открывает
  // утилиту). Забирается один раз: дальше им занимается main.
  AppScreen* takeChild() {
    AppScreen* c = child_;
    child_ = nullptr;
    return c;
  }

 protected:
  void requestExit() { exit_ = true; }
  void openChild(AppScreen* c) { child_ = c; }

 private:
  bool exit_ = false;
  AppScreen* child_ = nullptr;
};

}  // namespace hyper
