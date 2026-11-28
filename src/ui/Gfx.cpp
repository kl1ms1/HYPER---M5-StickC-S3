#include "Gfx.h"

namespace hyper {
namespace gfx {
namespace {

// Знаковое расстояние до скруглённого прямоугольника с полуразмерами hx, hy.
inline float sdRoundRect(float px, float py, float hx, float hy, float r) {
  const float qx = fabsf(px) - (hx - r), qy = fabsf(py) - (hy - r);
  const float ax = fmaxf(qx, 0.f), ay = fmaxf(qy, 0.f);
  return sqrtf(ax * ax + ay * ay) + fminf(fmaxf(qx, qy), 0.f) - r;
}

// Пиксельная тема: фигуры без сглаживания, как на монохромном экране.
bool gPixel = false;

// Покрытие пикселя: 1 внутри, 0 снаружи, по краю — плавный переход в 1 px.
inline float coverage(float sd) { return gPixel ? (sd < 0.f ? 1.f : 0.f) : clamp01(0.5f - sd); }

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

Rgb kBg = {0, 0, 0};
Rgb kInk = rgb(0xE6ECF2);
Rgb kInkDim = rgb(0x707880);

namespace {
const lgfx::IFont* uiRegular = nullptr;  // замена шрифта интерфейса (настройка Font)
const lgfx::IFont* uiBold = nullptr;
bool uiPixel = false;
Theme current = {"Astra", 0x000000, 0xE6ECF2, 0x707880, 0x33FF77, SelStyle::Outline,
                 true, false, false, false, 0, false, 0};
}  // namespace

void setUiFonts(const lgfx::IFont* regular, const lgfx::IFont* bold, bool pixel) {
  uiRegular = regular;
  uiBold = bold;
  uiPixel = pixel;
}

void setTheme(const Theme& t, Rgb accent) {
  current = t;
  gPixel = t.pixelFont;
  kBg = rgb(t.bg);
  kInk = rgb(t.ink);
  kInkDim = rgb(t.dim);
  (void)accent;
}

const Theme& theme() { return current; }

Rgb selInk(Rgb accent) { return current.sel == SelStyle::Fill ? kBg : accent; }

void clearScreen(Surface s) {
  if (!s) return;
  const int n = s.w * s.h;
  uint16_t c;
  storePx(&c, pack565(kBg));
  for (int i = 0; i < n; ++i) s.px[i] = c;
}

void highlightRow(Surface s, float w, float y0, float y1, Rgb accent) {
  fillRoundRect(s, 0.f, y0, w - 1.f, y1, 0.f, accent, 1.f);
}

void selectRow(Surface s, float x0, float y0, float x1, float y1, Rgb accent) {
  if (current.sel == SelStyle::Fill) {
    fillRoundRect(s, x0, y0, x1, y1, current.pixelFont ? 3.f : 4.f, accent, 1.f);
    return;
  }
  fillRoundRect(s, x0, y0, x1, y1, 4.f, accent, 0.12f);
  strokeRoundRect(s, x0, y0, x1, y1, 4.f, 1.2f, accent, 1.f);
}

void frame(Surface s, Rgb accent) {
  if (!s || !current.frame) return;
  strokeRoundRect(s, 0.f, 0.f, s.w - 1.f, s.h - 1.f, 7.f, 1.f, accent, 0.75f);
}

void divider(Surface s, float w, float y, Rgb col, float alpha) {
  fillRoundRect(s, 0.f, y, w - 1.f, y, 0.f, col, alpha);
}

const lgfx::IFont* const kUiFont = &fonts::FreeSans12pt7b;
const lgfx::IFont* const kUiBoldFont = &fonts::FreeSansBold12pt7b;

void header(M5Canvas& g, Surface s, const char* title, const char* badge, Rgb accent) {
  if (!s) return;
  const float w = float(s.w);
  const float cy = kHeaderH * 0.5f + 1.f;
  frame(s, accent);
  const bool hasBadge = badge && *badge;
  if (current.centerTitle && !hasBadge) {
    textAA(g, title, w * 0.5f, cy, kUiBoldFont, kUiTitleZoom, accent, Align::Center);
  } else {
    textAA(g, title, kUiPad + 3.f, cy, kUiBoldFont, kUiTitleZoom, accent, Align::Left);
  }
  if (hasBadge) textAA(g, badge, w - kUiPad - 3.f, cy, kUiFont, 0.48f, kInkDim, Align::Right);
  if (current.rule) divider(s, w, kHeaderH - 1.f, kInk, 0.9f);
}

void hint(M5Canvas& g, Surface s, const char* text) {
  if (!s || !text || !*text) return;
  textAA(g, text, s.w * 0.5f, s.h - 8.f, kUiFont, 0.46f, mix(kBg, kInkDim, 0.95f),
         Align::Center);
}

void fillCircle(Surface s, float cx, float cy, float r, Rgb col, float alpha) {
  if (!s || alpha <= 0.01f || r <= 0.f) return;
  const Box b = clip(s, boxAround(cx, cy, r + 1.f, r + 1.f));
  for (int y = b.y0; y <= b.y1; ++y) {
    uint16_t* row = s.row(y);
    const float dy = y + 0.5f - cy;
    for (int x = b.x0; x <= b.x1; ++x) {
      const float dx = x + 0.5f - cx;
      const float c = coverage(sqrtf(dx * dx + dy * dy) - r);
      if (c > 0.f) blendPx(&row[x], col, c * alpha);
    }
  }
}

void strokeCircle(Surface s, float cx, float cy, float r, float width, Rgb col, float alpha) {
  if (!s || alpha <= 0.01f || r <= 0.f) return;
  const float hw = width * 0.5f;
  const Box b = clip(s, boxAround(cx, cy, r + hw + 1.f, r + hw + 1.f));
  for (int y = b.y0; y <= b.y1; ++y) {
    uint16_t* row = s.row(y);
    const float dy = y + 0.5f - cy;
    for (int x = b.x0; x <= b.x1; ++x) {
      const float dx = x + 0.5f - cx;
      const float c = coverage(fabsf(sqrtf(dx * dx + dy * dy) - r) - hw);
      if (c > 0.f) blendPx(&row[x], col, c * alpha);
    }
  }
}

void line(Surface s, float x0, float y0, float x1, float y1, float width, Rgb col, float alpha) {
  if (!s || alpha <= 0.01f) return;
  const float hw = width * 0.5f;
  const Box b = clip(s, {int(floorf(std::min(x0, x1) - hw - 1.f)), int(floorf(std::min(y0, y1) - hw - 1.f)),
                         int(ceilf(std::max(x0, x1) + hw + 1.f)), int(ceilf(std::max(y0, y1) + hw + 1.f))});
  const float bx = x1 - x0, by = y1 - y0;
  const float bb = bx * bx + by * by;
  const float inv = bb > 1e-6f ? 1.f / bb : 0.f;
  for (int y = b.y0; y <= b.y1; ++y) {
    uint16_t* row = s.row(y);
    const float py = y + 0.5f - y0;
    for (int x = b.x0; x <= b.x1; ++x) {
      const float px = x + 0.5f - x0;
      const float h = clamp01((px * bx + py * by) * inv);
      const float dx = px - bx * h, dy = py - by * h;
      const float c = coverage(sqrtf(dx * dx + dy * dy) - hw);
      if (c > 0.f) blendPx(&row[x], col, c * alpha);
    }
  }
}

void arc(Surface s, float cx, float cy, float r, float width, float a0, float a1, Rgb col,
         float alpha) {
  if (!s || alpha <= 0.01f || r <= 0.f || a1 <= a0) return;
  constexpr float kTwoPi = 6.2831853f;
  const float span = fminf(a1 - a0, kTwoPi);
  const float hw = width * 0.5f;
  const float e0x = cx + r * cosf(a0), e0y = cy + r * sinf(a0);
  const float e1x = cx + r * cosf(a0 + span), e1y = cy + r * sinf(a0 + span);
  const Box b = clip(s, boxAround(cx, cy, r + hw + 1.f, r + hw + 1.f));
  for (int y = b.y0; y <= b.y1; ++y) {
    uint16_t* row = s.row(y);
    const float dy = y + 0.5f - cy;
    for (int x = b.x0; x <= b.x1; ++x) {
      const float dx = x + 0.5f - cx;
      float t = atan2f(dy, dx) - a0;
      while (t < 0.f) t += kTwoPi;
      while (t >= kTwoPi) t -= kTwoPi;
      float d;
      if (t <= span) {
        d = fabsf(sqrtf(dx * dx + dy * dy) - r) - hw;
      } else {
        // За пределами дуги — расстояние до ближайшего скруглённого конца.
        const float ax = x + 0.5f - e0x, ay = y + 0.5f - e0y;
        const float bx = x + 0.5f - e1x, by = y + 0.5f - e1y;
        d = sqrtf(fminf(ax * ax + ay * ay, bx * bx + by * by)) - hw;
      }
      const float c = coverage(d);
      if (c > 0.f) blendPx(&row[x], col, c * alpha);
    }
  }
}

void fillTriangle(Surface s, float x0, float y0, float x1, float y1, float x2, float y2, Rgb col,
                  float alpha) {
  if (!s || alpha <= 0.01f) return;
  // Вершины по часовой стрелке (в экранных координатах), чтобы нормали рёбер
  // смотрели наружу.
  if ((x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0) < 0.f) {
    std::swap(x1, x2);
    std::swap(y1, y2);
  }
  const float vx[3] = {x0, x1, x2}, vy[3] = {y0, y1, y2};
  float nx[3], ny[3], nc[3];
  for (int i = 0; i < 3; ++i) {
    const int j = (i + 1) % 3;
    const float ex = vx[j] - vx[i], ey = vy[j] - vy[i];
    const float len = sqrtf(ex * ex + ey * ey);
    if (len < 1e-4f) return;
    nx[i] = ey / len;
    ny[i] = -ex / len;
    nc[i] = -(nx[i] * vx[i] + ny[i] * vy[i]);
  }
  const Box b = clip(s, {int(floorf(std::min({x0, x1, x2}) - 1.f)), int(floorf(std::min({y0, y1, y2}) - 1.f)),
                         int(ceilf(std::max({x0, x1, x2}) + 1.f)), int(ceilf(std::max({y0, y1, y2}) + 1.f))});
  for (int y = b.y0; y <= b.y1; ++y) {
    uint16_t* row = s.row(y);
    const float py = y + 0.5f;
    for (int x = b.x0; x <= b.x1; ++x) {
      const float px = x + 0.5f;
      float d = -1e9f;
      for (int i = 0; i < 3; ++i) d = fmaxf(d, nx[i] * px + ny[i] * py + nc[i]);
      const float c = coverage(d);
      if (c > 0.f) blendPx(&row[x], col, c * alpha);
    }
  }
}

void fillQuad(Surface s, const float xs[4], const float ys[4], Rgb col, float alpha) {
  if (!s || alpha <= 0.01f) return;
  // Направление обхода: нормали рёбер должны смотреть наружу.
  float area = 0.f;
  for (int i = 0; i < 4; ++i) {
    const int j = (i + 1) % 4;
    area += xs[i] * ys[j] - xs[j] * ys[i];
  }
  const float sgn = area >= 0.f ? 1.f : -1.f;
  float nx[4], ny[4], nc[4];
  for (int i = 0; i < 4; ++i) {
    const int j = (i + 1) % 4;
    const float ex = xs[j] - xs[i], ey = ys[j] - ys[i];
    const float len = sqrtf(ex * ex + ey * ey);
    if (len < 1e-4f) {
      nx[i] = ny[i] = 0.f;
      nc[i] = -1e9f;  // вырожденное ребро ничего не отсекает
      continue;
    }
    nx[i] = sgn * ey / len;
    ny[i] = -sgn * ex / len;
    nc[i] = -(nx[i] * xs[i] + ny[i] * ys[i]);
  }
  const Box b = clip(s, {int(floorf(std::min({xs[0], xs[1], xs[2], xs[3]}) - 1.f)),
                         int(floorf(std::min({ys[0], ys[1], ys[2], ys[3]}) - 1.f)),
                         int(ceilf(std::max({xs[0], xs[1], xs[2], xs[3]}) + 1.f)),
                         int(ceilf(std::max({ys[0], ys[1], ys[2], ys[3]}) + 1.f))});
  for (int y = b.y0; y <= b.y1; ++y) {
    uint16_t* row = s.row(y);
    const float py = y + 0.5f;
    for (int x = b.x0; x <= b.x1; ++x) {
      const float px = x + 0.5f;
      float d = -1e9f;
      for (int i = 0; i < 4; ++i) d = fmaxf(d, nx[i] * px + ny[i] * py + nc[i]);
      const float c = coverage(d);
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

// Какой шрифт и масштаб рисовать на самом деле. Моноширинный 6x8 всегда
// рисуется в целое число раз, без сглаживания — так он остаётся пиксельным.
// В пиксельной теме им же заменяются все остальные шрифты: размер подбирается
// по высоте исходного шрифта.
struct Resolved {
  const lgfx::IFont* font;
  float zoom;
  bool pixel;
};
const lgfx::IFont* const kPixelFont = &fonts::Font0;

Resolved resolve(const lgfx::IFont* font, float zoom) {
  if (font == kPixelFont) return {font, fmaxf(1.f, floorf(zoom + 0.01f)), true};
  const bool isUi = font == kUiFont || font == kUiBoldFont;
  if (current.pixelFont || (isUi && uiPixel)) {
    const float h = float(metrics(font).fontHeight());
    return {kPixelFont, fmaxf(1.f, floorf(zoom * h / 8.f + 0.45f)), true};
  }
  const lgfx::IFont* sub = font == kUiBoldFont ? uiBold : (font == kUiFont ? uiRegular : nullptr);
  if (sub && sub != font) {
    // Другой шрифт другой высоты: масштаб подгоняем, чтобы строки не прыгали.
    const float k = float(metrics(font).fontHeight()) / float(metrics(sub).fontHeight());
    return {sub, zoom * k, false};
  }
  return {font, zoom, false};
}
}  // namespace

float textWidth(const char* text, const lgfx::IFont* font, float zoom) {
  if (!text || !*text) return 0.f;
  const Resolved r = resolve(font, zoom);
  return metrics(r.font).textWidth(text) * r.zoom;
}

float textHeight(const lgfx::IFont* font, float zoom) {
  const Resolved r = resolve(font, zoom);
  return metrics(r.font).fontHeight() * r.zoom;
}

float fitZoom(const char* text, const lgfx::IFont* font, float maxW, float maxH, float maxZoom) {
  const float w = textWidth(text, font, maxZoom), h = textHeight(font, maxZoom);
  if (w <= 0.f || h <= 0.f) return maxZoom;
  return maxZoom * fminf(1.f, fminf(maxW / w, maxH / h));
}

void textAA(M5Canvas& dst, const char* text, float x, float y, const lgfx::IFont* font, float zoom,
            Rgb col, Align align, float alpha) {
  if (!text || !*text || zoom <= 0.01f || alpha <= 0.01f) return;

  const Resolved r = resolve(font, zoom);
  if (r.pixel) {
    // Пиксельный шрифт — как есть, без сглаживания; прозрачность заменяем
    // смешиванием с цветом фона.
    dst.setFont(r.font);
    dst.setTextSize(r.zoom);
    dst.setTextColor(pack565(alpha >= 0.99f ? col : mix(kBg, col, alpha)));
    dst.setTextDatum(align == Align::Left    ? middle_left
                     : align == Align::Right ? middle_right
                                             : middle_center);
    dst.drawString(text, int(lroundf(x)), int(lroundf(y)));
    dst.setTextSize(1);
    return;
  }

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
