#include "HomeScreen.h"

#include "../core/Settings.h"

namespace hyper {
namespace {

using gfx::kInk;
using gfx::kInkDim;
using gfx::Rgb;
using gfx::rgb;

const Rgb kLowBatt = rgb(0xFF3B30);

// Разметка под экран 240x135 (ландшафт).
constexpr float kStatusH = 20.f;
constexpr float kRowH = gfx::kUiRowH;
constexpr int kListRows = gfx::kUiRows;   // строк помещается на экран
constexpr float kTagX = gfx::kUiPad;
constexpr float kIconColW = 30.f;         // колонка значков в режиме списка

// Вид «Icons»: одна крупная иконка в рамке, как в Bruce.
constexpr float kBigIconCy = 61.f;
constexpr float kBigIconSize = 54.f;
constexpr float kBigNameCy = 105.f;
constexpr float kDotsCy = 123.f;
constexpr float kSlide = 170.f;           // сдвиг при перелистывании, точек

// Карусель: квадратные плитки без скруглений и свечения.
constexpr float kTileCy = 62.f;
constexpr float kTileHalf = 26.f;
constexpr float kSpacing = 62.f;
constexpr float kLabelCy = 106.f;
constexpr int kVisible = 2;

constexpr float kScrollEase = 0.3f;

const lgfx::IFont* const kFont = &fonts::FreeSans12pt7b;
const lgfx::IFont* const kBoldFont = &fonts::FreeSansBold12pt7b;
constexpr float kRowZoom = gfx::kUiZoom;
constexpr float kStatusZoom = 0.56f;

float scaleAt(float d) { return 1.f / (1.f + 0.6f * d); }
float fadeAt(float d) { return gfx::clamp01(1.f / (1.f + 1.4f * d)); }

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

void HomeScreen::drawBattery(gfx::Surface s, float right, float cy, Rgb accent) {
  constexpr float kW = 20.f, kH = 10.f;
  const float x0 = right - kW, y0 = cy - kH * 0.5f;
  const float x1 = right - 1.f, y1 = y0 + kH - 1.f;

  gfx::strokeRoundRect(s, x0, y0, x1, y1, 0.f, 1.f, kInkDim, 0.9f);
  gfx::fillRoundRect(s, x1 + 1.f, cy - 2.f, x1 + 2.f, cy + 1.f, 0.f, kInkDim, 0.9f);

  const float inner = (kW - 4.f) * gfx::clamp01(batt_ / 100.f);
  if (inner >= 1.f)
    gfx::fillRoundRect(s, x0 + 2.f, y0 + 2.f, x0 + 1.f + inner, y1 - 2.f, 0.f,
                       batt_ > 20 ? accent : kLowBatt, 1.f);
}

void HomeScreen::drawStatusBar(M5Canvas& g, gfx::Surface s, Rgb accent) {
  const float cy = kStatusH * 0.5f - 1.f;

  gfx::textAA(g, "Astra OS", kTagX, cy, kBoldFont, kStatusZoom, accent, gfx::Align::Left);

  if (!clock_.empty())
    gfx::textAA(g, clock_.c_str(), s.w * 0.5f, cy, kFont, kStatusZoom, kInk, gfx::Align::Center,
                0.9f);

  if (batt_ >= 0) {
    const float right = s.w - kTagX;
    drawBattery(s, right, cy, accent);
    char pct[8];
    snprintf(pct, sizeof(pct), "%d%%", batt_);
    gfx::textAA(g, pct, right - 25.f, cy, kFont, kStatusZoom, kInkDim, gfx::Align::Right);
  }

  gfx::divider(s, float(s.w), kStatusH, kInkDim, 0.35f);
}

// Список: выбранная строка заливается акцентом, а текст и значок на ней
// становятся чёрными — так же выглядит подсветка в терминале.
void HomeScreen::drawList(M5Canvas& g, gfx::Surface s, Rgb accent) {
  const int n = (int)tiles_.size();
  const float w = float(s.w);
  const float listTop = kStatusH + 1.f;

  const int first = std::max(0, int(floorf(listScroll_)));
  const int last = std::min(n - 1, first + kListRows);
  for (int i = first; i <= last; ++i) {
    const float top = listTop + (float(i) - listScroll_) * kRowH;
    const float cy = top + kRowH * 0.5f;
    if (top < listTop - 0.5f || top + kRowH > s.h + 1.f) continue;

    const AppTile& t = tiles_[i];
    const bool sel = (i == sel_);
    if (sel) gfx::fillRoundRect(s, 0.f, top + 1.f, w - 1.f, top + kRowH - 2.f, 3.f, accent, 1.f);

    icons::draw(s, t.icon, kTagX + 10.f, cy, 19.f, sel ? gfx::kBlack : accent);
    const float nameX = kTagX + kIconColW;
    const float lz = gfx::fitZoom(t.name.c_str(), kFont, w - nameX - 40.f, 24.f, kRowZoom);
    gfx::textAA(g, t.name.c_str(), nameX, cy, kFont, lz, sel ? gfx::kBlack : kInk,
                gfx::Align::Left, sel ? 1.f : 0.9f);
    if (sel) gfx::textAA(g, ">", w - kTagX, cy, kBoldFont, kRowZoom, gfx::kBlack, gfx::Align::Right);
  }
}

// Bruce: одна крупная иконка по центру в рамке, под ней название, по бокам
// стрелки, внизу точки-страницы. При перелистывании иконки уезжают вбок.
void HomeScreen::drawIcons(M5Canvas& g, gfx::Surface s, Rgb accent) {
  const int n = (int)tiles_.size();
  const float w = float(s.w), cx = w * 0.5f;

  gfx::strokeRoundRect(s, 2.f, kStatusH + 2.f, w - 3.f, s.h - 3.f, 7.f, 1.5f, accent, 0.55f);

  // Стрелки — подсказка, что листается в обе стороны.
  const float ay = kBigIconCy;
  gfx::fillTriangle(s, 17.f, ay - 8.f, 17.f, ay + 8.f, 9.f, ay, accent, 0.8f);
  gfx::fillTriangle(s, w - 18.f, ay - 8.f, w - 18.f, ay + 8.f, w - 10.f, ay, accent, 0.8f);

  for (int i = 0; i < n; ++i) {
    float d = float(i) - scroll_;
    if (d > n * 0.5f) d -= n;
    if (d < -n * 0.5f) d += n;
    if (fabsf(d) > 1.f) continue;
    const float a = gfx::clamp01(1.f - fabsf(d) * 1.1f);
    const float x = cx + d * kSlide;
    icons::draw(s, tiles_[i].icon, x, kBigIconCy, kBigIconSize, accent, a);
    const char* name = tiles_[i].name.c_str();
    const float z = gfx::fitZoom(name, kBoldFont, w - 50.f, 26.f, 0.8f);
    gfx::textAA(g, name, x, kBigNameCy, kBoldFont, z, kInk, gfx::Align::Center, a);
  }

  // Точки страниц.
  constexpr float kDotGap = 10.f;
  const float x0 = cx - (n - 1) * kDotGap * 0.5f;
  for (int i = 0; i < n; ++i) {
    const bool on = i == sel_;
    gfx::fillCircle(s, x0 + i * kDotGap, kDotsCy, on ? 2.8f : 1.8f, on ? accent : kInkDim,
                    on ? 1.f : 0.7f);
  }
}

// Карусель: та же палитра, но плитками. Квадраты с контуром, выбранная залита
// акцентом — без бликов, теней и свечения.
void HomeScreen::drawCarousel(M5Canvas& g, gfx::Surface s, Rgb accent) {
  const int n = (int)tiles_.size();
  const float cx = s.w * 0.5f;
  const int center = (int)lroundf(scroll_);
  const float frac = scroll_ - float(center);
  const int span = std::min(kVisible, (n - 1) / 2);

  auto tile = [&](int i, float x, float d) {
    const float half = kTileHalf * scaleAt(d);
    const float a = fadeAt(d);
    if (half < 3.f || a <= 0.03f) return;
    const bool focused = a > 0.85f;
    const float y0 = kTileCy - half, y1 = kTileCy + half;
    if (focused) {
      gfx::fillRoundRect(s, x - half, y0, x + half, y1, 0.f, accent, 1.f);
    } else {
      gfx::strokeRoundRect(s, x - half, y0, x + half, y1, 0.f, 1.f, accent, 0.5f * a);
    }
    icons::draw(s, tiles_[i].icon, x, kTileCy, half * 1.45f, focused ? gfx::kBlack : accent,
                focused ? 1.f : a);
  };

  for (int off = span; off >= 1; --off)
    for (int dir = -1; dir <= 1; dir += 2) {
      const int i = ((center + off * dir) % n + n) % n;
      tile(i, cx + (off * dir - frac) * kSpacing, fabsf(off * dir - frac));
    }
  const int i = (center % n + n) % n;
  tile(i, cx - frac * kSpacing, fabsf(frac));

  const float a = gfx::clamp01(1.f - fabsf(frac) * 2.2f);
  if (a > 0.02f) {
    const float lz = gfx::fitZoom(tiles_[i].name.c_str(), kBoldFont, s.w - 24.f, 26.f, 0.75f);
    gfx::textAA(g, tiles_[i].name.c_str(), cx, kLabelCy, kBoldFont, lz, kInk, gfx::Align::Center,
                a);
  }

  char pos[12];
  snprintf(pos, sizeof(pos), "%d/%d", sel_ + 1, n);
  gfx::textAA(g, pos, s.w - 5.f, s.h - 8.f, kFont, 0.48f, kInkDim, gfx::Align::Right, 0.8f);
}

bool HomeScreen::render(M5Canvas& g) {
  const Settings::Style style = settings.launcherStyle();
  const bool listMode = style == Settings::Style::List;
  // Доводим обе прокрутки: при смене стиля второй вид уже на месте.
  const bool movingCarousel = advanceScroll();
  const bool movingList = advanceListScroll();
  const bool moving = listMode ? movingList : movingCarousel;

  if (!dirty_ && !moving) return false;
  gfx::Surface s = gfx::surfaceOf(g);
  if (!s) return false;  // холст не 16-битный — рисовать нечем

  const Rgb accent = settings.accent();
  gfx::clearScreen(s);
  drawStatusBar(g, s, accent);

  if (!tiles_.empty()) {
    switch (style) {
      case Settings::Style::List:     drawList(g, s, accent); break;
      case Settings::Style::Carousel: drawCarousel(g, s, accent); break;
      default:                        drawIcons(g, s, accent); break;
    }
  }

  dirty_ = moving;
  return true;
}

}  // namespace hyper
