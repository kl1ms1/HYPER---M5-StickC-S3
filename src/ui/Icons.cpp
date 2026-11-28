#include "Icons.h"

namespace hyper {
namespace icons {
namespace {

constexpr float kPi = 3.14159265f;

using gfx::Rgb;
using gfx::Surface;

void wifi(Surface s, float cx, float cy, float u, float w, Rgb c, float a) {
  const float by = cy + 0.34f * u;  // точка, из которой расходятся волны
  for (int i = 0; i < 3; ++i)
    gfx::arc(s, cx, by, (0.2f + 0.22f * i) * u, w, -0.75f * kPi, -0.25f * kPi, c, a);
  gfx::fillCircle(s, cx, by, 0.075f * u, c, a);
}

void bluetooth(Surface s, float cx, float cy, float u, float w, Rgb c, float a) {
  const float top = cy - 0.44f * u, bot = cy + 0.44f * u;
  const float rx = cx + 0.22f * u, lx = cx - 0.22f * u;
  const float uy = cy - 0.22f * u, ly = cy + 0.22f * u;
  gfx::line(s, cx, top, cx, bot, w, c, a);
  gfx::line(s, cx, top, rx, uy, w, c, a);
  gfx::line(s, rx, uy, lx, ly, w, c, a);
  gfx::line(s, cx, bot, rx, ly, w, c, a);
  gfx::line(s, rx, ly, lx, uy, w, c, a);
}

void infrared(Surface s, float cx, float cy, float u, float w, Rgb c, float a) {
  // Пульт и волны над ним.
  gfx::strokeRoundRect(s, cx - 0.17f * u, cy - 0.06f * u, cx + 0.17f * u, cy + 0.46f * u,
                       0.07f * u, w, c, a);
  gfx::fillCircle(s, cx, cy + 0.08f * u, 0.06f * u, c, a);
  gfx::fillCircle(s, cx - 0.06f * u, cy + 0.24f * u, 0.035f * u, c, a);
  gfx::fillCircle(s, cx + 0.06f * u, cy + 0.24f * u, 0.035f * u, c, a);
  gfx::fillCircle(s, cx - 0.06f * u, cy + 0.34f * u, 0.035f * u, c, a);
  gfx::fillCircle(s, cx + 0.06f * u, cy + 0.34f * u, 0.035f * u, c, a);
  const float wy = cy - 0.1f * u;
  gfx::arc(s, cx, wy, 0.16f * u, w, -0.75f * kPi, -0.25f * kPi, c, a);
  gfx::arc(s, cx, wy, 0.32f * u, w, -0.75f * kPi, -0.25f * kPi, c, a);
}

void tools(Surface s, float cx, float cy, float u, float w, Rgb c, float a) {
  // Гаечный ключ: ручка по диагонали и разомкнутое кольцо на конце.
  const float hx = cx + 0.15f * u, hy = cy - 0.15f * u;
  gfx::line(s, cx - 0.32f * u, cy + 0.32f * u, hx - 0.08f * u, hy + 0.08f * u, w * 1.7f, c, a);
  const float gap = -0.25f * kPi;  // вырез смотрит вверх-вправо
  gfx::arc(s, hx, hy, 0.15f * u, w * 1.5f, gap + 0.75f, gap + 2.f * kPi - 0.75f, c, a);
}

void chip(Surface s, float cx, float cy, float u, float w, Rgb c, float a) {
  const float h = 0.25f * u;
  gfx::strokeRoundRect(s, cx - h, cy - h, cx + h, cy + h, 0.05f * u, w, c, a);
  gfx::fillRoundRect(s, cx - 0.1f * u, cy - 0.1f * u, cx + 0.1f * u, cy + 0.1f * u, 0.02f * u, c,
                     a);
  const float pin0 = h + w * 0.5f, pin1 = 0.42f * u, pw = w * 0.85f;
  for (int i = -1; i <= 1; ++i) {
    const float o = i * 0.13f * u;
    gfx::line(s, cx + o, cy - pin0, cx + o, cy - pin1, pw, c, a);
    gfx::line(s, cx + o, cy + pin0, cx + o, cy + pin1, pw, c, a);
    gfx::line(s, cx - pin0, cy + o, cx - pin1, cy + o, pw, c, a);
    gfx::line(s, cx + pin0, cy + o, cx + pin1, cy + o, pw, c, a);
  }
}

void gear(Surface s, float cx, float cy, float u, float w, Rgb c, float a) {
  (void)w;
  // Кольцо с зубцами; отверстие в центре — просто пустота, поэтому значок
  // одинаково выглядит и на чёрном, и на подсвеченной строке.
  gfx::strokeCircle(s, cx, cy, 0.22f * u, 0.15f * u, c, a);
  for (int i = 0; i < 8; ++i) {
    const float ang = i * kPi * 0.25f;
    const float ca = cosf(ang), sa = sinf(ang);
    gfx::line(s, cx + ca * 0.27f * u, cy + sa * 0.27f * u, cx + ca * 0.38f * u,
              cy + sa * 0.38f * u, 0.14f * u, c, a);
  }
}

void clock(Surface s, float cx, float cy, float u, float w, Rgb c, float a) {
  gfx::strokeCircle(s, cx, cy, 0.38f * u, w, c, a);
  gfx::line(s, cx, cy, cx, cy - 0.25f * u, w, c, a);
  gfx::line(s, cx, cy, cx + 0.17f * u, cy + 0.05f * u, w, c, a);
  gfx::fillCircle(s, cx, cy, w * 0.8f, c, a);
}

void power(Surface s, float cx, float cy, float u, float w, Rgb c, float a) {
  const float top = -0.5f * kPi;
  gfx::arc(s, cx, cy + 0.04f * u, 0.32f * u, w * 1.2f, top + 0.65f, top + 2.f * kPi - 0.65f, c,
           a);
  gfx::line(s, cx, cy - 0.42f * u, cx, cy - 0.06f * u, w * 1.2f, c, a);
}

void apps(Surface s, float cx, float cy, float u, float w, Rgb c, float a) {
  const float h = 0.15f * u, g = 0.06f * u;
  for (int i = 0; i < 4; ++i) {
    const float x = cx + (i % 2 ? g + h : -g - h), y = cy + (i / 2 ? g + h : -g - h);
    if (i == 3) {
      gfx::strokeRoundRect(s, x - h, y - h, x + h, y + h, 0.06f * u, w, c, a);
    } else {
      gfx::fillRoundRect(s, x - h, y - h, x + h, y + h, 0.06f * u, c, a);
    }
  }
}

void keyboard(Surface s, float cx, float cy, float u, float w, Rgb c, float a) {
  gfx::strokeRoundRect(s, cx - 0.42f * u, cy - 0.24f * u, cx + 0.42f * u, cy + 0.24f * u,
                       0.06f * u, w, c, a);
  const float k = 0.07f * u;
  for (int r = 0; r < 2; ++r)
    for (int i = 0; i < 5; ++i) {
      const float x = cx + (i - 2) * 0.15f * u, y = cy + (r ? 0.f : -0.12f * u);
      gfx::fillRoundRect(s, x - k * 0.5f, y - k * 0.5f, x + k * 0.5f, y + k * 0.5f, 0.f, c, a);
    }
  gfx::fillRoundRect(s, cx - 0.22f * u, cy + 0.1f * u, cx + 0.22f * u, cy + 0.15f * u, 0.f, c, a);
}

void star(Surface s, float cx, float cy, float u, float, Rgb c, float a) {
  // Четырёхлучевая звезда — знак Astra.
  const float l = 0.44f * u, h = 0.12f * u;
  gfx::fillTriangle(s, cx, cy - l, cx - h, cy, cx + h, cy, c, a);
  gfx::fillTriangle(s, cx, cy + l, cx - h, cy, cx + h, cy, c, a);
  gfx::fillTriangle(s, cx - l, cy, cx, cy - h, cx, cy + h, c, a);
  gfx::fillTriangle(s, cx + l, cy, cx, cy - h, cx, cy + h, c, a);
}

void mic(Surface s, float cx, float cy, float u, float w, Rgb c, float a) {
  gfx::fillRoundRect(s, cx - 0.12f * u, cy - 0.42f * u, cx + 0.12f * u, cy + 0.08f * u,
                     0.12f * u, c, a);
  gfx::arc(s, cx, cy - 0.04f * u, 0.22f * u, w, 0.f, kPi, c, a);
  gfx::line(s, cx, cy + 0.18f * u, cx, cy + 0.36f * u, w, c, a);
  gfx::line(s, cx - 0.16f * u, cy + 0.38f * u, cx + 0.16f * u, cy + 0.38f * u, w, c, a);
}

void cube(Surface s, float cx, float cy, float u, float w, Rgb c, float a) {
  const float d = 0.14f * u, h = 0.24f * u;
  const float fx = cx - d * 0.5f, fy = cy + d * 0.5f;  // передняя грань
  gfx::strokeRoundRect(s, fx - h, fy - h, fx + h, fy + h, 0.f, w, c, a);
  gfx::line(s, fx - h, fy - h, fx - h + d, fy - h - d, w, c, a);
  gfx::line(s, fx + h, fy - h, fx + h + d, fy - h - d, w, c, a);
  gfx::line(s, fx + h, fy + h, fx + h + d, fy + h - d, w, c, a);
  gfx::line(s, fx - h + d, fy - h - d, fx + h + d, fy - h - d, w, c, a);
  gfx::line(s, fx + h + d, fy - h - d, fx + h + d, fy + h - d, w, c, a);
}

}  // namespace

void draw(gfx::Surface s, Icon icon, float cx, float cy, float size, gfx::Rgb col, float alpha) {
  if (!s || size < 4.f || alpha <= 0.01f) return;
  const float w = std::max(1.4f, size * 0.085f);  // толщина линий растёт с размером
  switch (icon) {
    case Icon::Wifi:      wifi(s, cx, cy, size, w, col, alpha); break;
    case Icon::Bluetooth: bluetooth(s, cx, cy, size, w, col, alpha); break;
    case Icon::Infrared:  infrared(s, cx, cy, size, w, col, alpha); break;
    case Icon::Tools:     tools(s, cx, cy, size, w, col, alpha); break;
    case Icon::System:    chip(s, cx, cy, size, w, col, alpha); break;
    case Icon::Settings:  gear(s, cx, cy, size, w, col, alpha); break;
    case Icon::Clock:     clock(s, cx, cy, size, w, col, alpha); break;
    case Icon::Power:     power(s, cx, cy, size, w, col, alpha); break;
    case Icon::Apps:      apps(s, cx, cy, size, w, col, alpha); break;
    case Icon::Keyboard:  keyboard(s, cx, cy, size, w, col, alpha); break;
    case Icon::Star:      star(s, cx, cy, size, w, col, alpha); break;
    case Icon::Mic:       mic(s, cx, cy, size, w, col, alpha); break;
    case Icon::Cube:      cube(s, cx, cy, size, w, col, alpha); break;
    case Icon::None:      break;
  }
}

}  // namespace icons
}  // namespace hyper
