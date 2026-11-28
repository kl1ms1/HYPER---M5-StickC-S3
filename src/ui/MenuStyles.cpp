// Стили главного меню в духе прошивки Momentum для Flipper Zero: List, Wii,
// DSi, PS4, Vertical, C64, Compact, MNTM, CoverFlow.
//
// Раскладки придуманы для экрана Flipper 128x64. Здесь они нарисованы в той же
// сетке, а на экран 240x135 переводятся множителем 1.875 (плюс поле сверху),
// поэтому пропорции совпадают с оригиналом. Код и значки — свои.
#include <stdio.h>

#include "../core/Settings.h"
#include "HomeScreen.h"

#if defined(ARDUINO)
#include <Esp.h>
#endif

namespace hyper {
namespace {

using gfx::kInk;
using gfx::kInkDim;
using gfx::Rgb;

// Сетка Flipper -> экран стика.
constexpr float kK = 1.875f;
constexpr float kOy = 7.5f;
inline float X(float v) { return v * kK; }
inline float Y(float v) { return v * kK + kOy; }
inline float L(float v) { return v * kK; }  // длина

const lgfx::IFont* const kReg = gfx::kUiFont;
const lgfx::IFont* const kBold = gfx::kUiBoldFont;
constexpr float kPrimary = 0.62f;    // FontPrimary Flipper — жирный
constexpr float kSecondary = 0.56f;  // FontSecondary — обычный
const lgfx::IFont* const kTiny = &fonts::Font0;

// Рамка как elements_frame: скруглённый контур и «тень» справа и снизу.
void fzFrame(gfx::Surface s, float x, float y, float w, float h, Rgb c) {
  const float x0 = X(x), y0 = Y(y), x1 = X(x + w) - 1.f, y1 = Y(y + h) - 1.f;
  gfx::strokeRoundRect(s, x0, y0, x1 - 2.f, y1 - 2.f, 4.f, 1.5f, c, 1.f);
  gfx::fillRoundRect(s, x0 + 4.f, y1 - 1.f, x1 - 1.f, y1, 0.f, c, 1.f);
  gfx::fillRoundRect(s, x1 - 1.f, y0 + 4.f, x1, y1 - 1.f, 0.f, c, 1.f);
}

void boxSel(gfx::Surface s, float x, float y, float w, float h, Rgb accent) {
  gfx::selectRow(s, X(x), Y(y), X(x + w) - 1.f, Y(y + h) - 1.f, accent);
}

void plainFrame(gfx::Surface s, float x, float y, float w, float h, float r, Rgb c, float wd = 1.5f) {
  gfx::strokeRoundRect(s, X(x), Y(y), X(x + w) - 1.f, Y(y + h) - 1.f, r, wd, c, 1.f);
}

void icon(gfx::Surface s, Icon i, float cx, float cy, float size, Rgb c, float a = 1.f) {
  icons::draw(s, i, X(cx), Y(cy), L(size), c, a);
}

// Текст: y — середина строки в сетке Flipper; maxW — ширина в сетке.
void text(M5Canvas& g, const char* t, float x, float y, bool primary, Rgb c,
          gfx::Align a = gfx::Align::Left, float maxW = 0.f) {
  const lgfx::IFont* f = primary ? kBold : kReg;
  float z = primary ? kPrimary : kSecondary;
  if (maxW > 0.f) z = gfx::fitZoom(t, f, L(maxW), 40.f, z);
  gfx::textAA(g, t, X(x), Y(y), f, z, c, a);
}

void tiny(M5Canvas& g, const char* t, float x, float y, Rgb c, gfx::Align a = gfx::Align::Left) {
  gfx::textAA(g, t, X(x), Y(y), kTiny, 1.f, c, a);
}

// Вертикальная полоса прокрутки справа: пунктир и брусок.
void scrollbarV(gfx::Surface s, int pos, int n, Rgb c) {
  const float x = X(125.5f), y0 = Y(0), y1 = Y(64) - 1.f;
  for (float y = y0; y <= y1; y += 3.f) gfx::fillRoundRect(s, x, y, x, y, 0.f, c, 1.f);
  if (n <= 0) return;
  const float h = std::max(6.f, (y1 - y0) / n);
  const float top = y0 + (y1 - y0 - h) * (n > 1 ? float(pos) / (n - 1) : 0.f);
  gfx::fillRoundRect(s, x - 1.5f, top, x + 1.5f, top + h, 0.f, c, 1.f);
}

// Горизонтальная полоса прокрутки внизу.
void scrollbarH(gfx::Surface s, int pos, int n, Rgb c) {
  const float y = Y(63.f), x0 = X(0), x1 = X(128) - 1.f;
  for (float x = x0; x <= x1; x += 3.f) gfx::fillRoundRect(s, x, y, x, y, 0.f, c, 1.f);
  if (n <= 0) return;
  const float w = std::max(8.f, (x1 - x0) / n);
  const float left = x0 + (x1 - x0 - w) * (n > 1 ? float(pos) / (n - 1) : 0.f);
  gfx::fillRoundRect(s, left, y - 1.5f, left + w, y + 1.5f, 0.f, c, 1.f);
}

void batteryText(char* buf, size_t n, int batt) {
  if (batt >= 0) {
    snprintf(buf, n, "%d%%", batt);
  } else {
    snprintf(buf, n, "--%%");
  }
}

uint32_t freeBytes() {
#if defined(ARDUINO)
  return ESP.getFreeHeap();
#else
  return 38911;  // как на настоящем C64
#endif
}

}  // namespace

// --- List: три строки, средняя в рамке, список по кругу ---------------------
void HomeScreen::drawFzList(M5Canvas& g, gfx::Surface s, Rgb accent) {
  for (int i = 0; i < 3; ++i) {
    const AppTile& t = at(sel_ + i - 1);
    const float cy = 11.f + 22.f * i;
    icon(s, t.icon, 11.f, cy, 14.f, kInk);
    text(g, t.name.c_str(), 22.f, cy, i == 1, kInk, gfx::Align::Left, 98.f);
  }
  fzFrame(s, 0.f, 21.f, 123.f, 21.f, accent);
  scrollbarV(s, sel_, count(), kInk);
}

// --- Wii: плитки 3x2 со значком и подписью ----------------------------------
void HomeScreen::drawWii(M5Canvas& g, gfx::Surface s, Rgb accent) {
  const int n = count();
  int first = 0;
  if (n > 6 && sel_ >= 4) {
    first = sel_ >= n - 2 + (n % 2) ? sel_ - (sel_ % 2) - 4 : sel_ - (sel_ % 2) - 2;
  }
  for (int i = 0; i < 6; ++i) {
    const int idx = first + i;
    if (idx >= n) continue;
    const float x = (i / 2) * 43.f + 1.f, y = (i % 2) * 32.f;
    const bool sel = idx == sel_;
    const Rgb c = sel ? gfx::selInk(accent) : kInk;
    if (sel) {
      boxSel(s, x, y, 40.f, 30.f, accent);
    } else {
      fzFrame(s, x, y, 40.f, 30.f, kInk);
    }
    icon(s, tiles_[idx].icon, x + 20.f, y + 10.f, 14.f, c);
    text(g, tiles_[idx].name.c_str(), x + 20.f, y + 23.f, false, c, gfx::Align::Center, 36.f);
  }
}

// --- DSi: имя в шапке со стрелкой, ряд значков, выбранный крупнее -----------
void HomeScreen::drawDsi(M5Canvas& g, gfx::Surface s, Rgb accent) {
  // Шапка с именем и «хвостиком» к выбранному значку.
  plainFrame(s, 0.f, 0.f, 128.f, 18.f, 5.f, kInk);
  gfx::fillTriangle(s, X(60), Y(17), X(68), Y(17), X(64), Y(25), kInk, 1.f);
  gfx::fillTriangle(s, X(61.5f), Y(16.f), X(66.5f), Y(16.f), X(64), Y(21.5f), gfx::kBg, 1.f);
  text(g, at(sel_).name.c_str(), 64.f, 9.f, true, kInk, gfx::Align::Center, 120.f);

  for (int i = -2; i <= 2; ++i) {
    const AppTile& t = at(sel_ + i);
    float w = 24.f, h = 26.f, px = 64.f, py = 36.f;
    if (i == 0) {
      w += 6.f;
      h += 4.f;
      plainFrame(s, px - w / 2, py - h / 2, w, h + 5.f, 5.f, accent, 2.5f);
      tiny(g, "START", px, py + h / 2 - 1.f, accent, gfx::Align::Center);
    } else {
      px += (w + 6.f) * i;
      py += 2.f;
      plainFrame(s, px - w / 2, py - h / 2, w, h, 3.f, kInk);
    }
    icon(s, t.icon, px, i == 0 ? py - 2.f : py, 14.f, i == 0 ? accent : kInk);
  }
  scrollbarH(s, sel_, count(), kInk);
}

// --- PS4: имя устройства и заряд сверху, ряд квадратов, имя справа -----------
void HomeScreen::drawPs4(M5Canvas& g, gfx::Surface s, Rgb accent) {
  char buf[16];
  text(g, "Astra", 1.f, 5.f, false, kInk);
  batteryText(buf, sizeof(buf), batt_);
  text(g, buf, 127.f, 5.f, false, kInk, gfx::Align::Right);
  const int n = count();
  for (int i = -1; i <= 4; ++i) {
    const int idx = sel_ + i;
    if (idx < 0 || idx >= n) continue;
    float w = 20.f, h = 20.f, px = 36.f, py = 27.f;
    if (i == 0) {
      w += 10.f;
      h += 10.f;
      py += 2.f;
      gfx::fillRoundRect(s, X(px - w / 2), Y(py + h / 2), X(px + w / 2) - 1.f, Y(py + h / 2 + 9.f),
                         0.f, accent, 1.f);
      tiny(g, "Start", px, py + h / 2 + 4.5f, gfx::kBg, gfx::Align::Center);
      text(g, tiles_[idx].name.c_str(), px + w / 2 + 3.f, py + h / 2 + 4.f, false, kInk,
           gfx::Align::Left, 74.f);
    } else {
      px += (w + 1.f) * i + (i < 0 ? -6.f : 6.f);
    }
    plainFrame(s, px - w / 2, py - h / 2, w, h, 0.f, i == 0 ? accent : kInk, i == 0 ? 2.f : 1.5f);
    icon(s, tiles_[idx].icon, px, py, 14.f, i == 0 ? accent : kInk);
  }
  scrollbarH(s, sel_, n, kInk);
}

// --- Vertical: узкая колонка по центру, по бокам время и заряд --------------
// (На Flipper этот стиль переворачивает экран; у стика ландшафт, поэтому
// колонка стоит посередине, как телефон, положенный на стол.)
void HomeScreen::drawVertical(M5Canvas& g, gfx::Surface s, Rgb accent) {
  const int n = count();
  constexpr int kRows = 4;
  if (sel_ < vertTop_) vertTop_ = sel_;
  if (sel_ >= vertTop_ + kRows) vertTop_ = sel_ - kRows + 1;
  const float x0 = 64.f, x1 = 176.f, rowH = 31.f;
  gfx::strokeRoundRect(s, x0 - 4.f, 1.f, x1 + 4.f, s.h - 2.f, 6.f, 1.5f, kInk, 1.f);
  for (int r = 0; r < kRows; ++r) {
    const int idx = vertTop_ + r;
    if (idx >= n) break;
    const float y = 5.f + r * rowH;
    const bool sel = idx == sel_;
    if (sel) gfx::selectRow(s, x0, y, x1, y + rowH - 3.f, accent);
    const Rgb c = sel ? gfx::selInk(accent) : kInk;
    icons::draw(s, tiles_[idx].icon, x0 + 14.f, y + rowH * 0.5f - 1.5f, 20.f, c);
    const float z = gfx::fitZoom(tiles_[idx].name.c_str(), kReg, x1 - x0 - 34.f, 30.f, 0.56f);
    gfx::textAA(g, tiles_[idx].name.c_str(), x0 + 30.f, y + rowH * 0.5f - 1.5f, kReg, z, c,
                gfx::Align::Left);
  }
  gfx::textAA(g, clock_.c_str(), 31.f, s.h * 0.5f, kBold, 0.6f, kInk, gfx::Align::Center);
  char buf[16];
  batteryText(buf, sizeof(buf), batt_);
  gfx::textAA(g, buf, 209.f, s.h * 0.5f, kBold, 0.6f, kInk, gfx::Align::Center);
}

// --- C64: экран «BASIC», нумерованный список в два столбца по пять ----------
void HomeScreen::drawC64(M5Canvas& g, gfx::Surface s, Rgb accent) {
  const int n = count();
  text(g, "* ASTRA 64 BASIC *", 64.f, 3.5f, false, kInk, gfx::Align::Center, 124.f);
  char buf[40];
  snprintf(buf, sizeof(buf), "%u BASIC BYTES FREE", unsigned(freeBytes()));
  text(g, buf, 64.f, 12.5f, false, kInk, gfx::Align::Center, 124.f);
  const int page = sel_ - sel_ % 10;
  for (int col = 0; col < 2; ++col)
    for (int row = 0; row < 5; ++row) {
      const int idx = page + col * 5 + row;
      if (idx >= n) continue;
      const float x = 64.f * col, y = 9.f * row + 13.f;
      const bool sel = idx == sel_;
      if (sel)
        gfx::fillRoundRect(s, X(x), Y(y + 4.f), X(x + 64.f) - 1.f, Y(y + 13.f) - 1.f, 0.f, accent,
                           1.f);
      snprintf(buf, sizeof(buf), "%d.%s", idx, tiles_[idx].name.c_str());
      text(g, buf, x + 2.f, y + 8.5f, false, sel ? gfx::kBg : kInk, gfx::Align::Left, 60.f);
    }
  if (n > 10) {
    snprintf(buf, sizeof(buf), "READY. %d/%d", page / 10 + 1, (n + 9) / 10);
    tiny(g, buf, 2.f, 61.f, kInkDim);
  }
}

// --- Compact: мелкий список в два столбца по восемь -------------------------
void HomeScreen::drawCompact(M5Canvas& g, gfx::Surface s, Rgb accent) {
  const int n = count();
  const int page = sel_ - sel_ % 16;
  for (int col = 0; col < 2; ++col)
    for (int row = 0; row < 8; ++row) {
      const int idx = page + col * 8 + row;
      if (idx >= n) continue;
      const float x = 64.f * col, y = 8.f * row;
      const bool sel = idx == sel_;
      if (sel)
        gfx::fillRoundRect(s, X(x), Y(y), X(x + 64.f) - 1.f, Y(y + 8.f) - 1.f, 0.f, accent, 1.f);
      tiny(g, tiles_[idx].name.c_str(), x + 1.f, y + 4.f, sel ? gfx::kBg : kInk);
    }
}

// --- MNTM: слева имя, часы, заряд и радио; в центре значок; справа список ----
void HomeScreen::drawMntm(M5Canvas& g, gfx::Surface s, Rgb accent) {
  plainFrame(s, 0.f, 0.f, 128.f, 64.f, 0.f, kInk, 1.f);
  text(g, "Astra", 5.f, 8.f, true, kInk);
  // Стрелка-«релиз» и полосы скорости под именем.
  gfx::fillTriangle(s, X(63), Y(5), X(63), Y(17), X(77), Y(11), accent, 1.f);
  gfx::fillRoundRect(s, X(5), Y(15), X(59), Y(15) + 1.f, 0.f, kInk, 1.f);
  gfx::fillRoundRect(s, X(7), Y(17), X(61), Y(17) + 1.f, 0.f, kInk, 1.f);
  gfx::fillRoundRect(s, X(10), Y(19), X(63), Y(19) + 1.f, 0.f, kInk, 1.f);

  char buf[16];
  text(g, clock_.c_str(), 5.f, 30.f, false, kInk);
  batteryText(buf, sizeof(buf), batt_);
  text(g, buf, 5.f, 41.f, false, kInk);
  snprintf(buf, sizeof(buf), "BLE: %s", radio_ ? "On" : "Off");
  text(g, buf, 5.f, 52.f, false, kInk, gfx::Align::Left, 36.f);

  plainFrame(s, 42.f, 23.f, 35.f, 33.f, 5.f, accent, 2.5f);
  icon(s, at(sel_).icon, 59.5f, 39.5f, 18.f, accent);

  const int n = count();
  for (int k = 0; k < 5 && sel_ + k < n; ++k) {
    const float y = 11.f + k * 10.f;
    text(g, tiles_[sel_ + k].name.c_str(), 83.f, y, k == 0, k == 0 ? accent : kInk,
         gfx::Align::Left, 43.f);
  }
}

// --- CoverFlow: обложка в центре, по бокам наклонные «альбомы» --------------
void HomeScreen::drawCoverFlow(M5Canvas& g, gfx::Surface s, Rgb accent) {
  plainFrame(s, 0.f, 0.f, 128.f, 64.f, 0.f, kInk, 1.f);
  plainFrame(s, 45.f, 4.f, 38.f, 38.f, 5.f, accent, 2.f);
  icon(s, at(sel_).icon, 64.f, 23.f, 24.f, accent);

  // Альбомы: трапеции, у дальних край меньше; в каждом — значок соседа.
  for (int side = -1; side <= 1; side += 2)
    for (int k = 1; k <= 3; ++k) {
      const float xNear = side < 0 ? 44.f - 13.f * (k - 1) : 84.f + 13.f * (k - 1);
      const float xFar = side < 0 ? xNear - 12.f : xNear + 12.f;
      const float qx[4] = {X(xNear), X(xFar), X(xFar), X(xNear)};
      const float qy[4] = {Y(9), Y(4), Y(41), Y(36)};
      for (int e = 0; e < 4; ++e)
        gfx::line(s, qx[e], qy[e], qx[(e + 1) % 4], qy[(e + 1) % 4], 1.2f, kInk, 1.f);
      const float mx = X((xNear + xFar) * 0.5f);
      icons::draw(s, at(sel_ + side * k).icon, mx, Y(22.5f), L(9.f), kInkDim);
    }

  text(g, at(sel_).name.c_str(), 64.f, 52.f, true, kInk, gfx::Align::Center, 120.f);
}

}  // namespace hyper
