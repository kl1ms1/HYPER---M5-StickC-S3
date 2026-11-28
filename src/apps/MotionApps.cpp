#include "MotionApps.h"

#include <math.h>
#include <stdio.h>

#include <algorithm>

#include "../core/Settings.h"

namespace hyper {
namespace {

constexpr float kPi = 3.14159265f;
constexpr float kDeg = kPi / 180.f;

struct V3 {
  float x, y, z;
};

const V3 kVerts[8] = {{-1, -1, -1}, {1, -1, -1}, {1, 1, -1}, {-1, 1, -1},
                      {-1, -1, 1},  {1, -1, 1},  {1, 1, 1},  {-1, 1, 1}};
const uint8_t kEdges[12][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6},
                               {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};

// Грани: вершины по кругу, цвет и подпись. Ось y на экране смотрит вниз,
// поэтому грань с y = -1 — верхняя (UP). z = -1 — ближняя к нам.
struct Face {
  uint8_t v[4];
  uint32_t color;
  const char* label;
};
const Face kFaces[6] = {
    {{0, 3, 2, 1}, 0xFF4848, "Z"},    {{4, 5, 6, 7}, 0xFF9A1F, "-Z"},
    {{0, 1, 5, 4}, 0xF2F2F2, "UP"},   {{2, 3, 7, 6}, 0xFFD21F, "DOWN"},
    {{1, 2, 6, 5}, 0x3D7BFF, "X"},    {{0, 4, 7, 3}, 0x33DD66, "-X"},
};

V3 rotate(V3 p, float pitch, float roll, float yaw) {
  // Вокруг вертикали (yaw), потом наклоны.
  float x = p.x * cosf(yaw) - p.z * sinf(yaw);
  float z = p.x * sinf(yaw) + p.z * cosf(yaw);
  float y = p.y;
  const float y2 = y * cosf(pitch) - z * sinf(pitch);
  const float z2 = y * sinf(pitch) + z * cosf(pitch);
  y = y2;
  z = z2;
  const float x3 = x * cosf(roll) - y * sinf(roll);
  const float y3 = x * sinf(roll) + y * cosf(roll);
  return {x3, y3, z};
}

float accelPitch(float ay, float az) { return atan2f(ay, az); }
float accelRoll(float ax, float ay, float az) { return atan2f(-ax, sqrtf(ay * ay + az * az)); }

}  // namespace

void CubeApp::onEnter() {
  hasImu_ = M5.Imu.isEnabled();
  last_ = lgfx::millis();
  yaw_ = 0.f;
  calibratedAt_ = 0;
}

void CubeApp::readSensors(uint32_t now) {
  if (hasImu_) {
    float gx = 0, gy = 0;
    M5.Imu.getAccel(&ax_, &ay_, &az_);
    M5.Imu.getGyro(&gx, &gy, &gz_);
    return;
  }
  // Эмулятор или нет датчика: изображаем, что стик плавно покачивают.
  const float t = now / 1000.f;
  const float p = 0.5f * sinf(t * 0.7f), r = 0.4f * sinf(t * 0.9f);
  ax_ = -sinf(r);
  ay_ = sinf(p) * cosf(r);
  az_ = cosf(p) * cosf(r);
  gz_ = 40.f;
}

void CubeApp::onSelect() {
  // Как держат сейчас — то и «ровно»; гироскоп в покое — это его дрейф.
  pitch0_ = accelPitch(ay_, az_);
  roll0_ = accelRoll(ax_, ay_, az_);
  if (hasImu_) gzBias_ = gz_;
  pitch_ = roll_ = yaw_ = 0.f;
  calibratedAt_ = lgfx::millis();
}

bool CubeApp::render(M5Canvas& g) {
  const uint32_t now = lgfx::millis();
  const float dt = std::min(0.1f, (now - last_) / 1000.f);
  last_ = now;
  readSensors(now);

  // Наклоны — из направления силы тяжести (со сглаживанием), поворот вокруг
  // вертикали — интеграл гироскопа без дрейфа.
  const float k = std::min(1.f, dt * 8.f);
  pitch_ += (accelPitch(ay_, az_) - pitch0_ - pitch_) * k;
  roll_ += (accelRoll(ax_, ay_, az_) - roll0_ - roll_) * k;
  const float gz = gz_ - gzBias_;
  if (fabsf(gz) > 1.5f) yaw_ += gz * kDeg * dt;

  gfx::Surface s = gfx::surfaceOf(g);
  if (!s) return false;
  gfx::clearScreen(s);
  const gfx::Rgb accent = settings.accent();
  gfx::frame(s, accent);

  constexpr float cx = 132.f, cy = 66.f, scale = 120.f, dist = 5.f;
  V3 r[8];
  float px[8], py[8];
  for (int i = 0; i < 8; ++i) {
    r[i] = rotate(kVerts[i], pitch_, roll_, yaw_);
    const float f = scale / (dist + r[i].z);
    px[i] = cx + r[i].x * f;
    py[i] = cy + r[i].y * f;
  }

  if (mode_ != 2) {
    for (const Face& f : kFaces) {
      const uint8_t* v = f.v;
      // Видна ли грань — по направлению обхода на экране.
      const float ax = px[v[1]] - px[v[0]], ay = py[v[1]] - py[v[0]];
      const float bx = px[v[2]] - px[v[0]], by = py[v[2]] - py[v[0]];
      const float area = ay * bx - ax * by;  // > 0 — грань смотрит на нас
      if (area <= 0.f) continue;
      // Чем прямее грань смотрит на нас, тем она ярче.
      const V3& a = r[v[0]];
      const V3& b = r[v[1]];
      const V3& c = r[v[2]];
      const float nx = (b.y - a.y) * (c.z - a.z) - (b.z - a.z) * (c.y - a.y);
      const float ny = (b.z - a.z) * (c.x - a.x) - (b.x - a.x) * (c.z - a.z);
      const float nz = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
      const float len = sqrtf(nx * nx + ny * ny + nz * nz);
      const float facing = fabsf(nz) / (len > 0 ? len : 1.f);
      const gfx::Rgb col = gfx::mix(gfx::Rgb{0, 0, 0}, gfx::rgb(f.color), 0.4f + 0.6f * facing);
      const float qx[4] = {px[v[0]], px[v[1]], px[v[2]], px[v[3]]};
      const float qy[4] = {py[v[0]], py[v[1]], py[v[2]], py[v[3]]};
      gfx::fillQuad(s, qx, qy, col);

      // Подпись в центре грани; на грани, повёрнутой ребром, — бледнее.
      const float mx = (px[v[0]] + px[v[1]] + px[v[2]] + px[v[3]]) * 0.25f;
      const float my = (py[v[0]] + py[v[1]] + py[v[2]] + py[v[3]]) * 0.25f;
      const float z = gfx::clamp01(sqrtf(area) / 55.f) * 0.85f;
      if (facing > 0.25f && z > 0.2f)
        gfx::textAA(g, f.label, mx, my, gfx::kUiBoldFont, z, gfx::Rgb{0, 0, 0},
                    gfx::Align::Center, gfx::clamp01((facing - 0.25f) * 3.f));
    }
  }
  if (mode_ != 0) {
    const gfx::Rgb edge = mode_ == 2 ? accent : gfx::kInk;
    for (const auto& e : kEdges)
      gfx::line(s, px[e[0]], py[e[0]], px[e[1]], py[e[1]], 1.6f, edge, 1.f);
  }

  // Показания по осям — столбиком в углу.
  char buf[16];
  const float vals[3] = {ax_, ay_, az_};
  const char axes[3] = {'X', 'Y', 'Z'};
  for (int i = 0; i < 3; ++i) {
    snprintf(buf, sizeof(buf), "%c %+.2f", axes[i], vals[i]);
    gfx::textAA(g, buf, 9.f, 13.f + i * 11.f, &fonts::Font0, 1.f, gfx::kInk, gfx::Align::Left);
  }
  if (!hasImu_)
    gfx::textAA(g, "demo", 9.f, 13.f + 3 * 11.f, &fonts::Font0, 1.f, gfx::kInkDim,
                gfx::Align::Left);
  if (calibratedAt_ && now - calibratedAt_ < 1200)
    gfx::textAA(g, "calibrated", s.w - 9.f, 13.f, &fonts::Font0, 1.f, accent, gfx::Align::Right);
  gfx::hint(g, s, "OK calibrate   NEXT style   PWR back");
  return true;
}

}  // namespace hyper
