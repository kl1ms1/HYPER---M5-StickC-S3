#include "ListView.h"

#include <stdio.h>

#include "../core/Settings.h"

namespace hyper {
namespace {

using gfx::kInk;
using gfx::kInkDim;
using gfx::Rgb;

constexpr float kListTop = gfx::kHeaderH;
constexpr float kRowH = gfx::kUiRowH;
constexpr float kPad = gfx::kUiPad;
constexpr float kScrollEase = 0.3f;
constexpr float kScrollBarW = 3.f;
constexpr float kIconSize = 17.f;
constexpr float kIconCol = 24.f;   // ширина колонки под значок

// Полоски уровня сигнала справа от строки.
constexpr int kBarCount = 4;
constexpr float kBarW = 3.f, kBarGap = 2.f;
constexpr float kBarsW = kBarCount * kBarW + (kBarCount - 1) * kBarGap;

const lgfx::IFont* const kFont = gfx::kUiFont;
constexpr float kZoom = gfx::kUiZoom;
constexpr float kRightZoom = 0.56f;

void drawBars(gfx::Surface s, float right, float cy, int level, Rgb on, Rgb off, float offAlpha) {
  for (int i = 0; i < kBarCount; ++i) {
    const float h = 5.f + i * 2.5f;
    const float x = right - kBarsW + i * (kBarW + kBarGap);
    const bool lit = i < level;
    gfx::fillRoundRect(s, x, cy + 5.f - h, x + kBarW - 1.f, cy + 4.f, 0.f, lit ? on : off,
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
  }
  pending_ = 0;
  if (count > 0 && sel_ >= count) sel_ = count - 1;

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
  const bool scrollable = count > kVisibleRows;

  // Позиция в списке — в шапке, рядом с пометкой экрана.
  char head[24];
  if (scrollable) {
    snprintf(head, sizeof(head), "%s%s%d/%d", badge ? badge : "", (badge && *badge) ? "  " : "",
             sel_ + 1, count);
  } else {
    snprintf(head, sizeof(head), "%s", badge ? badge : "");
  }

  gfx::clearScreen(s);
  gfx::header(g, s, title, head, accent);

  if (count <= 0) {
    if (emptyText && *emptyText)
      gfx::textAA(g, emptyText, w * 0.5f, (kListTop + s.h) * 0.5f, kFont, kZoom, kInkDim);
    dirty_ = moving;
    return true;
  }

  // Строки внутри рамки экрана; справа место под тонкую полосу прокрутки.
  const float rowLeft = 4.f;
  const float rowRight = scrollable ? w - kScrollBarW - 7.f : w - 5.f;

  // Только целые строки; сколько ещё есть — видно по полосе прокрутки.
  const int first = std::max(0, int(floorf(scroll_)));
  const int last = std::min(count - 1, first + kVisibleRows);
  for (int i = first; i <= last; ++i) {
    const float top = kListTop + (float(i) - scroll_) * kRowH;
    const float cy = top + kRowH * 0.5f;
    if (top < kListTop - 0.5f || top + kRowH > s.h + 1.f) continue;

    const bool sel = (i == sel_);
    const ListRow r = fn(ctx, i);
    // Выбранная строка — заливка акцентом, текст на ней чёрный.
    if (sel) gfx::selectRow(s, rowLeft, top + 1.f, rowRight, top + kRowH - 2.f, accent);
    const Rgb selCol = gfx::selInk(accent);
    const Rgb textCol = sel ? selCol : kInk;
    const Rgb sideCol = sel ? selCol : (r.accentRight ? kInk : kInkDim);

    float right = rowRight - kPad + 1.f;
    if (r.bars >= 0) {
      drawBars(s, right, cy, r.bars, sel ? selCol : accent, sel ? selCol : kInkDim, 0.3f);
      right -= kBarsW + 7.f;
    }
    if (r.right && *r.right) {
      gfx::textAA(g, r.right, right, cy, kFont, kRightZoom, sideCol, gfx::Align::Right,
                  sel ? 1.f : 0.8f);
      right -= gfx::textWidth(r.right, kFont, kRightZoom) + 8.f;
    }

    float left = kPad + 3.f;
    if (r.icon != Icon::None) {
      icons::draw(s, r.icon, left + kIconSize * 0.5f, cy, kIconSize, sel ? selCol : kInkDim);
      left += kIconCol;
    }

    // Подпись не должна залезать на правую часть строки.
    const float room = right - left;
    const float z = gfx::fitZoom(r.left, kFont, room, 24.f, kZoom);
    gfx::textAA(g, r.left, left, cy, kFont, z, textCol, gfx::Align::Left, sel ? 1.f : 0.8f);
  }

  // Полоса прокрутки: дорожка и ползунок длиной в видимую часть списка.
  if (scrollable) {
    const float x1 = w - 5.f, x0 = x1 - kScrollBarW + 1.f;
    const float y0 = kListTop + 2.f, y1 = s.h - 6.f;
    if (gfx::theme().pixelFont) {
      // Как на Flipper: пунктирная дорожка, ползунок — сплошной брусок.
      for (float y = y0; y <= y1; y += 3.f)
        gfx::fillRoundRect(s, x0 + 1.f, y, x0 + 1.f, y, 0.f, kInk, 1.f);
    } else {
      gfx::fillRoundRect(s, x0 + 1.f, y0, x1 - 1.f, y1, 0.5f, kInkDim, 0.3f);
    }
    const float len = (y1 - y0) * float(kVisibleRows) / float(count);
    const float maxTop = float(count - kVisibleRows);
    const float pos = y0 + (y1 - y0 - len) * gfx::clamp01(scroll_ / maxTop);
    gfx::fillRoundRect(s, x0, pos, x1, pos + len, gfx::theme().pixelFont ? 0.f : 1.5f, accent,
                       1.f);
  }

  dirty_ = moving;
  return true;
}

}  // namespace hyper
