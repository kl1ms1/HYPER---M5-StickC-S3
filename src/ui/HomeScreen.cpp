#include "HomeScreen.h"

#include "../core/Settings.h"

namespace hyper {
namespace {

using gfx::Rgb;
using gfx::rgb;

const Rgb kBg = rgb(0x000000);
const Rgb kInk = rgb(0xEAF2FF);
const Rgb kInkDim = rgb(0x6C7A99);
const Rgb kLowBatt = rgb(0xFF6B8A);

// Разметка под экран 240x135 (ландшафт).
constexpr float kStatusH = 21.f;
constexpr float kTileCy = 66.f;       // центр карусели по вертикали
constexpr float kTileHalf = 26.f;     // половина стороны центральной плитки
constexpr float kSpacing = 58.f;      // шаг между соседними плитками
constexpr float kLabelCy = 107.f;
constexpr int kVisible = 2;           // сколько плиток от центра ещё рисуем

// Режим списка (как на Flipper).
constexpr float kListTop = 23.f;
constexpr float kListRowH = 27.f;
constexpr int kListRows = 4;          // сколько строк помещается

// Доводка ленты: доля оставшегося пути, съедаемая за 16 мс.
constexpr float kScrollEase = 0.28f;

// Шрифты берём на размер крупнее нужного и уменьшаем: Gfx считает при этом
// долю закрашенной площади, поэтому края букв выходят гладкими.
const lgfx::IFont* const kStatusFont = &fonts::FreeSans12pt7b;
const lgfx::IFont* const kLabelFont = &fonts::FreeSansBold12pt7b;
const lgfx::IFont* const kGlyphFont = &fonts::FreeSansBold24pt7b;
constexpr float kStatusZoom = 0.62f;

// Плитка мельчает и гаснет по мере удаления от центра.
float scaleAt(float d) { return 1.f / (1.f + 0.58f * d); }
float fadeAt(float d) { return gfx::clamp01(1.f / (1.f + 1.25f * d)); }

// На чёрном фоне прозрачность текста — это просто приглушение цвета.
Rgb dim(Rgb c, float a) { return gfx::mix(kBg, c, gfx::clamp01(a)); }

}  // namespace

void HomeScreen::setClock(const char* hhmm) {
  const char* v = hhmm ? hhmm : "";
  if (clock_ != v) {
    clock_ = v;
    dirty_ = true;
  }
}

bool HomeScreen::advanceScroll() {
  const uint32_t now = lgfx::millis();
  const uint32_t dt = lastFrame_ ? std::min<uint32_t>(now - lastFrame_, 100) : 16;
  lastFrame_ = now;

  if (tiles_.empty()) return false;

  // Кратчайший путь по кольцу: с последнего приложения на первое лента едет
  // вперёд, а не отматывает всю ленту назад.
  const float n = float(tiles_.size());
  float delta = float(sel_) - scroll_;
  if (delta > n * 0.5f) delta -= n;
  if (delta < -n * 0.5f) delta += n;

  if (fabsf(delta) < 0.004f) {
    scroll_ = float(sel_);
    return false;
  }
  scroll_ += delta * gfx::clamp01(kScrollEase * dt / 16.f);
  if (scroll_ < 0.f) scroll_ += n;
  if (scroll_ >= n) scroll_ -= n;
  return true;
}

// В режиме списка едет не лента, а окно видимых строк: держим выбранную
// строку второй сверху, пока хватает списка.
bool HomeScreen::advanceListScroll() {
  const int n = (int)tiles_.size();
  const int maxTop = std::max(0, n - kListRows);
  const float target = float(std::min(std::max(sel_ - 1, 0), maxTop));
  const float delta = target - listScroll_;
  if (fabsf(delta) < 0.004f) {
    listScroll_ = target;
    return false;
  }
  listScroll_ += delta * 0.3f;
  return true;
}

// Фон чёрный: лишь еле заметное холодное свечение к центру, чтобы экран не был
// плоской заливкой. Дизеринг убирает ступеньки на таких тёмных тонах.
void HomeScreen::drawBackground(gfx::Surface s) {
  static const uint8_t kBayer[4][4] = {
      {0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  const float cx = s.w * 0.5f;
  const float irx = 1.f / (s.w * 0.62f), iry = 1.f / (s.h * 0.78f);
  for (int y = 0; y < s.h; ++y) {
    uint16_t* row = s.row(y);
    const float dy = (y - kTileCy) * iry;
    for (int x = 0; x < s.w; ++x) {
      const float dx = (x - cx) * irx;
      const float d2 = dx * dx + dy * dy;
      const float k = d2 < 1.f ? (1.f - d2) * (1.f - d2) : 0.f;
      const float dith = kBayer[y & 3][x & 3] / 16.f - 0.5f;
      gfx::storePx(&row[x], gfx::pack565(int(3 * k + dith * 2), int(5 * k + dith * 2),
                                         int(11 * k + dith * 3)));
    }
  }
}

void HomeScreen::drawBattery(gfx::Surface s, float right, float cy) {
  constexpr float kW = 21.f, kH = 10.f;
  const float x0 = right - kW, y0 = cy - kH * 0.5f;
  const float x1 = right - 1.f, y1 = y0 + kH - 1.f;

  gfx::strokeRoundRect(s, x0, y0, x1, y1, 2.5f, 1.2f, kInkDim, 0.9f);
  gfx::fillRoundRect(s, x1 + 1.f, cy - 2.f, x1 + 2.f, cy + 1.f, 1.f, kInkDim, 0.9f);

  const float inner = (kW - 5.f) * gfx::clamp01(batt_ / 100.f);
  if (inner >= 1.f)
    gfx::fillRoundRect(s, x0 + 2.f, y0 + 2.f, x0 + 2.f + inner, y1 - 2.f, 1.f,
                       batt_ > 20 ? settings.accent() : kLowBatt, 1.f);
}

void HomeScreen::drawStatusBar(M5Canvas& g, gfx::Surface s) {
  const float cy = kStatusH * 0.5f - 1.f;

  gfx::textAA(g, "ASTRA", 8.f, cy, kStatusFont, kStatusZoom, kInk, gfx::Align::Left, 0.72f);

  if (!clock_.empty())
    gfx::textAA(g, clock_.c_str(), s.w * 0.5f, cy, kStatusFont, kStatusZoom, kInk,
                gfx::Align::Center, 0.9f);

  if (batt_ >= 0) {
    const float right = s.w - 8.f;
    drawBattery(s, right, cy);
    char pct[8];
    snprintf(pct, sizeof(pct), "%d%%", batt_);
    gfx::textAA(g, pct, right - 25.f, cy, kStatusFont, kStatusZoom, kInkDim, gfx::Align::Right);
  }

  // Тонкая линия под статус-баром вместо стеклянной плашки.
  gfx::fillRoundRect(s, 0.f, kStatusH, s.w - 1.f, kStatusH, 0.f, kInkDim, 0.22f);
}

void HomeScreen::drawTile(M5Canvas& g, gfx::Surface s, const AppTile& t, float cx, float cy,
                          float scale, float fade) {
  const float half = kTileHalf * scale;
  if (half < 3.f || fade <= 0.02f) return;

  const Rgb c1 = gfx::unpack565(t.c1), c2 = gfx::unpack565(t.c2);
  const bool focused = fade > 0.85f;

  // Выбранная плитка подсвечена своим цветом — как подсветка в Bruce, но мягкая.
  if (focused) gfx::radialGlow(s, cx, cy, half * 2.6f, half * 2.4f, c1, 0.16f * fade);

  // Тёмное стекло с лёгким оттенком приложения, а не заливка цветом: экран
  // остаётся чёрным, цвет работает акцентом.
  gfx::fillSquircle(s, cx, cy, half, dim(c1, 0.18f * fade), dim(c2, 0.10f * fade));
  gfx::strokeSquircle(s, cx, cy, half, focused ? 1.6f : 1.2f, c1, (focused ? 0.85f : 0.40f) * fade);

  // На дальних плитках символ уже нечитаем — не рисуем его вовсе.
  if (scale > 0.55f) {
    const float gz = gfx::fitZoom(t.glyph.c_str(), kGlyphFont, half * 1.25f, half * 1.1f, 0.8f);
    gfx::textAA(g, t.glyph.c_str(), cx, cy, kGlyphFont, gz, focused ? kInk : c1,
                gfx::Align::Center, focused ? fade : 0.85f * fade);
  }
}

void HomeScreen::drawIndicator(gfx::Surface s, int w, int h) {
  const int n = (int)tiles_.size();
  if (n < 2) return;
  constexpr float kDot = 3.f, kOn = 9.f, kGap = 4.f;

  const float total = (n - 1) * (kDot + kGap) + kOn;
  float x = w * 0.5f - total * 0.5f;
  const float cy = h - 7.f;
  for (int i = 0; i < n; ++i) {
    const bool on = (i == sel_);
    const float len = on ? kOn : kDot;
    gfx::fillRoundRect(s, x, cy - kDot * 0.5f, x + len - 1.f, cy + kDot * 0.5f - 1.f, kDot * 0.5f,
                       on ? settings.accent() : kInkDim, on ? 1.f : 0.35f);
    x += len + kGap;
  }
}

void HomeScreen::drawCarousel(M5Canvas& g, gfx::Surface s) {
  const int n = (int)tiles_.size();
  const float cx = s.w * 0.5f;
  const int center = (int)lroundf(scroll_);    // ближайшее к центру приложение
  const float frac = scroll_ - float(center);  // -0.5 .. 0.5, сдвиг ленты

  // На коротком списке соседей меньше, иначе одно приложение попало бы на
  // экран дважды.
  const int span = std::min(kVisible, (n - 1) / 2);

  // От дальних плиток к центральной, чтобы выбранная легла поверх соседних.
  for (int off = span; off >= 1; --off)
    for (int dir = -1; dir <= 1; dir += 2) {
      const float d = fabsf(off * dir - frac);
      const int i = ((center + off * dir) % n + n) % n;
      drawTile(g, s, tiles_[i], cx + (off * dir - frac) * kSpacing, kTileCy, scaleAt(d), fadeAt(d));
    }
  const int i = (center % n + n) % n;
  drawTile(g, s, tiles_[i], cx - frac * kSpacing, kTileCy, scaleAt(fabsf(frac)), fadeAt(fabsf(frac)));

  // Подпись выбранного приложения гаснет, пока лента едет.
  const float a = gfx::clamp01(1.f - fabsf(frac) * 2.2f);
  if (a > 0.02f) {
    const float lz = gfx::fitZoom(tiles_[i].name.c_str(), kLabelFont, s.w - 24.f, 20.f, 0.75f);
    gfx::textAA(g, tiles_[i].name.c_str(), cx, kLabelCy, kLabelFont, lz, kInk, gfx::Align::Center,
                a);
  }

  drawIndicator(s, s.w, s.h);
}

// Список как на Flipper: строка на приложение, слева маленькая иконка.
void HomeScreen::drawList(M5Canvas& g, gfx::Surface s) {
  const int n = (int)tiles_.size();
  const gfx::Rgb accent = settings.accent();
  const float w = float(s.w);

  const int first = std::max(0, int(floorf(listScroll_)));
  const int last = std::min(n - 1, first + kListRows);
  for (int i = first; i <= last; ++i) {
    const float cy = kListTop + (float(i) - listScroll_) * kListRowH + kListRowH * 0.5f;
    const float top = cy - kListRowH * 0.5f;
    if (top < kStatusH + 0.5f || top > s.h) continue;

    const AppTile& t = tiles_[i];
    const bool sel = (i == sel_);
    const gfx::Rgb c1 = gfx::unpack565(t.c1);
    if (sel) {
      gfx::fillRoundRect(s, 5.f, top + 1.f, w - 6.f, cy + kListRowH * 0.5f - 2.f, 6.f, accent,
                         0.16f);
      gfx::strokeRoundRect(s, 5.f, top + 1.f, w - 6.f, cy + kListRowH * 0.5f - 2.f, 6.f, 1.2f,
                           accent, 0.6f);
    }

    // Иконка приложения своим цветом, подпись — общим.
    const float icoCx = 22.f, icoHalf = 10.f;
    gfx::fillSquircle(s, icoCx, cy, icoHalf, dim(c1, 0.3f), dim(c1, 0.16f));
    gfx::strokeSquircle(s, icoCx, cy, icoHalf, 1.1f, c1, sel ? 0.9f : 0.5f);
    const float gz = gfx::fitZoom(t.glyph.c_str(), kGlyphFont, icoHalf * 1.3f, icoHalf * 1.2f, 0.4f);
    gfx::textAA(g, t.glyph.c_str(), icoCx, cy, kGlyphFont, gz, sel ? kInk : c1);

    const float lz = gfx::fitZoom(t.name.c_str(), kLabelFont, w - 52.f, 20.f, 0.62f);
    gfx::textAA(g, t.name.c_str(), 39.f, cy, kLabelFont, lz, sel ? kInk : kInkDim,
                gfx::Align::Left);
  }
}

bool HomeScreen::render(M5Canvas& g) {
  const bool listMode = settings.launcherStyle() == Settings::Style::List;
  // Доводим обе прокрутки: при смене стиля второй вид уже на месте.
  const bool movingCarousel = advanceScroll();
  const bool movingList = advanceListScroll();
  const bool moving = listMode ? movingList : movingCarousel;
  if (!dirty_ && !moving) return false;
  gfx::Surface s = gfx::surfaceOf(g);
  if (!s) return false;  // холст не 16-битный — рисовать нечем

  drawBackground(s);
  drawStatusBar(g, s);

  if (!tiles_.empty()) {
    if (listMode) {
      drawList(g, s);
    } else {
      drawCarousel(g, s);
    }
  }

  dirty_ = moving;
  return true;
}

}  // namespace hyper
