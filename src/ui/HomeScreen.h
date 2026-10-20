#pragma once
//
// HomeScreen — главный экран Astra OS для M5StickC S3 (ландшафт, ~240x135).
//
// Два вида на выбор (настройка Launcher):
//   Carousel — выбранное приложение в центре крупно, соседние мельче и
//     приглушённые; лента плавно доезжает до нового положения;
//   List — вертикальный список с мелкими иконками, как на Flipper.
//
// Приложение — ярлык (имя + символ + цвет + колбэк onOpen); что именно оно
// делает, целиком в onOpen.
//
// Рисуется через ui/Gfx: фигуры и текст со сглаживанием, поэтому холст должен
// быть 16-битным (setColorDepth(16) до createSprite).
//
#include <M5Unified.h>
#include <functional>
#include <string>
#include <vector>

#include "Gfx.h"

namespace hyper {

struct AppTile {
  std::string name;
  std::string glyph;                 // 1-2 символа
  uint16_t    c1 = 0x07FF;           // цвет приложения (RGB565)
  uint16_t    c2 = 0x3D7F;           // второй тон для подсветки плитки
  std::function<void()> onOpen = nullptr;
};

class HomeScreen {
 public:
  void add(const AppTile& t) { tiles_.push_back(t); dirty_ = true; }
  void clear() { tiles_.clear(); sel_ = 0; scroll_ = 0.f; dirty_ = true; }

  // Навигация под 3 кнопки.
  void next() { step(+1); }           // Btn A: следующее приложение
  void prev() { step(-1); }
  void open() { if (inRange() && tiles_[sel_].onOpen) tiles_[sel_].onOpen(); }  // Btn B
  void home() { sel_ = 0; dirty_ = true; }                                      // Btn PWR (коротко)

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

  void drawBackground(gfx::Surface s);
  void drawCarousel(M5Canvas& g, gfx::Surface s);
  void drawList(M5Canvas& g, gfx::Surface s);
  void drawStatusBar(M5Canvas& g, gfx::Surface s);
  void drawBattery(gfx::Surface s, float right, float cy);
  void drawTile(M5Canvas& g, gfx::Surface s, const AppTile& t, float cx, float cy, float scale,
                float fade);
  void drawIndicator(gfx::Surface s, int w, int h);

  std::vector<AppTile> tiles_;
  int         sel_  = 0;
  float       scroll_ = 0.f;      // положение ленты карусели, в «приложениях»
  float       listScroll_ = 0.f;  // номер верхней видимой строки в режиме списка
  uint32_t    lastFrame_ = 0;     // для расчёта шага доводки
  int         batt_ = -1;
  std::string clock_;
  bool        dirty_ = true;
};

}  // namespace hyper
