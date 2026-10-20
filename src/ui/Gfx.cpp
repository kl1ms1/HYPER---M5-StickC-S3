#include "Gfx.h"

namespace hyper {
namespace gfx {
namespace {

// Суперэллипс |x/h|^4 + |y/h|^4 = 1 — форма иконки «как на айфоне»:
// скругление плавно переходит в прямую сторону, без видимого стыка дуги.
// Знаковое расстояние приближаем как f / |grad f| — этого хватает для
// покрытия пикселя, а степень 4 считается без powf.
inline float sdSquircle(float px, float py, float half) {
  const float u2 = (px * px) / (half * half);
  const float v2 = (py * py) / (half * half);
  const float f = u2 * u2 + v2 * v2 - 1.f;
  const float grad = (4.f / half) * sqrtf(u2 * u2 * u2 + v2 * v2 * v2);
  return f / fmaxf(grad, 1e-4f);  // < 0 внутри
}

// Знаковое расстояние до скруглённого прямоугольника с полуразмерами hx, hy.
inline float sdRoundRect(float px, float py, float hx, float hy, float r) {
  const float qx = fabsf(px) - (hx - r), qy = fabsf(py) - (hy - r);
  const float ax = fmaxf(qx, 0.f), ay = fmaxf(qy, 0.f);
  return sqrtf(ax * ax + ay * ay) + fminf(fmaxf(qx, qy), 0.f) - r;
}

// Покрытие пикселя: 1 внутри, 0 снаружи, по краю — плавный переход в 1 px.
inline float coverage(float sd) { return clamp01(0.5f - sd); }

constexpr int kTextPad = 3;    // поля вокруг глифов во временном спрайте
constexpr float kDirectZoom = 0.95f;  // ближе к 1 — рисуем шрифтом как есть
constexpr float kTextGamma = 0.72f;   // плотность штрихов после уменьшения

}  // namespace

Surface surfaceOf(M5Canvas& canvas) {
  if (canvas.getColorDepth() != 16) return {};
  auto* px = static_cast<uint16_t*>(canvas.getBuffer());
  if (!px) return {};
  return {px, canvas.width(), canvas.height()};
}

void fillSquircle(Surface s, float cx, float cy, float half, Rgb top, Rgb bottom, float alpha) {
  if (!s || half < 0.5f || alpha <= 0.01f) return;
  const Box b = clip(s, boxAround(cx, cy, half + 1.f, half + 1.f));
  const float inv = 0.5f / half;
  for (int y = b.y0; y <= b.y1; ++y) {
    uint16_t* row = s.row(y);
    const float py = y + 0.5f - cy;
    const Rgb col = mix(top, bottom, clamp01((py + half) * inv));
    for (int x = b.x0; x <= b.x1; ++x) {
      const float c = coverage(sdSquircle(x + 0.5f - cx, py, half));
      if (c > 0.f) blendPx(&row[x], col, c * alpha);
    }
  }
}

void strokeSquircle(Surface s, float cx, float cy, float half, float width, Rgb col, float alpha) {
  if (!s || half < 0.5f || alpha <= 0.01f) return;
  const float reach = half + width + 1.f;
  const Box b = clip(s, boxAround(cx, cy, reach, reach));
  const float hw = width * 0.5f;
  for (int y = b.y0; y <= b.y1; ++y) {
    uint16_t* row = s.row(y);
    const float py = y + 0.5f - cy;
    for (int x = b.x0; x <= b.x1; ++x) {
      const float c = coverage(fabsf(sdSquircle(x + 0.5f - cx, py, half)) - hw);
      if (c > 0.f) blendPx(&row[x], col, c * alpha);
    }
  }
}

void squircleShadow(Surface s, float cx, float cy, float half, float dy, float blur, float alpha) {
  if (!s || half < 0.5f || alpha <= 0.01f) return;
  const float reach = half + blur + 1.f;
  const Box b = clip(s, boxAround(cx, cy + dy, reach, reach));
  const float inv = 1.f / blur;
  for (int y = b.y0; y <= b.y1; ++y) {
    uint16_t* row = s.row(y);
    const float py = y + 0.5f - cy - dy;
    for (int x = b.x0; x <= b.x1; ++x) {
      const float sd = sdSquircle(x + 0.5f - cx, py, half);
      if (sd >= blur) continue;
      // Внутри тень максимальна, наружу спадает квадратично.
      const float k = sd <= 0.f ? 1.f : (1.f - sd * inv) * (1.f - sd * inv);
      mulPx(&row[x], 1.f - k * alpha);
    }
  }
}

void squircleGloss(Surface s, float cx, float cy, float half, float alpha) {
  if (!s || half < 0.5f || alpha <= 0.01f) return;
  const Box b = clip(s, boxAround(cx, cy, half + 1.f, half + 1.f));
  // Центр блика примерно там же, где в макете: circle at 32% 26%.
  const float gx = cx - half * 0.36f, gy = cy - half * 0.48f;
  const float gr = half * 0.62f, invGr = 1.f / gr;
  const Rgb white = {255, 255, 255};
  for (int y = b.y0; y <= b.y1; ++y) {
    uint16_t* row = s.row(y);
    const float py = y + 0.5f - cy;
    for (int x = b.x0; x <= b.x1; ++x) {
      const float inside = coverage(sdSquircle(x + 0.5f - cx, py, half));
      if (inside <= 0.f) continue;
      const float dx = (x + 0.5f - gx) * invGr, dy = (y + 0.5f - gy) * invGr;
      const float d2 = dx * dx + dy * dy;
      if (d2 >= 1.f) continue;
      const float k = (1.f - d2) * (1.f - d2);
      blendPx(&row[x], white, k * alpha * inside);
    }
  }
}

void radialGlow(Surface s, float cx, float cy, float rx, float ry, Rgb col, float alpha) {
  if (!s || alpha <= 0.01f || rx < 0.5f || ry < 0.5f) return;
  const Box b = clip(s, boxAround(cx, cy, rx, ry));
  const float irx = 1.f / rx, iry = 1.f / ry;
  for (int y = b.y0; y <= b.y1; ++y) {
    uint16_t* row = s.row(y);
    const float dy = (y + 0.5f - cy) * iry;
    for (int x = b.x0; x <= b.x1; ++x) {
      const float dx = (x + 0.5f - cx) * irx;
      const float d2 = dx * dx + dy * dy;
      if (d2 >= 1.f) continue;
      const float k = (1.f - d2) * (1.f - d2);
      addPx(&row[x], col, k * alpha);
    }
  }
}

void fillRoundRect(Surface s, float x0, float y0, float x1, float y1, float radius, Rgb col,
                   float alpha) {
  if (!s || alpha <= 0.01f || x1 < x0 || y1 < y0) return;
  const float cx = (x0 + x1 + 1.f) * 0.5f, cy = (y0 + y1 + 1.f) * 0.5f;
  const float hx = (x1 - x0 + 1.f) * 0.5f, hy = (y1 - y0 + 1.f) * 0.5f;
  const float r = fminf(radius, fminf(hx, hy));
  const Box b = clip(s, boxAround(cx, cy, hx + 1.f, hy + 1.f));
  for (int y = b.y0; y <= b.y1; ++y) {
    uint16_t* row = s.row(y);
    const float py = y + 0.5f - cy;
    for (int x = b.x0; x <= b.x1; ++x) {
      const float c = coverage(sdRoundRect(x + 0.5f - cx, py, hx, hy, r));
      if (c > 0.f) blendPx(&row[x], col, c * alpha);
    }
  }
}

void strokeRoundRect(Surface s, float x0, float y0, float x1, float y1, float radius, float width,
                     Rgb col, float alpha) {
  if (!s || alpha <= 0.01f || x1 < x0 || y1 < y0) return;
  const float cx = (x0 + x1 + 1.f) * 0.5f, cy = (y0 + y1 + 1.f) * 0.5f;
  const float hx = (x1 - x0 + 1.f) * 0.5f, hy = (y1 - y0 + 1.f) * 0.5f;
  const float r = fminf(radius, fminf(hx, hy));
  const float hw = width * 0.5f;
  const Box b = clip(s, boxAround(cx, cy, hx + width, hy + width));
  for (int y = b.y0; y <= b.y1; ++y) {
    uint16_t* row = s.row(y);
    const float py = y + 0.5f - cy;
    for (int x = b.x0; x <= b.x1; ++x) {
      const float c = coverage(fabsf(sdRoundRect(x + 0.5f - cx, py, hx, hy, r)) - hw);
      if (c > 0.f) blendPx(&row[x], col, c * alpha);
    }
  }
}

void darken(Surface s, float k) {
  if (!s) return;
  const int n = s.w * s.h;
  for (int i = 0; i < n; ++i) mulPx(&s.px[i], k);
}

// ---------------------------------------------------------------------------
// Текст
// ---------------------------------------------------------------------------

namespace {
// Пустой холст нужен только ради метрик шрифта — буфер не выделяется.
M5Canvas& metrics(const lgfx::IFont* font) {
  static M5Canvas probe;
  probe.setFont(font);
  return probe;
}
}  // namespace

float textWidth(const char* text, const lgfx::IFont* font, float zoom) {
  if (!text || !*text) return 0.f;
  return metrics(font).textWidth(text) * zoom;
}

float textHeight(const lgfx::IFont* font, float zoom) { return metrics(font).fontHeight() * zoom; }

float fitZoom(const char* text, const lgfx::IFont* font, float maxW, float maxH, float maxZoom) {
  const float w = textWidth(text, font, 1.f), h = textHeight(font, 1.f);
  if (w <= 0.f || h <= 0.f) return maxZoom;
  return fminf(maxZoom, fminf(maxW / w, maxH / h));
}

void textAA(M5Canvas& dst, const char* text, float x, float y, const lgfx::IFont* font, float zoom,
            Rgb col, Align align, float alpha) {
  if (!text || !*text || zoom <= 0.01f || alpha <= 0.01f) return;

  // Шрифт в натуральную величину и без прозрачности рисуем как есть — это и
  // быстрее, и резче любого пересчёта.
  if (zoom >= kDirectZoom && alpha >= 0.99f) {
    dst.setFont(font);
    dst.setTextColor(pack565(col));
    dst.setTextDatum(align == Align::Left    ? middle_left
                     : align == Align::Right ? middle_right
                                             : middle_center);
    dst.drawString(text, int(lroundf(x)), int(lroundf(y)));
    return;
  }

  Surface s = surfaceOf(dst);
  if (!s) return;

  // Глифы встроенных шрифтов одноцветные: пиксель либо есть, либо нет, отсюда
  // ступеньки на краях. Рисуем крупно, а потом считаем для каждой точки экрана
  // долю закрашенной площади — получается честное сглаживание.
  M5Canvas t;
  t.setColorDepth(16);
  t.setFont(font);
  const int sw = t.textWidth(text) + kTextPad * 2, sh = t.fontHeight() + kTextPad * 2;
  if (sw <= 0 || sh <= 0 || !t.createSprite(sw, sh)) return;

  t.setFont(font);
  t.fillSprite(0);
  t.setTextColor(TFT_WHITE);
  t.setTextDatum(middle_center);
  t.drawString(text, sw / 2, sh / 2);
  const uint16_t* mask = static_cast<const uint16_t*>(t.getBuffer());
  if (!mask) {
    t.deleteSprite();
    return;
  }

  // Размер и положение на экране.
  const float tw = sw * zoom, th = sh * zoom;
  const float inset = (sw * 0.5f - kTextPad) * zoom;
  float px = x;
  if (align == Align::Left) px = x + inset;
  if (align == Align::Right) px = x - inset;
  const float left = px - tw * 0.5f, top = y - th * 0.5f;

  const int x0 = std::max(0, int(floorf(left))), x1 = std::min(s.w - 1, int(ceilf(left + tw)));
  const int y0 = std::max(0, int(floorf(top))), y1 = std::min(s.h - 1, int(ceilf(top + th)));
  const float inv = 1.f / zoom;

  for (int py = y0; py <= y1; ++py) {
    const float sy0 = (py - top) * inv, sy1 = (py + 1 - top) * inv;
    if (sy1 <= 0.f || sy0 >= sh) continue;
    uint16_t* row = s.row(py);
    for (int pxi = x0; pxi <= x1; ++pxi) {
      const float sx0 = (pxi - left) * inv, sx1 = (pxi + 1 - left) * inv;
      if (sx1 <= 0.f || sx0 >= sw) continue;

      float covered = 0.f, total = 0.f;
      for (int sy = int(floorf(sy0)); float(sy) < sy1; ++sy) {
        const float wy = fminf(sy + 1.f, sy1) - fmaxf(float(sy), sy0);
        if (wy <= 0.f) continue;
        for (int sx = int(floorf(sx0)); float(sx) < sx1; ++sx) {
          const float wx = fminf(sx + 1.f, sx1) - fmaxf(float(sx), sx0);
          if (wx <= 0.f) continue;
          const float wgt = wx * wy;
          total += wgt;
          if (sy >= 0 && sy < sh && sx >= 0 && sx < sw && mask[sy * sw + sx]) covered += wgt;
        }
      }
      if (total <= 0.f || covered <= 0.f) continue;

      // Без поправки усреднение делает тонкие штрихи бледно-серыми, и текст
      // выглядит размытым; степень меньше единицы возвращает им плотность.
      const float a = powf(covered / total, kTextGamma);
      blendPx(&row[pxi], col, a * alpha);
    }
  }
  t.deleteSprite();
}

}  // namespace gfx
}  // namespace hyper
