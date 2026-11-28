#include "HomeScreen.h"

#include "../core/Settings.h"
#include "Desktop.h"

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
constexpr float kIconColW = 30.f;         // колонка значков в режиме Rows

// Вид «Icons»: одна крупная иконка в рамке, как в Bruce.
constexpr float kBigIconCy = 64.f;
constexpr float kBigIconSize = 50.f;
constexpr float kBigNameCy = 110.f;
constexpr float kSlide = 170.f;           // сдвиг при перелистывании, точек

constexpr float kScrollEase = 0.3f;

const lgfx::IFont* const kFont = gfx::kUiFont;
constexpr float kRowZoom = gfx::kUiZoom;
constexpr float kStatusZoom = 0.56f;

}  // namespace

void HomeScreen::setClock(const char* hhmm) {
  const char* v = hhmm ? hhmm : "";
  if (clock_ != v) {
    clock_ = v;
    dirty_ = true;
  }
}

bool HomeScreen::onDesktop() const { return settings.desktop() && desktop_; }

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
  if (settings.desktop() && !desktop_) {
    desktop_ = true;
    transition_ = true;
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

// В режиме строк едет не лента, а окно видимых строк: держим выбранную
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
  // Время слева, батарейка справа, перед ней значок радио, если оно включено.
  const uint8_t clock = onDesktop() ? settings.deskClock() : 1;
  if (clock && !clock_.empty()) {
    std::string text = clock_;
    if (clock == 2 && !date_.empty()) text += "  " + date_;
    gfx::textAA(g, text.c_str(), kTagX, cy, kFont, kStatusZoom, kInkDim, gfx::Align::Left);
  }
  float right = s.w - kTagX;
  if (batt_ >= 0) {
    drawBattery(s, right, cy, accent);
    right -= 30.f;
  }
  if (radio_) icons::draw(s, Icon::Bluetooth, right, cy, 13.f, kInkDim);
  if (gfx::theme().rule) gfx::divider(s, float(s.w), kStatusH, kInk, 0.9f);
}

void HomeScreen::drawDesktop(M5Canvas& g, gfx::Surface s, Rgb accent) {
  (void)accent;
  const uint32_t now = lgfx::millis();
  const bool asleep = now - lastActivity_ > 20000;
  desktop::draw(g, s, uint32_t(now * settings.animSpeed()), asleep, settings.mascot());
}

// Строки: выбранная обведена или залита (как велит тема), значок и текст на
// ней — цветом выделения.
void HomeScreen::drawRows(M5Canvas& g, gfx::Surface s, Rgb accent) {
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
// стрелки. При перелистывании иконки уезжают вбок.
void HomeScreen::drawIcons(M5Canvas& g, gfx::Surface s, Rgb accent) {
  const int n = (int)tiles_.size();
  const float w = float(s.w), cx = w * 0.5f;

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

bool HomeScreen::render(M5Canvas& g) {
  const uint32_t now = lgfx::millis();
  if (onDesktop()) {
    // Рабочий стол живёт своей анимацией: 10 кадров в секунду хватает.
    if (!dirty_ && now - lastAnim_ < 100) return false;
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
  // Доводим обе прокрутки: при смене стиля второй вид уже на месте.
  const bool movingIcons = advanceScroll();
  const bool movingRows = advanceListScroll();
  const bool moving = style == Settings::Style::Rows    ? movingRows
                      : style == Settings::Style::Icons ? movingIcons
                                                        : false;
  // Часы в MNTM и PS4 — раз в минуту.
  if (now - lastMinute_ > 20000) {
    lastMinute_ = now;
    dirty_ = true;
  }
  if (!dirty_ && !moving) return false;
  gfx::Surface s = gfx::surfaceOf(g);
  if (!s) return false;  // холст не 16-битный — рисовать нечем

  const Rgb accent = settings.accent();
  gfx::clearScreen(s);

  if (!tiles_.empty()) {
    switch (style) {
      case Settings::Style::Icons:
        drawStatusBar(g, s, accent);
        drawIcons(g, s, accent);
        break;
      case Settings::Style::Rows:
        drawStatusBar(g, s, accent);
        drawRows(g, s, accent);
        break;
      case Settings::Style::List:      drawFzList(g, s, accent); break;
      case Settings::Style::Wii:       drawWii(g, s, accent); break;
      case Settings::Style::Dsi:       drawDsi(g, s, accent); break;
      case Settings::Style::Ps4:       drawPs4(g, s, accent); break;
      case Settings::Style::Vertical:  drawVertical(g, s, accent); break;
      case Settings::Style::C64:       drawC64(g, s, accent); break;
      case Settings::Style::Compact:   drawCompact(g, s, accent); break;
      case Settings::Style::Mntm:      drawMntm(g, s, accent); break;
      case Settings::Style::CoverFlow: drawCoverFlow(g, s, accent); break;
    }
  }

  dirty_ = moving;
  return true;
}

}  // namespace hyper
