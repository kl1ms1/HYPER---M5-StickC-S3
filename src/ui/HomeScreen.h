#pragma once
//
// HomeScreen — главный экран Astra OS для M5StickC S3 (ландшафт, 240x135).
//
// Если в теме (или в настройке Desktop) включён рабочий стол, сначала
// показывается он: пиксельный персонаж со сценами (ui/Desktop). OK открывает
// главное меню, удержание OK — обратно на рабочий стол.
//
// Главное меню рисуется одним из стилей (Settings -> Main menu):
//   Icons    — как в Bruce: одна крупная иконка в рамке, стрелки по бокам;
//   Rows     — 4 строки со значками;
//   List, Wii, DSi, PS4, Vertical, C64, Compact, MNTM, CoverFlow — раскладки
//            главного меню прошивки Momentum для Flipper Zero, перерисованные
//            под экран стика (ui/MenuStyles.cpp).
//
// Приложение — ярлык (имя + значок + колбэк onOpen); что именно оно делает,
// целиком в onOpen.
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

  void next() { step(+1); }
  void prev() { step(-1); }
  // OK. На рабочем столе сначала открывает меню.
  void open();
  // Удержание OK: из меню — обратно на рабочий стол, если он включён.
  void back();
  void home() { sel_ = 0; dirty_ = true; }

  // Сменился вид рабочего стола/меню — main показывает пиксельный переход.
  bool takeTransition() { const bool t = transition_; transition_ = false; return t; }
  void onActivity() { lastActivity_ = lgfx::millis(); }  // для «сна» персонажа

  int selected() const { return sel_; }
  int count()    const { return (int)tiles_.size(); }

  void setBattery(int pct) { if (pct != batt_) { batt_ = pct; dirty_ = true; } }
  void setClock(const char* hhmm);
  void setDate(const char* date) { date_ = date ? date : ""; }
  void setRadioOn(bool on) { if (on != radio_) { radio_ = on; dirty_ = true; } }
  void markDirty() { dirty_ = true; }

  // false — кадр не изменился и перерисовывать нечего.
  bool render(M5Canvas& g);

 private:
  bool inRange() const { return sel_ >= 0 && sel_ < (int)tiles_.size(); }
  void step(int d) {
    if (onDesktop()) return;  // на рабочем столе листать нечего
    if (!tiles_.empty()) { sel_ = (sel_ + d + tiles_.size()) % tiles_.size(); dirty_ = true; }
  }
  bool onDesktop() const;
  const AppTile& at(int i) const {
    const int n = (int)tiles_.size();
    return tiles_[((i % n) + n) % n];
  }

  // Доводят прокрутку до выбранного; true — ещё едет.
  bool advanceScroll();
  bool advanceListScroll();

  void drawStatusBar(M5Canvas& g, gfx::Surface s, gfx::Rgb accent);
  void drawBattery(gfx::Surface s, float right, float cy, gfx::Rgb accent);
  void drawDesktop(M5Canvas& g, gfx::Surface s, gfx::Rgb accent);

  // Стили главного меню.
  void drawIcons(M5Canvas& g, gfx::Surface s, gfx::Rgb accent);
  void drawRows(M5Canvas& g, gfx::Surface s, gfx::Rgb accent);
  void drawFzList(M5Canvas& g, gfx::Surface s, gfx::Rgb accent);
  void drawWii(M5Canvas& g, gfx::Surface s, gfx::Rgb accent);
  void drawDsi(M5Canvas& g, gfx::Surface s, gfx::Rgb accent);
  void drawPs4(M5Canvas& g, gfx::Surface s, gfx::Rgb accent);
  void drawVertical(M5Canvas& g, gfx::Surface s, gfx::Rgb accent);
  void drawC64(M5Canvas& g, gfx::Surface s, gfx::Rgb accent);
  void drawCompact(M5Canvas& g, gfx::Surface s, gfx::Rgb accent);
  void drawMntm(M5Canvas& g, gfx::Surface s, gfx::Rgb accent);
  void drawCoverFlow(M5Canvas& g, gfx::Surface s, gfx::Rgb accent);

  std::vector<AppTile> tiles_;
  int         sel_  = 0;
  float       scroll_ = 0.f;      // положение ленты (Icons), в «приложениях»
  float       listScroll_ = 0.f;  // номер верхней видимой строки (Rows)
  int         vertTop_ = 0;       // верхняя строка в стиле Vertical
  uint32_t    lastFrame_ = 0;     // для расчёта шага доводки
  int         batt_ = -1;
  std::string clock_;
  std::string date_;
  bool        radio_ = false;     // включён Bluetooth / Wi-Fi — значок в статус-баре
  bool        dirty_ = true;
  bool        desktop_ = true;     // рабочий стол показан (если он включён)
  bool        transition_ = false;
  uint32_t    lastActivity_ = 0;
  uint32_t    lastAnim_ = 0;
  uint32_t    lastMinute_ = 0;    // MNTM/PS4 показывают часы — обновлять раз в минуту
};

}  // namespace hyper
