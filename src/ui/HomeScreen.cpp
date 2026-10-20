#include "HomeScreen.h"

namespace hyper {
namespace {

using gfx::Rgb;
using gfx::rgb;

// Палитра — та же, что в docs/ui-mockup.html (:root).
const Rgb kAccent = rgb(0x39E6C3);
const Rgb kWall0 = rgb(0x101A3A);
const Rgb kWall1 = rgb(0x1B0F36);
const Rgb kGlowBlue = rgb(0x6EA8FF);
const Rgb kGlowTeal = rgb(0x39E6C3);
const Rgb kInk = rgb(0xEAF2FF);
const Rgb kInkDim = rgb(0x93A4C9);
const Rgb kWhite = rgb(0xFFFFFF);
const Rgb kLowBatt = rgb(0xFF6B8A);

// Разметка под экран 240x135 (ландшафт).
constexpr float kStatusH = 26.f;
constexpr float kIconHalf = 31.f;     // половина стороны иконки
constexpr float kIconSelScale = 1.1f; // выбранная чуть крупнее
constexpr float kIconCy = 70.f;       // центр иконок по вертикали
constexpr float kLabelCy = 115.f;     // центр подписи

// Шрифты берём крупные и уменьшаем со сглаживанием — так буквы не рассыпаются
// в квадраты, как при setTextSize().
const lgfx::IFont* const kTextFont = &fonts::FreeSansBold12pt7b;
const lgfx::IFont* const kGlyphFont = &fonts::FreeSansBold24pt7b;
constexpr float kStatusZoom = 0.52f;

}  // namespace

void HomeScreen::setClock(const char* hhmm) {
  const char* v = hhmm ? hhmm : "";
  if (clock_ != v) {
    clock_ = v;
    dirty_ = true;
  }
}

// Обои: диагональный градиент плюс два мягких цветных пятна, как в макете.
// Упорядоченный дизеринг убирает полосы, неизбежные в RGB565 на тёмном фоне.
void HomeScreen::drawWallpaper(gfx::Surface s) {
  static const uint8_t kBayer[4][4] = {
      {0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  const float diag = 1.f / (s.w * 0.5f + s.h * 0.87f);
  // Центры и радиусы пятен — доли экрана, как в radial-gradient макета.
  const float b1x = s.w * 0.85f, b1y = s.h * 0.10f, b1rx = s.w * 0.38f, b1ry = s.h * 0.49f;
  const float b2x = s.w * 0.08f, b2y = s.h * 0.95f, b2rx = s.w * 0.40f, b2ry = s.h * 0.53f;

  for (int y = 0; y < s.h; ++y) {
    uint16_t* row = s.row(y);
    for (int x = 0; x < s.w; ++x) {
      Rgb c = gfx::mix(kWall0, kWall1, gfx::clamp01((x * 0.5f + y * 0.87f) * diag));

      float dx = (x - b1x) / b1rx, dy = (y - b1y) / b1ry;
      float d2 = dx * dx + dy * dy;
      if (d2 < 1.f) {
        const float k = (1.f - d2) * (1.f - d2) * 0.35f;
        c = {int(c.r + kGlowBlue.r * k), int(c.g + kGlowBlue.g * k), int(c.b + kGlowBlue.b * k)};
      }
      dx = (x - b2x) / b2rx;
      dy = (y - b2y) / b2ry;
      d2 = dx * dx + dy * dy;
      if (d2 < 1.f) {
        const float k = (1.f - d2) * (1.f - d2) * 0.28f;
        c = {int(c.r + kGlowTeal.r * k), int(c.g + kGlowTeal.g * k), int(c.b + kGlowTeal.b * k)};
      }

      const float dith = kBayer[y & 3][x & 3] / 16.f - 0.5f;
      gfx::storePx(&row[x], gfx::pack565(int(c.r + dith * 6), int(c.g + dith * 5),
                                         int(c.b + dith * 6)));
    }
  }
}

void HomeScreen::drawBattery(gfx::Surface s, float right, float cy) {
  constexpr float kW = 24.f, kH = 12.f;
  const float x0 = right - kW, y0 = cy - kH * 0.5f;
  const float x1 = right - 1.f, y1 = y0 + kH - 1.f;

  gfx::strokeRoundRect(s, x0, y0, x1, y1, 3.f, 1.4f, kInk, 0.85f);
  gfx::fillRoundRect(s, x1 + 1.f, cy - 3.f, x1 + 2.f, cy + 2.f, 1.f, kInk, 0.85f);

  const float inner = (kW - 5.f) * gfx::clamp01(batt_ / 100.f);
  if (inner >= 1.f) {
    const Rgb fill = batt_ > 20 ? kAccent : kLowBatt;
    gfx::fillRoundRect(s, x0 + 2.f, y0 + 2.f, x0 + 2.f + inner, y1 - 2.f, 1.5f, fill, 1.f);
  }
}

void HomeScreen::drawStatusBar(M5Canvas& g, gfx::Surface s) {
  const float cy = kStatusH * 0.5f;

  // Лёгкая стеклянная полоса сверху, чтобы статус-бар отделялся от обоев.
  for (int y = 0; y < int(kStatusH); ++y) {
    const float a = 0.16f * (1.f - y / kStatusH);
    uint16_t* row = s.row(y);
    for (int x = 0; x < s.w; ++x) gfx::blendPx(&row[x], kWhite, a);
  }

  // Акцентная точка после «HYPER» рисуется фигурой: в шрифтах GFX только ASCII.
  const float logoW = gfx::textWidth("HYPER", kTextFont, kStatusZoom);
  gfx::textAA(g, "HYPER", 7.f, cy, kTextFont, kStatusZoom, kInk, gfx::Align::Left);
  const float dotX = 7.f + logoW + 3.f;
  gfx::fillRoundRect(s, dotX, cy - 1.f, dotX + 2.f, cy + 1.f, 1.5f, kAccent, 1.f);

  if (!clock_.empty())
    gfx::textAA(g, clock_.c_str(), s.w * 0.5f, cy, kTextFont, kStatusZoom, kInk);

  if (batt_ >= 0) {
    const float battRight = s.w - 7.f;
    drawBattery(s, battRight, cy);
    char pct[8];
    snprintf(pct, sizeof(pct), "%d%%", batt_);
    gfx::textAA(g, pct, battRight - 28.f, cy, kTextFont, kStatusZoom, kInkDim, gfx::Align::Right);
  }
}

void HomeScreen::drawIcon(M5Canvas& g, gfx::Surface s, const AppTile& t, float cx, float cy,
                          float half, float cellW, bool sel) {
  const Rgb c1 = gfx::unpack565(t.c1), c2 = gfx::unpack565(t.c2);

  // Выделение: цветное свечение под иконкой и кольцо вокруг неё.
  if (sel) gfx::radialGlow(s, cx, cy + half * 0.3f, half * 2.3f, half * 2.1f, kAccent, 0.30f);

  gfx::squircleShadow(s, cx, cy, half, half * 0.22f, 9.f, 0.45f);
  gfx::fillSquircle(s, cx, cy, half, c1, c2);
  gfx::squircleGloss(s, cx, cy, half, 0.5f);
  gfx::strokeSquircle(s, cx, cy, half, 1.2f, kWhite, 0.25f);
  if (sel) gfx::strokeSquircle(s, cx, cy, half + 2.6f, 2.2f, kAccent, 0.95f);

  // Символ внутри иконки: вписываем по ширине, чтобы «IR» не вылезало.
  const float gz = gfx::fitZoom(t.glyph.c_str(), kGlyphFont, half * 1.15f, half * 1.0f, 0.75f);
  gfx::textAA(g, t.glyph.c_str(), cx, cy, kGlyphFont, gz, kWhite);

  // Подпись под иконкой.
  const float lz = gfx::fitZoom(t.name.c_str(), kTextFont, cellW - 10.f, 15.f, 0.5f);
  gfx::textAA(g, t.name.c_str(), cx, kLabelCy, kTextFont, lz, sel ? kAccent : kInkDim);
}

void HomeScreen::drawPageDots(gfx::Surface s, int w, int h) {
  const int pc = pageCount();
  if (pc < 2) return;
  constexpr float kDot = 3.f, kOn = 8.f, kGap = 5.f;

  float total = 0.f;
  for (int p = 0; p < pc; ++p) total += (p == page() ? kOn : kDot) + kGap;
  total -= kGap;

  float x = w * 0.5f - total * 0.5f;
  const float cy = h - 6.f;
  for (int p = 0; p < pc; ++p) {
    const bool on = (p == page());
    const float len = on ? kOn : kDot;
    gfx::fillRoundRect(s, x, cy - kDot * 0.5f, x + len - 1.f, cy + kDot * 0.5f - 1.f, kDot * 0.5f,
                       on ? kAccent : kInkDim, on ? 1.f : 0.45f);
    x += len + kGap;
  }
}

bool HomeScreen::render(M5Canvas& g) {
  if (!dirty_) return false;
  gfx::Surface s = gfx::surfaceOf(g);
  if (!s) return false;  // холст не 16-битный — рисовать нечем

  drawWallpaper(s);
  drawStatusBar(g, s);

  const float cellW = float(s.w) / kCols;
  const int base = page() * kPerPage;
  for (int k = 0; k < kPerPage; ++k) {
    const int i = base + k;
    if (i >= (int)tiles_.size()) break;
    const bool sel = (i == sel_);
    drawIcon(g, s, tiles_[i], (k % kCols) * cellW + cellW * 0.5f, kIconCy,
             kIconHalf * (sel ? kIconSelScale : 1.f), cellW, sel);
  }

  drawPageDots(s, s.w, s.h);
  dirty_ = false;
  return true;
}

}  // namespace hyper
