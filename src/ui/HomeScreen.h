#pragma once
//
// HomeScreen — горизонтальный лаунчер HYPER для M5StickC S3 (ландшафт, ~240x135).
//
// Иконки-squircle «как на айфоне» со стеклянным бликом и мягкой тенью,
// по две на страницу, страницы листаются вправо. Иконка — ярлык (имя + символ
// + цвет + колбэк onOpen); что делает приложение — целиком в onOpen.
//
// Рисуется через ui/Gfx: все фигуры и текст со сглаживанием, поэтому холст
// должен быть 16-битным (setColorDepth(16) до createSprite).
//
#include <M5Unified.h>
#include <functional>
#include <string>
#include <vector>

#include "Gfx.h"

namespace hyper {

struct AppTile {
  std::string name;
  std::string glyph;                 // 1-2 символа / эмодзи
  uint16_t    c1 = 0x07FF;           // градиент иконки (RGB565)
  uint16_t    c2 = 0x3D7F;
  std::function<void()> onOpen = nullptr;
};

class HomeScreen {
 public:
  void add(const AppTile& t) { tiles_.push_back(t); dirty_ = true; }
  void clear() { tiles_.clear(); sel_ = 0; dirty_ = true; }

  // Навигация под 3 кнопки.
  void next() { step(+1); }           // Btn A: перебор иконок (с переходом на след. страницу)
  void prev() { step(-1); }
  void open() { if (inRange() && tiles_[sel_].onOpen) tiles_[sel_].onOpen(); }  // Btn B
  void home() { sel_ = 0; dirty_ = true; }                                      // Btn PWR (коротко)

  int  selected()  const { return sel_; }
  int  page()      const { return sel_ / kPerPage; }
  int  pageCount() const { return tiles_.empty() ? 0 : (int)((tiles_.size()+kPerPage-1)/kPerPage); }

  void setBattery(int pct) { if (pct != batt_) { batt_ = pct; dirty_ = true; } }
  void setClock(const char* hhmm);
  void markDirty() { dirty_ = true; }

  bool render(M5Canvas& g);           // false — без изменений

 private:
  static constexpr int kCols = 2, kRows = 1, kPerPage = kCols * kRows;  // по две на экран
  bool inRange() const { return sel_ >= 0 && sel_ < (int)tiles_.size(); }
  void step(int d) { if (!tiles_.empty()) { sel_ = (sel_ + d + tiles_.size()) % tiles_.size(); dirty_ = true; } }

  void drawWallpaper(gfx::Surface s);
  void drawStatusBar(M5Canvas& g, gfx::Surface s);
  void drawBattery(gfx::Surface s, float right, float cy);
  void drawIcon(M5Canvas& g, gfx::Surface s, const AppTile& t, float cx, float cy, float half,
                float cellW, bool sel);
  void drawPageDots(gfx::Surface s, int w, int h);

  std::vector<AppTile> tiles_;
  int         sel_  = 0;
  int         batt_ = -1;
  std::string clock_;
  bool        dirty_ = true;
};

}  // namespace hyper
