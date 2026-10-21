#include "ListView.h"

#include "../core/Settings.h"

namespace hyper {
namespace {

using gfx::kInk;
using gfx::kInkDim;
using gfx::Rgb;

constexpr float kTitleCy = 9.f;
constexpr float kSepY = 18.f;
constexpr float kListTop = 19.f;
constexpr float kRowH = 21.f;
constexpr float kPad = 7.f;
constexpr float kScrollEase = 0.3f;

// Полоски уровня сигнала справа от строки.
constexpr int kBarCount = 4;
constexpr float kBarW = 3.f, kBarGap = 2.f;
constexpr float kBarsW = kBarCount * kBarW + (kBarCount - 1) * kBarGap;

const lgfx::IFont* const kFont = &fonts::FreeSans12pt7b;
const lgfx::IFont* const kBoldFont = &fonts::FreeSansBold12pt7b;
constexpr float kZoom = 0.56f;
constexpr float kTitleZoom = 0.5f;

void drawBars(gfx::Surface s, float right, float cy, int level, Rgb on, Rgb off, float offAlpha) {
  for (int i = 0; i < kBarCount; ++i) {
    const float h = 4.f + i * 2.f;
    const float x = right - kBarsW + i * (kBarW + kBarGap);
    const bool lit = i < level;
    gfx::fillRoundRect(s, x, cy + 4.f - h, x + kBarW - 1.f, cy + 3.f, 0.f, lit ? on : off,
                       lit ? 1.f : offAlpha);
  }
}

}  // namespace

void ListView::clampTo(int count) {
  if (count <= 0) {
    sel_ = 0;
    return;
  }
  if (sel_ >= count) {
    sel_ = count - 1;
    dirty_ = true;
  }
}

bool ListView::advance(int count) {
  const uint32_t now = lgfx::millis();
  const uint32_t dt = lastFrame_ ? std::min<uint32_t>(now - lastFrame_, 100) : 16;
  lastFrame_ = now;

  // Нажатия применяем здесь: только теперь известна длина списка.
  if (pending_ && count > 0) {
    sel_ = (sel_ + pending_ % count + count) % count;
    pending_ = 0;
  } else if (pending_) {
    pending_ = 0;
  }

  // Держим выбранную строку второй сверху, пока хватает списка.
  const int maxTop = std::max(0, count - kVisibleRows);
  const float target = float(std::min(std::max(sel_ - 1, 0), maxTop));
  const float delta = target - scroll_;
  if (fabsf(delta) < 0.004f) {
    scroll_ = target;
    return false;
  }
  scroll_ += delta * gfx::clamp01(kScrollEase * dt / 16.f);
  return true;
}

bool ListView::draw(M5Canvas& g, const char* title, const char* badge, int count, RowFn fn,
                    void* ctx, const char* emptyText) {
  const bool moving = advance(count);
  if (!dirty_ && !moving) return false;
  gfx::Surface s = gfx::surfaceOf(g);
  if (!s) return false;

  const Rgb accent = settings.accent();
  const float w = float(s.w);

  gfx::clearScreen(s);
  gfx::textAA(g, title, kPad, kTitleCy, kBoldFont, kTitleZoom, accent, gfx::Align::Left);
  if (badge && *badge)
    gfx::textAA(g, badge, w - kPad, kTitleCy, kFont, kTitleZoom, kInkDim, gfx::Align::Right);
  gfx::divider(s, w, kSepY, kInkDim, 0.35f);

  if (count <= 0) {
    if (emptyText && *emptyText)
      gfx::textAA(g, emptyText, w * 0.5f, (kListTop + s.h) * 0.5f, kFont, kZoom, kInkDim);
    dirty_ = moving;
    return true;
  }

  // Только целые строки; сколько ещё есть — покажет счётчик внизу.
  const int first = std::max(0, int(floorf(scroll_)));
  const int last = std::min(count - 1, first + kVisibleRows - 1);
  for (int i = first; i <= last; ++i) {
    const float cy = kListTop + (float(i) - scroll_) * kRowH + kRowH * 0.5f;
    const float top = cy - kRowH * 0.5f;
    if (top < kSepY + 0.5f || top > s.h) continue;

    const bool sel = (i == sel_);
    const ListRow r = fn(ctx, i);
    // Выбранная строка — заливка акцентом, текст на ней чёрный.
    if (sel) gfx::highlightRow(s, w, top, top + kRowH - 2.f, accent);
    const Rgb textCol = sel ? gfx::kBlack : kInk;
    const Rgb sideCol = sel ? gfx::kBlack : kInkDim;

    float right = w - kPad;
    if (r.bars >= 0) {
      drawBars(s, right, cy, r.bars, sel ? gfx::kBlack : accent, sideCol, sel ? 0.35f : 0.3f);
      right -= kBarsW + 7.f;
    }
    if (r.right && *r.right)
      gfx::textAA(g, r.right, right, cy, kFont, kZoom, sideCol, gfx::Align::Right,
                  sel ? 0.8f : 0.85f);

    // Подпись не должна залезать на правую часть строки.
    const float room = right - kPad - 6.f;
    const float z = gfx::fitZoom(r.left, kFont, room, 20.f, kZoom);
    gfx::textAA(g, r.left, kPad, cy, kFont, z, textCol, gfx::Align::Left, sel ? 1.f : 0.85f);
  }

  if (count > kVisibleRows) {
    char pos[12];
    snprintf(pos, sizeof(pos), "%d/%d", sel_ + 1, count);
    gfx::textAA(g, pos, w - 5.f, s.h - 6.f, kFont, 0.42f, kInkDim, gfx::Align::Right, 0.8f);
  }

  dirty_ = moving;
  return true;
}

}  // namespace hyper
