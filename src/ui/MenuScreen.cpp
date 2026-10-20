#include "MenuScreen.h"

namespace hyper {
namespace {

using gfx::Rgb;
using gfx::rgb;

const Rgb kInk = rgb(0xEAF2FF);
const Rgb kInkDim = rgb(0x6C7A99);

// Разметка под экран 240x135 (ландшафт).
constexpr float kTitleCy = 15.f;
constexpr float kListTop = 32.f;
constexpr float kRowH = 31.f;       // высота строки
constexpr float kRowPad = 11.f;     // отступ текста от края строки
constexpr int kVisibleRows = 3;

constexpr float kScrollEase = 0.3f;

const lgfx::IFont* const kFont = &fonts::FreeSans12pt7b;
const lgfx::IFont* const kBoldFont = &fonts::FreeSansBold12pt7b;
constexpr float kZoom = 0.62f;

}  // namespace

bool MenuScreen::advanceScroll() {
  const uint32_t now = lgfx::millis();
  const uint32_t dt = lastFrame_ ? std::min<uint32_t>(now - lastFrame_, 100) : 16;
  lastFrame_ = now;

  // Список не кольцевой: держим выбранную строку в центре, насколько хватает
  // пунктов сверху и снизу.
  const float target = float(std::min(std::max(sel_, 1), kRows - 2));
  const float delta = target - scroll_;
  if (fabsf(delta) < 0.004f) {
    scroll_ = target;
    return false;
  }
  scroll_ += delta * gfx::clamp01(kScrollEase * dt / 16.f);
  return true;
}

void MenuScreen::onSelect() {
  if (isBack(sel_)) {
    requestExit();
    return;
  }
  settings.cycle(Opt(sel_));
  dirty_ = true;
}

bool MenuScreen::render(M5Canvas& g) {
  const bool moving = advanceScroll();
  if (!dirty_ && !moving) return false;
  gfx::Surface s = gfx::surfaceOf(g);
  if (!s) return false;

  const Rgb accent = settings.accent();
  const float w = float(s.w);

  // Фон чёрный, сверху заголовок и тонкая линия — как на главном экране.
  for (int i = 0, n = s.w * s.h; i < n; ++i) gfx::storePx(&s.px[i], 0);
  gfx::textAA(g, "Settings", kRowPad, kTitleCy, kBoldFont, kZoom, kInk, gfx::Align::Left);
  gfx::fillRoundRect(s, 0.f, 26.f, w - 1.f, 26.f, 0.f, kInkDim, 0.22f);

  const float listCy = kListTop + (kVisibleRows - 1) * kRowH * 0.5f + kRowH * 0.5f;
  for (int i = 0; i < kRows; ++i) {
    const float cy = listCy + (float(i) - scroll_) * kRowH;
    const float top = cy - kRowH * 0.5f;
    // Строку, которая залезла бы на заголовок, не рисуем вовсе; нижняя может
    // быть видна наполовину — так заметно, что список продолжается.
    if (top < 27.f || top > s.h) continue;

    const bool sel = (i == sel_);
    const float y0 = cy - kRowH * 0.5f + 1.f, y1 = cy + kRowH * 0.5f - 2.f;
    if (sel) {
      gfx::fillRoundRect(s, kRowPad - 5.f, y0, w - kRowPad + 4.f, y1, 7.f, accent, 0.16f);
      gfx::strokeRoundRect(s, kRowPad - 5.f, y0, w - kRowPad + 4.f, y1, 7.f, 1.2f, accent, 0.65f);
    }

    if (isBack(i)) {
      gfx::textAA(g, "Back", kRowPad, cy, sel ? kBoldFont : kFont, kZoom, sel ? accent : kInkDim,
                  gfx::Align::Left);
      continue;
    }

    const Opt o = Opt(i);
    gfx::textAA(g, optionDef(o).title, kRowPad, cy, sel ? kBoldFont : kFont, kZoom,
                sel ? kInk : kInkDim, gfx::Align::Left);
    gfx::textAA(g, settings.choiceName(o), w - kRowPad, cy, kBoldFont, kZoom,
                sel ? accent : kInkDim, gfx::Align::Right, sel ? 1.f : 0.8f);
  }

  dirty_ = moving;
  return true;
}

}  // namespace hyper
