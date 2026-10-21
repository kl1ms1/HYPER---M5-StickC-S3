#include "HomeScreen.h"

#include "../core/Settings.h"

namespace hyper {
namespace {

using gfx::kInk;
using gfx::kInkDim;
using gfx::Rgb;
using gfx::rgb;

const Rgb kLowBatt = rgb(0xFF3B30);

// Разметка под экран 240x135 (ландшафт). Плотно, без воздуха: на маленьком
// экране широкие поля читаются как увеличенный циферблат.
constexpr float kStatusH = 18.f;
constexpr float kRowH = 21.f;
constexpr int kListRows = 5;          // строк помещается на экран
constexpr float kTagX = 7.f;          // метка приложения
constexpr float kNameX = 31.f;

// Карусель: квадратные плитки без скруглений и свечения.
constexpr float kTileCy = 64.f;
constexpr float kTileHalf = 23.f;
constexpr float kSpacing = 56.f;
constexpr float kLabelCy = 104.f;
constexpr int kVisible = 2;

constexpr float kScrollEase = 0.3f;

const lgfx::IFont* const kFont = &fonts::FreeSans12pt7b;
const lgfx::IFont* const kBoldFont = &fonts::FreeSansBold12pt7b;
constexpr float kRowZoom = 0.56f;
constexpr float kStatusZoom = 0.5f;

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
  constexpr float kW = 18.f, kH = 9.f;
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
    gfx::textAA(g, pct, right - 22.f, cy, kFont, kStatusZoom, kInkDim, gfx::Align::Right);
  }

  gfx::divider(s, float(s.w), kStatusH, kInkDim, 0.35f);
}

// Список: выбранная строка заливается акцентом, а текст на ней становится
// чёрным — так же выглядит подсветка в терминале, и рисовать рамки не нужно.
void HomeScreen::drawList(M5Canvas& g, gfx::Surface s, Rgb accent) {
  const int n = (int)tiles_.size();
  const float w = float(s.w);
  const float listTop = kStatusH + 1.f;

  // Рисуем ровно kListRows целых строк: наполовину обрезанная строка внизу
  // выглядит неряшливо, а сколько ещё есть — говорит счётчик в углу.
  const int first = std::max(0, int(floorf(listScroll_)));
  const int last = std::min(n - 1, first + kListRows - 1);
  for (int i = first; i <= last; ++i) {
    const float top = listTop + (float(i) - listScroll_) * kRowH;
    const float cy = top + kRowH * 0.5f;
    if (top < listTop - 0.5f || top > s.h) continue;

    const AppTile& t = tiles_[i];
    const bool sel = (i == sel_);
    if (sel) gfx::highlightRow(s, w, top, top + kRowH - 2.f, accent);

    gfx::textAA(g, t.glyph.c_str(), kTagX, cy, kBoldFont, kRowZoom, sel ? gfx::kBlack : accent,
                gfx::Align::Left);
    const float lz = gfx::fitZoom(t.name.c_str(), kFont, w - kNameX - 24.f, 20.f, kRowZoom);
    gfx::textAA(g, t.name.c_str(), kNameX, cy, kFont, lz, sel ? gfx::kBlack : kInk,
                gfx::Align::Left, sel ? 1.f : 0.85f);
  }

  // Позиция в списке — цифрами, без декоративных точек.
  char pos[12];
  snprintf(pos, sizeof(pos), "%d/%d", sel_ + 1, n);
  gfx::textAA(g, pos, w - 5.f, s.h - 6.f, kFont, 0.42f, kInkDim, gfx::Align::Right, 0.8f);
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
    const float gz =
        gfx::fitZoom(tiles_[i].glyph.c_str(), kBoldFont, half * 1.3f, half * 1.1f, 0.75f);
    gfx::textAA(g, tiles_[i].glyph.c_str(), x, kTileCy, kBoldFont, gz,
                focused ? gfx::kBlack : accent, gfx::Align::Center, focused ? 1.f : a);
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
    const float lz = gfx::fitZoom(tiles_[i].name.c_str(), kFont, s.w - 24.f, 20.f, 0.62f);
    gfx::textAA(g, tiles_[i].name.c_str(), cx, kLabelCy, kFont, lz, kInk, gfx::Align::Center, a);
  }

  char pos[12];
  snprintf(pos, sizeof(pos), "%d/%d", sel_ + 1, n);
  gfx::textAA(g, pos, s.w - 4.f, s.h - 7.f, kFont, 0.42f, kInkDim, gfx::Align::Right, 0.8f);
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

  const Rgb accent = settings.accent();
  gfx::clearScreen(s);
  drawStatusBar(g, s, accent);

  if (!tiles_.empty()) {
    if (listMode) {
      drawList(g, s, accent);
    } else {
      drawCarousel(g, s, accent);
    }
  }

  dirty_ = moving;
  return true;
}

}  // namespace hyper
