#pragma once
//
// HomeScreen — страничный лаунчер HYPER (по 2 приложения на экран).
//
// Листается страницами «как на складном»: на каждой странице две карточки-плитки
// в liquid-glass стиле (аппроксимация: градиент + полупрозрачная панель + блик).
// Плитка — это просто ярлык (имя + иконка + цвет + колбэк onOpen). Что делает
// приложение — целиком в твоём onOpen; лаунчер только рисует и выбирает.
//
#include <M5Unified.h>
#include <functional>
#include <vector>

namespace hyper {

struct AppTile {
  std::string name;
  std::string glyph;                 // короткая подпись-иконка (1-2 символа) или эмодзи
  uint16_t    c1 = 0x07FF;           // градиент иконки: начало (RGB565)
  uint16_t    c2 = 0x3D7F;           // градиент иконки: конец
  std::function<void()> onOpen = nullptr;
};

class HomeScreen {
 public:
  void add(const AppTile& t) { tiles_.push_back(t); dirty_ = true; }
  void clear() { tiles_.clear(); sel_ = 0; dirty_ = true; }

  // Навигация (вешай на кнопки).
  void next() { step(+1); }
  void prev() { step(-1); }
  void open() { if (inRange() && tiles_[sel_].onOpen) tiles_[sel_].onOpen(); }

  int  selected() const { return sel_; }
  int  page()     const { return sel_ / kPerPage; }
  int  pageCount()const { return tiles_.empty() ? 0 : (int)((tiles_.size()+kPerPage-1)/kPerPage); }

  void setBattery(int pct)  { batt_ = pct;  dirty_ = true; }
  void setClock(const char* hhmm) { clock_ = hhmm ? hhmm : ""; dirty_ = true; }
  void markDirty() { dirty_ = true; }

  // Рендер в sprite (во весь экран). false — без изменений, можно не пушить.
  bool render(M5Canvas& g);

 private:
  static constexpr int kPerPage = 2;
  bool inRange() const { return sel_ >= 0 && sel_ < (int)tiles_.size(); }
  void step(int d) { if (!tiles_.empty()) { sel_ = (sel_ + d + tiles_.size()) % tiles_.size(); dirty_ = true; } }
  void drawStatusBar(M5Canvas& g, int w);
  void drawTile(M5Canvas& g, const AppTile& t, int x, int y, int w, int h, bool sel);

  std::vector<AppTile> tiles_;
  int         sel_   = 0;
  int         batt_  = -1;
  std::string clock_;
  bool        dirty_ = true;
  int         animFrom_ = 0;     // для плавного перелистывания
  uint32_t    animStart_ = 0;
};

}  // namespace hyper
