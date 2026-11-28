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
constexpr float kBigIconCy = 64.f;
constexpr float kBigIconSize = 50.f;
constexpr float kBigNameCy = 110.f;
constexpr float kSlide = 170.f;           // сдвиг при перелистывании, точек

// Карусель: квадратные плитки без скруглений и свечения.
constexpr float kTileCy = 62.f;
constexpr float kTileHalf = 26.f;
constexpr float kSpacing = 62.f;
constexpr float kLabelCy = 106.f;
constexpr int kVisible = 2;

constexpr float kScrollEase = 0.3f;

const lgfx::IFont* const kFont = &fonts::FreeSans12pt7b;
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

  // Минимум, как в Bruce: время слева, батарейка справа, без линий и подписей.
  if (!clock_.empty())
    gfx::textAA(g, clock_.c_str(), kTagX, cy, kFont, kStatusZoom, kInkDim, gfx::Align::Left);
  if (batt_ >= 0) drawBattery(s, s.w - kTagX, cy, accent);
  if (gfx::theme().rule) gfx::divider(s, float(s.w), kStatusH, kInk, 0.9f);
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
    if (sel) gfx::selectRow(s, 4.f, top + 1.f, w - 5.f, top + kRowH - 2.f, accent);

    const Rgb selCol = gfx::selInk(accent);
    icons::draw(s, t.icon, kTagX + 12.f, cy, 19.f, sel ? selCol : kInkDim);
    const float nameX = kTagX + kIconColW + 2.f;
    const float lz = gfx::fitZoom(t.name.c_str(), kFont, w - nameX - 40.f, 24.f, kRowZoom);
    gfx::textAA(g, t.name.c_str(), nameX, cy, kFont, lz, sel ? selCol : kInk,
                gfx::Align::Left, sel ? 1.f : 0.8f);
  }
}

// Bruce: одна крупная иконка по центру в рамке, под ней название, по бокам
// стрелки, внизу точки-страницы. При перелистывании иконки уезжают вбок.
void HomeScreen::drawIcons(M5Canvas& g, gfx::Surface s, Rgb accent) {
  const int n = (int)tiles_.size();
  const float w = float(s.w), cx = w * 0.5f;

  // Тонкая рамка и тонкие шевроны по бокам — больше ничего.
  if (gfx::theme().frame)
    gfx::strokeRoundRect(s, 2.f, kStatusH + 1.f, w - 3.f, s.h - 3.f, 8.f, 1.f, accent, 0.75f);
  const float ay = kBigIconCy;
  gfx::line(s, 17.f, ay - 7.f, 11.f, ay, 1.6f, kInkDim, 0.9f);
  gfx::line(s, 11.f, ay, 17.f, ay + 7.f, 1.6f, kInkDim, 0.9f);
  gfx::line(s, w - 18.f, ay - 7.f, w - 12.f, ay, 1.6f, kInkDim, 0.9f);
  gfx::line(s, w - 12.f, ay, w - 18.f, ay + 7.f, 1.6f, kInkDim, 0.9f);

  for (int i = 0; i < n; ++i) {
    float d = float(i) - scroll_;
    if (d > n * 0.5f) d -= n;
    if (d < -n * 0.5f) d += n;
    if (fabsf(d) > 1.f) continue;
    const float a = gfx::clamp01(1.f - fabsf(d) * 1.1f);
    const float x = cx + d * kSlide;
    icons::draw(s, tiles_[i].icon, x, kBigIconCy, kBigIconSize, accent, a);
    const char* name = tiles_[i].name.c_str();
    const float z = gfx::fitZoom(name, kFont, w - 60.f, 24.f, 0.7f);
    gfx::textAA(g, name, x, kBigNameCy, kFont, z, kInk, gfx::Align::Center, a);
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
      gfx::selectRow(s, x - half, y0, x + half, y1, accent);
    } else {
      gfx::strokeRoundRect(s, x - half, y0, x + half, y1, 6.f, 1.f, accent, 0.4f * a);
    }
    icons::draw(s, tiles_[i].icon, x, kTileCy, half * 1.3f,
                focused ? gfx::selInk(accent) : kInkDim, focused ? 1.f : a);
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
    const float lz = gfx::fitZoom(tiles_[i].name.c_str(), kFont, s.w - 24.f, 26.f, 0.7f);
    gfx::textAA(g, tiles_[i].name.c_str(), cx, kLabelCy, kFont, lz, kInk, gfx::Align::Center, a);
  }

}

// ---------------------------------------------------------------------------
// Рабочий стол в духе Flipper: статус-бар, пиксельный кот и подпись. Кот свой,
// нарисован здесь же по клеточкам: моргает, машет хвостом, а если долго не
// трогать стик — засыпает.
// ---------------------------------------------------------------------------

