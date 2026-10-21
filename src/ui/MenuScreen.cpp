#include "MenuScreen.h"

#include <stdio.h>

namespace hyper {
namespace {

using gfx::kInk;
using gfx::kInkDim;
using gfx::Rgb;

// Разметка под экран 240x135 (ландшафт).
constexpr float kTitleCy = 9.f;
constexpr float kSepY = 18.f;
constexpr float kListTop = 19.f;
constexpr float kRowH = 21.f;       // высота строки
constexpr float kRowPad = 7.f;      // отступ текста от края строки
constexpr int kVisibleRows = 5;

constexpr float kScrollEase = 0.3f;

const lgfx::IFont* const kFont = &fonts::FreeSans12pt7b;
const lgfx::IFont* const kBoldFont = &fonts::FreeSansBold12pt7b;
constexpr float kZoom = 0.56f;
constexpr float kTitleZoom = 0.5f;

}  // namespace

bool MenuScreen::advanceScroll() {
  const uint32_t now = lgfx::millis();
  const uint32_t dt = lastFrame_ ? std::min<uint32_t>(now - lastFrame_, 100) : 16;
  lastFrame_ = now;

  // Список не кольцевой: держим выбранную строку второй сверху, пока хватает
  // пунктов снизу.
  const int maxTop = std::max(0, kRows - kVisibleRows);
  const float target = float(std::min(std::max(sel_ - 1, 0), maxTop));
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
  gfx::clearScreen(s);
  gfx::textAA(g, "Settings", kRowPad, kTitleCy, kBoldFont, kTitleZoom, accent, gfx::Align::Left);
  gfx::divider(s, w, kSepY, kInkDim, 0.35f);

  const int first = std::max(0, int(floorf(scroll_)));
  const int last = std::min(kRows - 1, first + kVisibleRows - 1);
  for (int i = first; i <= last; ++i) {
    const float top = kListTop + (float(i) - scroll_) * kRowH;
    const float cy = top + kRowH * 0.5f;
    // Строку, которая залезла бы на заголовок, не рисуем вовсе; нижняя может
    // быть видна наполовину — так заметно, что список продолжается.
    if (top < kListTop - 0.5f || top > s.h) continue;

    const bool sel = (i == sel_);
    if (sel) gfx::highlightRow(s, w, top, top + kRowH - 2.f, accent);
    const Rgb textCol = sel ? gfx::kBlack : kInk;
    const Rgb sideCol = sel ? gfx::kBlack : kInkDim;

    if (isBack(i)) {
      gfx::textAA(g, "Back", kRowPad, cy, kFont, kZoom, textCol, gfx::Align::Left,
                  sel ? 1.f : 0.85f);
      continue;
    }

    const Opt o = Opt(i);
    gfx::textAA(g, optionDef(o).title, kRowPad, cy, kFont, kZoom, textCol, gfx::Align::Left,
                sel ? 1.f : 0.85f);
    gfx::textAA(g, settings.choiceName(o), w - kRowPad, cy, kBoldFont, kZoom,
                sel ? gfx::kBlack : accent, gfx::Align::Right, sel ? 1.f : 0.9f);
  }

  if (kRows > kVisibleRows) {
    char pos[12];
    snprintf(pos, sizeof(pos), "%d/%d", sel_ + 1, kRows);
    gfx::textAA(g, pos, w - 5.f, s.h - 6.f, kFont, 0.42f, kInkDim, gfx::Align::Right, 0.8f);
  }

  dirty_ = moving;
  return true;
}

}  // namespace hyper
