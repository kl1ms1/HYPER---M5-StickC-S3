#include "Desktop.h"

#include <math.h>
#include <string.h>

namespace hyper {
namespace desktop {
namespace {

using gfx::Rgb;

constexpr float kPi = 3.14159265f;

void bubble(M5Canvas& g, gfx::Surface s, float x, float y, const char* text) {
  const float tw = gfx::textWidth(text, &fonts::Font0, 2.f);
  gfx::fillRoundRect(s, x, y - 12.f, x + tw + 14.f, y + 12.f, 0.f, gfx::kBg, 1.f);
  gfx::strokeRoundRect(s, x, y - 12.f, x + tw + 14.f, y + 12.f, 0.f, 2.f, gfx::kInk, 1.f);
  gfx::fillTriangle(s, x, y + 3.f, x, y + 11.f, x - 8.f, y + 11.f, gfx::kInk, 1.f);
  gfx::textAA(g, text, x + 8.f, y + 1.f, &fonts::Font0, 2.f, gfx::kInk, gfx::Align::Left);
}

void zzz(M5Canvas& g, float x, float y, uint32_t t) {
  const int ph = int((t / 400) % 3);
  gfx::textAA(g, "z", x, y + 8.f - ph * 3.f, &fonts::Font0, 2.f, gfx::kInk, gfx::Align::Left);
  gfx::textAA(g, "Z", x + 14.f, y - 4.f - ph * 3.f, &fonts::Font0, 3.f, gfx::kInk,
              gfx::Align::Left);
}

void stars(gfx::Surface s, uint32_t t) {
  const float pos[5][2] = {{150.f, 32.f}, {196.f, 44.f}, {176.f, 27.f}, {214.f, 31.f}, {128.f, 40.f}};
  for (int i = 0; i < 5; ++i) {
    if ((t / 500 + i) % 4 == 0) continue;
    const float x = pos[i][0], y = pos[i][1];
    gfx::fillRoundRect(s, x - 1.f, y, x + 1.f, y, 0.f, gfx::kInk, 1.f);
    gfx::fillRoundRect(s, x, y - 1.f, x, y + 1.f, 0.f, gfx::kInk, 1.f);
  }
}

// ---------------------------------------------------------------------------
// Дельфин
// ---------------------------------------------------------------------------

// Дельфин собран из простых фигур: туловище — цепочка кругов вдоль
// изогнутого хребта, «лоб», клюв, спинной плавник, хвост и грудной плавник.
// В пиксельной теме фигуры рисуются без сглаживания и сами становятся
// пиксель-артом; ещё дельфина можно наклонять (прыжок) и отражать.
struct Pose {
  float x, y;        // центр на экране
  float scale;
  float tilt;        // радианы, + — нос вниз
  bool flip;         // плывёт влево
  bool finUp;        // машет грудным плавником
  bool eyeClosed;    // спит
};

void dolphinShape(gfx::Surface s, const Pose& p) {
  const float ct = cosf(p.tilt), st = sinf(p.tilt), k = p.scale, fx = p.flip ? -1.f : 1.f;
  auto tx = [&](float x, float y) { return p.x + fx * (x * ct - y * st) * k; };
  auto ty = [&](float x, float y) { return p.y + (x * st + y * ct) * k; };
  const Rgb ink = gfx::kInk, bg = gfx::kBg;
  auto circle = [&](float x, float y, float r, Rgb c) { gfx::fillCircle(s, tx(x, y), ty(x, y), r * k, c, 1.f); };
  auto tri = [&](float x0, float y0, float x1, float y1, float x2, float y2) {
    gfx::fillTriangle(s, tx(x0, y0), ty(x0, y0), tx(x1, y1), ty(x1, y1), tx(x2, y2), ty(x2, y2), ink, 1.f);
  };

  // Хвост и спинной плавник — под туловищем.
  tri(-30.f, -1.f, -42.f, -10.f, -36.f, 0.f);
  tri(-30.f, 1.f, -42.f, 10.f, -36.f, 0.f);
  tri(-8.f, -8.f, 4.f, -9.f, -10.f, -21.f);
  // Туловище: толще у головы, тоньше к хвосту, хребет чуть выгнут.
  for (float x = -32.f; x <= 16.f; x += 1.5f) {
    const float u = (x + 32.f) / 48.f;               // 0 — хвост, 1 — голова
    const float r = 2.f + 8.5f * sinf(u * 2.6f) * (u < 0.85f ? 1.f : 1.f);
    const float y = -2.f * sinf(u * 3.1416f);
    circle(x, y, r, ink);
  }
  circle(17.f, -1.f, 8.f, ink);                       // «лоб»
  gfx::line(s, tx(22.f, 3.f), ty(22.f, 3.f), tx(33.f, 4.f), ty(33.f, 4.f), 6.f * k, ink, 1.f);  // клюв
  // Грудной плавник: прижат или поднят (машет).
  if (p.finUp) {
    tri(2.f, 4.f, 10.f, 4.f, 14.f, -10.f);
  } else {
    tri(2.f, 6.f, 10.f, 6.f, -2.f, 15.f);
  }
  // Глаз и рот — цветом фона, «вырезаны» в силуэте.
  if (p.eyeClosed) {
    gfx::line(s, tx(17.5f, -2.f), ty(17.5f, -2.f), tx(21.5f, -2.f), ty(21.5f, -2.f), 1.2f * k, bg, 1.f);
  } else {
    circle(19.5f, -2.5f, 1.7f, bg);
  }
  gfx::line(s, tx(24.f, 4.5f), ty(24.f, 4.5f), tx(31.f, 5.f), ty(31.f, 5.f), 1.f * k, bg, 1.f);
}

constexpr float kWaterY = 104.f;

float waterAt(float x, uint32_t t) { return kWaterY + 2.5f * sinf(x * 0.06f + t * 0.004f); }

void water(gfx::Surface s, uint32_t t) {
  for (int x = 2; x < s.w - 2; x += 2) {
    const float y = waterAt(float(x), t);
    gfx::fillRoundRect(s, float(x), y, x + 1.f, y + 1.f, 0.f, gfx::kInk, 1.f);
  }
  // Рябь под поверхностью — редкий пунктир.
  for (int row = 0; row < 3; ++row)
    for (int x = (row * 7 + int(t / 120)) % 14; x < s.w - 4; x += 14) {
      const float y = kWaterY + 10.f + row * 8.f;
      gfx::fillRoundRect(s, float(x), y, x + 4.f, y, 0.f, gfx::kInk, 1.f);
    }
}

void bubbles(gfx::Surface s, float x, float y, uint32_t t) {
  for (int i = 0; i < 3; ++i) {
    const float ph = fmodf(t / 900.f + i * 0.33f, 1.f);
    const float by = y - ph * 26.f, bx = x + 4.f * sinf(ph * 6.f + i);
    gfx::strokeCircle(s, bx, by, 1.5f + i * 0.6f, 1.f, gfx::kInk, 1.f);
  }
}

void dolphin(M5Canvas& g, gfx::Surface s, uint32_t t, bool asleep) {
  constexpr float kHalf = 40.f;  // полдлины дельфина на экране
  if (asleep) {
    // Спит на воде, покачиваясь, глаз закрыт.
    const float x = 110.f;
    const Pose p{x, waterAt(x, t) - 6.f + sinf(t * 0.002f) * 1.5f, 1.f, 0.05f * sinf(t * 0.0015f),
                 false, false, true};
    dolphinShape(s, p);
    water(s, t);
    zzz(g, x + 30.f, p.y - 34.f, t);
    return;
  }
  stars(s, t);
  const uint32_t scene = (t / 9000) % 3;
  const uint32_t st = t % 9000;  // время внутри сцены
  if (scene == 0) {
    // Плывёт туда-сюда, качаясь на волнах, за ним пузыри.
    const float ph = st / 9000.f;
    const bool back = ph > 0.5f;
    const float k = back ? (1.f - ph) * 2.f : ph * 2.f;
    const float x = kHalf + 6.f + (s.w - 2.f * kHalf - 12.f) * k;
    const Pose p{x, waterAt(x, t) - 5.f + 2.f * sinf(t * 0.006f), 1.f, 0.08f * sinf(t * 0.006f),
                 back, false, false};
    dolphinShape(s, p);
    water(s, t);
    bubbles(s, back ? x + kHalf + 6.f : x - kHalf - 6.f, kWaterY + 10.f, t);
  } else if (scene == 1) {
    // Прыжок дугой из воды и обратно; нос смотрит по направлению полёта.
    const float ph = fmodf(st / 3000.f, 1.f);
    const float x = 40.f + 160.f * ph;
    const float hgt = 62.f;
    const float y = kWaterY - hgt * sinf(ph * kPi);
    const float slope = -hgt * kPi * cosf(ph * kPi) / 160.f;  // dy/dx
    water(s, t);
    dolphinShape(s, Pose{x, y, 0.9f, atanf(slope), false, false, false});
    if (ph < 0.12f || ph > 0.88f) {
      const float sx = ph < 0.5f ? 40.f : 200.f;
      for (int i = -2; i <= 2; ++i)
        gfx::fillCircle(s, sx + i * 7.f, kWaterY - 6.f - (2 - abs(i)) * 5.f, 2.f, gfx::kInk, 1.f);
    }
  } else {
    // Высунулся из воды, машет плавником и болтает.
    const bool up = (st / 300) % 2 == 0;
    const float x = 64.f;
    const Pose p{x, waterAt(x, t) - 10.f, 1.f, -0.25f, false, up, false};
    dolphinShape(s, p);
    water(s, t);
    static const char* const kSay[] = {"hi!", "Astra OS", "OK = menu", "splash!"};
    bubble(g, s, x + 52.f, 50.f, kSay[(t / 27000) % 4]);
  }
}

// ---------------------------------------------------------------------------
// Кот
// ---------------------------------------------------------------------------

const char* const kCat[] = {
    "..#......#..", ".#.#....#.#.", ".#..####..#.", "#..........#", "#..e....e..#",
    "#....##....#", ".#........#.", "..########..", "..#......#..", ".#........#.",
    ".#........#.", ".#..#..#..#.", "..##.##.##..",
};
constexpr int kCatRows = sizeof(kCat) / sizeof(*kCat);
const int8_t kTail[3][6][2] = {
    {{12, 11}, {13, 10}, {14, 9}, {15, 8}, {15, 7}, {14, 6}},
    {{12, 11}, {13, 11}, {14, 10}, {15, 9}, {16, 8}, {16, 7}},
    {{12, 11}, {13, 11}, {14, 11}, {15, 10}, {16, 10}, {17, 9}},
};
constexpr float kCatCell = 4.f;
constexpr float kCatX = 34.f, kCatY = 52.f;

void catCell(gfx::Surface s, int cx, int cy) {
  const float x = kCatX + cx * kCatCell, y = kCatY + cy * kCatCell;
  gfx::fillRoundRect(s, x, y, x + kCatCell - 1.f, y + kCatCell - 1.f, 0.f, gfx::kInk, 1.f);
}

void cat(M5Canvas& g, gfx::Surface s, uint32_t t, bool asleep) {
  const float ground = kCatY + kCatRows * kCatCell + 2.f;
  for (float x = 4.f; x < s.w - 4.f; x += 6.f)
    gfx::fillRoundRect(s, x, ground, x + 2.f, ground + 1.f, 0.f, gfx::kInk, 1.f);
  stars(s, t);
  const bool blink = asleep || (t % 3200) < 160;
  for (int r = 0; r < kCatRows; ++r)
    for (int c = 0; kCat[r][c]; ++c) {
      if (kCat[r][c] == '#') catCell(s, c, r);
      if (kCat[r][c] == 'e') catCell(s, c, r + (blink ? 1 : 0));
    }
  const int tail = asleep ? 0 : int((t / 350) % 4 == 3 ? 1 : (t / 350) % 4 % 3);
  for (const auto& p : kTail[tail]) catCell(s, p[0], p[1]);
  if (asleep) {
    zzz(g, 104.f, 46.f, t);
  } else {
    static const char* const kQuips[] = {"hi!", "Astra OS", "OK = menu", "meow", "scan?"};
    bubble(g, s, 104.f, 46.f, kQuips[(t / 4000) % 5]);
  }
}

}  // namespace

void draw(M5Canvas& g, gfx::Surface s, uint32_t t, bool asleep, Settings::Mascot mascot) {
  if (mascot == Settings::Mascot::Cat) {
    cat(g, s, t, asleep);
  } else {
    dolphin(g, s, t, asleep);
  }
}

}  // namespace desktop
}  // namespace hyper
