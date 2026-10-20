#pragma once
//
// AppScreen — общий вид экрана приложения.
//
// Главный экран отдаёт управление приложению, и дальше все нажатия приходят
// сюда. Смысл кнопок один и тот же везде: A — вперёд, PWR — назад,
// B — выбрать. Выйти на главный экран приложение просит само, вызвав
// requestExit() — обычно это пункт «Back» в конце списка.
//
#include <M5Unified.h>

namespace hyper {

class AppScreen {
 public:
  virtual ~AppScreen() = default;

  virtual void onEnter() {}   // приложение открыли
  virtual void onNext() {}    // Btn A
  virtual void onPrev() {}    // Btn PWR, короткое
  virtual void onSelect() {}  // Btn B

  // false — кадр не изменился и отправлять его на экран не нужно.
  virtual bool render(M5Canvas& g) = 0;

  bool exitRequested() const { return exit_; }
  void clearExit() { exit_ = false; }

 protected:
  void requestExit() { exit_ = true; }

 private:
  bool exit_ = false;
};

}  // namespace hyper