namespace {

// '#' — закрашено, 'e' — глаз (закрывается при моргании и во сне).
const char* const kCat[] = {
    "..#......#..",
    ".#.#....#.#.",
    ".#..####..#.",
    "#..........#",
    "#..e....e..#",
    "#....##....#",
    ".#........#.",
    "..########..",
    "..#......#..",
    ".#........#.",
    ".#........#.",
    ".#..#..#..#.",
    "..##.##.##..",
};
constexpr int kCatRows = sizeof(kCat) / sizeof(*kCat);
// Хвост: три положения, рисуются справа от кота (x, y в клетках).
const int8_t kTail[3][6][2] = {
    {{12, 11}, {13, 10}, {14, 9}, {15, 8}, {15, 7}, {14, 6}},
    {{12, 11}, {13, 11}, {14, 10}, {15, 9}, {16, 8}, {16, 7}},
    {{12, 11}, {13, 11}, {14, 11}, {15, 10}, {16, 10}, {17, 9}},
};
constexpr float kCell = 4.f;   // сторона клетки на экране
constexpr float kCatX = 34.f, kCatY = 52.f;

void cell(gfx::Surface s, float x, float y, int cx, int cy, Rgb c) {
  gfx::fillRoundRect(s, x + cx * kCell, y + cy * kCell, x + cx * kCell + kCell - 1.f,
                     y + cy * kCell + kCell - 1.f, 0.f, c, 1.f);
}

const char* const kQuips[] = {"hi!", "Astra OS", "OK = menu", "meow", "scan?"};

}  // namespace

bool HomeScreen::onDesktop() const { return gfx::theme().desktop && desktop_; }

void HomeScreen::open() {
  if (onDesktop()) {
    desktop_ = false;
    transition_ = true;
    dirty_ = true;
    return;
  }
  if (inRange() && tiles_[sel_].onOpen) tiles_[sel_].onOpen();
}

void HomeScreen::back() {
  if (gfx::theme().desktop && !desktop_) {
    desktop_ = true;
    transition_ = true;
    dirty_ = true;
  }
}

void HomeScreen::drawDesktop(M5Canvas& g, gfx::Surface s, Rgb accent) {
  const uint32_t now = lgfx::millis();
  const bool asleep = now - lastActivity_ > 20000;
  const float w = float(s.w);

  // Земля — пунктир, звёзды мигают по очереди.
  for (float x = 4.f; x < w - 4.f; x += 6.f)
    gfx::fillRoundRect(s, x, kCatY + kCatRows * kCell + 2.f, x + 2.f,
                       kCatY + kCatRows * kCell + 3.f, 0.f, gfx::kInk, 1.f);
  const float stars[4][2] = {{150.f, 34.f}, {196.f, 46.f}, {176.f, 28.f}, {214.f, 32.f}};
  for (int i = 0; i < 4; ++i) {
    if ((now / 500 + i) % 4 == 0) continue;
    const float x = stars[i][0], y = stars[i][1];
    gfx::fillRoundRect(s, x - 1.f, y, x + 1.f, y, 0.f, gfx::kInk, 1.f);
    gfx::fillRoundRect(s, x, y - 1.f, x, y + 1.f, 0.f, gfx::kInk, 1.f);
  }

  // Кот.
  const bool blink = asleep || (now % 3200) < 160;
  for (int r = 0; r < kCatRows; ++r)
    for (int c = 0; kCat[r][c]; ++c) {
      const char ch = kCat[r][c];
      if (ch == '#') cell(s, kCatX, kCatY, c, r, gfx::kInk);
      if (ch == 'e') cell(s, kCatX, kCatY, c, r + (blink ? 1 : 0), gfx::kInk);
    }
  const int tail = asleep ? 0 : int((now / 350) % 4 == 3 ? 1 : (now / 350) % 4 % 3);
  for (const auto& p : kTail[tail]) cell(s, kCatX, kCatY, p[0], p[1], gfx::kInk);

  // Пузырь с репликой или «z Z» во сне.
  const float bx = 104.f, by = 46.f;
  if (asleep) {
    const int phase = int((now / 400) % 3);
    gfx::textAA(g, "z", bx, by + 8.f - phase * 3.f, &fonts::Font0, 2.f, gfx::kInk, gfx::Align::Left);
    gfx::textAA(g, "Z", bx + 14.f, by - 4.f - phase * 3.f, &fonts::Font0, 3.f, gfx::kInk,
                gfx::Align::Left);
  } else {
    const char* q = kQuips[(now / 4000) % (sizeof(kQuips) / sizeof(*kQuips))];
    const float tw = gfx::textWidth(q, &fonts::Font0, 2.f);
    gfx::strokeRoundRect(s, bx, by - 12.f, bx + tw + 14.f, by + 12.f, 0.f, 2.f, gfx::kInk, 1.f);
    gfx::fillTriangle(s, bx, by + 3.f, bx, by + 11.f, bx - 8.f, by + 11.f, gfx::kInk, 1.f);
    gfx::textAA(g, q, bx + 8.f, by + 1.f, &fonts::Font0, 2.f, gfx::kInk, gfx::Align::Left);
  }
  (void)accent;
}

bool HomeScreen::render(M5Canvas& g) {
  if (onDesktop()) {
    // Рабочий стол живёт своей анимацией: 8 кадров в секунду хватает.
    const uint32_t now = lgfx::millis();
    if (!dirty_ && now - lastAnim_ < 125) return false;
    lastAnim_ = now;
    dirty_ = false;
    gfx::Surface s = gfx::surfaceOf(g);
    if (!s) return false;
    const Rgb accent = settings.accent();
    gfx::clearScreen(s);
    drawStatusBar(g, s, accent);
    drawDesktop(g, s, accent);
    return true;
  }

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
