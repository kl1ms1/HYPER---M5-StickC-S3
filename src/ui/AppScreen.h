#pragma once
//
// AppScreen — общий вид экрана приложения.
//
// Главный экран отдаёт управление приложению, и дальше все нажатия приходят
// сюда. Смысл кнопок один и тот же везде (см. core/Input): боковая — вниз,
// нижняя — вверх, передняя — OK, удержание передней — назад. Выйти приложение
// просит само, вызвав requestExit() — по удержанию OK или по пункту «Back» в
// конце списка. Экран может открыть поверх себя другой экран через
// openChild(): так категория открывает утилиту.
//
#include <M5Unified.h>

namespace hyper {

class AppScreen {
 public:
  virtual ~AppScreen() = default;

  virtual void onEnter() {}   // приложение открыли
  // Кадр надо нарисовать заново: закрылось то, что было открыто поверх, или
  // экран был перекрыт системным окном.
  virtual void onReveal() {}
  virtual void onNext() {}    // боковая кнопка: вниз / следующий
  virtual void onPrev() {}    // нижняя кнопка: вверх / предыдущий
  virtual void onSelect() {}  // передняя кнопка: OK
  virtual void onBack() { requestExit(); }  // удержание OK: назад

  // true — экран меняет настройки, и после OK их надо применить к железу.
  virtual bool changesSettings() const { return false; }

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
