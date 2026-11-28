#pragma once
//
// HomeScreen — главный экран Astra OS для M5StickC S3 (ландшафт, ~240x135).
//
// Три вида на выбор (настройка Launcher):
//   Icons — как в Bruce: одна крупная иконка в рамке, название под ней,
//           стрелки по бокам; листается со сдвигом (по умолчанию);
//   List — список строк с маленькими значками, выбранная залита акцентом;
//   Carousel — выбранное приложение в центре, соседние мельче по бокам.
//
// Весь интерфейс рисуется одним цветом из настроек: разноцветные плитки
// читаются как игрушка, а один акцент на чёрном — как терминал.
//
// Приложение — ярлык (имя + метка + колбэк onOpen); что именно оно делает,
// целиком в onOpen.
//
// Рисуется через ui/Gfx: фигуры и текст со сглаживанием, поэтому холст должен
// быть 16-битным (setColorDepth(16) до createSprite).
//
#include <M5Unified.h>
#include <functional>
#include <string>
#include <vector>

#include "Gfx.h"
#include "Icons.h"

namespace hyper {

struct AppTile {
  std::string name;
  Icon icon = Icon::None;            // векторная иконка приложения
  std::function<void()> onOpen = nullptr;
};

class HomeScreen {
 public:
  void add(const AppTile& t) { tiles_.push_back(t); dirty_ = true; }
  void clear() { tiles_.clear(); sel_ = 0; scroll_ = 0.f; dirty_ = true; }

  // Навигация под 3 кнопки.
  void next() { step(+1); }           // следующее приложение
  void prev() { step(-1); }           // предыдущее
  // OK. На рабочем столе (тема Flipper) сначала открывает меню.
  void open();
  // Удержание OK: из меню — обратно на рабочий стол, если он есть в теме.
  void back();
  void home() { sel_ = 0; dirty_ = true; }
  // Сменился вид рабочего стола/меню — main показывает пиксельный переход.
  bool takeTransition() { const bool t = transition_; transition_ = false; return t; }
  void onActivity() { lastActivity_ = lgfx::millis(); }  // для «сна» персонажа

  int selected() const { return sel_; }
  int count()    const { return (int)tiles_.size(); }

  void setBattery(int pct) { if (pct != batt_) { batt_ = pct; dirty_ = true; } }
  void setClock(const char* hhmm);
  void markDirty() { dirty_ = true; }

  // false — кадр не изменился и перерисовывать нечего.
  bool render(M5Canvas& g);

 private:
  bool inRange() const { return sel_ >= 0 && sel_ < (int)tiles_.size(); }
  void step(int d) {
    if (!tiles_.empty()) { sel_ = (sel_ + d + tiles_.size()) % tiles_.size(); dirty_ = true; }
  }
  // Доводят прокрутку до выбранного; true — ещё едет.
  bool advanceScroll();
  bool advanceListScroll();

  void drawIcons(M5Canvas& g, gfx::Surface s, gfx::Rgb accent);
  void drawDesktop(M5Canvas& g, gfx::Surface s, gfx::Rgb accent);
  bool onDesktop() const;
  void drawCarousel(M5Canvas& g, gfx::Surface s, gfx::Rgb accent);
  void drawList(M5Canvas& g, gfx::Surface s, gfx::Rgb accent);
  void drawStatusBar(M5Canvas& g, gfx::Surface s, gfx::Rgb accent);
  void drawBattery(gfx::Surface s, float right, float cy, gfx::Rgb accent);

  std::vector<AppTile> tiles_;
  int         sel_  = 0;
  float       scroll_ = 0.f;      // положение ленты карусели, в «приложениях»
  float       listScroll_ = 0.f;  // номер верхней видимой строки в режиме списка
  uint32_t    lastFrame_ = 0;     // для расчёта шага доводки
  int         batt_ = -1;
  std::string clock_;
  bool        desktop_ = true;     // рабочий стол показан (если он есть в теме)
  bool        transition_ = false;
  uint32_t    lastActivity_ = 0;
  uint32_t    lastAnim_ = 0;
  bool        dirty_ = true;
};

}  // namespace hyper
