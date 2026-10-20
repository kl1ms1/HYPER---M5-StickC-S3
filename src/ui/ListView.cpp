#include "ListView.h"

#include "../core/Settings.h"

namespace hyper {
namespace {

using gfx::Rgb;
using gfx::rgb;

const Rgb kInk = rgb(0xEAF2FF);
const Rgb kInkDim = rgb(0x6C7A99);

constexpr float kTitleCy = 14.f;
constexpr float kSepY = 26.f;
constexpr float kListTop = 28.f;
constexpr float kRowH = 26.f;
constexpr float kPad = 10.f;
constexpr float kScrollEase = 0.3f;

// Полоски уровня сигнала справа от строки.
constexpr int kBarCount = 4;
constexpr float kBarW = 3.f, kBarGap = 2.f;
constexpr float kBarsW = kBarCount * kBarW + (kBarCount - 1) * kBarGap;

const lgfx::IFont* const kFont = &fonts::FreeSans12pt7b;
const lgfx::IFont* const kBoldFont = &fonts::FreeSansBold12pt7b;
constexpr float kZoom = 0.58f;

void drawBars(gfx::Surface s, float right, float cy, int level, Rgb accent) {
  for (int i = 0; i < kBarCount; ++i) {
    const float h = 4.f + i * 2.5f;
    const float x = right - kBarsW + i * (kBarW + kBarGap);
    const bool on = i < level;
    gfx::fillRoundRect(s, x, cy + 5.f - h, x + kBarW - 1.f, cy + 4.f, 1.f, on ? accent : kInkDim,
                       on ? 1.f : 0.3f);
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

  for (int i = 0, n = s.w * s.h; i < n; ++i) gfx::storePx(&s.px[i], 0);
  gfx::textAA(g, title, kPad, kTitleCy, kBoldFont, kZoom, kInk, gfx::Align::Left);
  if (badge && *badge)
    gfx::textAA(g, badge, w - kPad, kTitleCy, kBoldFont, kZoom, accent, gfx::Align::Right);
  gfx::fillRoundRect(s, 0.f, kSepY, w - 1.f, kSepY, 0.f, kInkDim, 0.22f);

  if (count <= 0) {
    if (emptyText && *emptyText)
      gfx::textAA(g, emptyText, w * 0.5f, (kListTop + s.h) * 0.5f, kFont, kZoom, kInkDim);
    dirty_ = moving;
    return true;
  }

  const int first = std::max(0, int(floorf(scroll_)));
  const int last = std::min(count - 1, first + kVisibleRows);
  for (int i = first; i <= last; ++i) {
    const float cy = kListTop + (float(i) - scroll_) * kRowH + kRowH * 0.5f;
    const float top = cy - kRowH * 0.5f;
    if (top < kSepY + 0.5f || top > s.h) continue;

    const bool sel = (i == sel_);
    const ListRow r = fn(ctx, i);
    if (sel) {
      gfx::fillRoundRect(s, kPad - 5.f, top + 1.f, w - kPad + 4.f, cy + kRowH * 0.5f - 2.f, 6.f,
                         accent, 0.16f);
      gfx::strokeRoundRect(s, kPad - 5.f, top + 1.f, w - kPad + 4.f, cy + kRowH * 0.5f - 2.f, 6.f,
                           1.2f, accent, 0.6f);
    }

    float right = w - kPad;
    if (r.bars >= 0) {
      drawBars(s, right, cy, r.bars, sel ? accent : kInkDim);
      right -= kBarsW + 7.f;
    }
    if (r.right && *r.right)
      gfx::textAA(g, r.right, right, cy, kFont, kZoom, sel ? accent : kInkDim, gfx::Align::Right,
                  sel ? 1.f : 0.85f);

    // Подпись не должна залезать на правую часть строки.
    const float room = right - kPad - 6.f;
    const float z = gfx::fitZoom(r.left, kFont, room, 22.f, kZoom);
    gfx::textAA(g, r.left, kPad, cy, sel ? kBoldFont : kFont, z, sel ? kInk : kInkDim,
                gfx::Align::Left);
  }

  dirty_ = moving;
  return true;
}

}  // namespace hyper
