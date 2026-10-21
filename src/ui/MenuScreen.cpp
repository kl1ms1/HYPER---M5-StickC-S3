#include "MenuScreen.h"

#include <stdio.h>

namespace hyper {
namespace {

using gfx::kInk;
using gfx::kInkDim;
using gfx::Rgb;

// Разметка под экран 240x135 (ландшафт).
constexpr float kListTop = gfx::kHeaderH;
constexpr float kRowH = gfx::kUiRowH;    // высота строки
constexpr float kRowPad = gfx::kUiPad;   // отступ текста от края строки
constexpr int kVisibleRows = 5;

constexpr float kScrollEase = 0.3f;

const lgfx::IFont* const kFont = gfx::kUiFont;
const lgfx::IFont* const kBoldFont = gfx::kUiBoldFont;
constexpr float kZoom = gfx::kUiZoom;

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

  // Фон чёрный, сверху общая шапка — как на всех экранах.
  gfx::clearScreen(s);
  gfx::header(g, s, "Settings", "", accent);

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
