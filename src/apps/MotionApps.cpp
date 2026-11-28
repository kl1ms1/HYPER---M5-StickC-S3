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
// Грани: вершины по кругу (снаружи — против часовой при взгляде на грань).
const uint8_t kFaces[6][4] = {{0, 3, 2, 1}, {4, 5, 6, 7}, {0, 1, 5, 4},
                              {2, 3, 7, 6}, {1, 2, 6, 5}, {0, 4, 7, 3}};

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

}  // namespace

void CubeApp::onEnter() {
  hasImu_ = M5.Imu.isEnabled();
  last_ = lgfx::millis();
  yaw_ = 0.f;
}

bool CubeApp::render(M5Canvas& g) {
  const uint32_t now = lgfx::millis();
  const float dt = std::min(0.1f, (now - last_) / 1000.f);
  last_ = now;

  // Наклоны — из направления силы тяжести (с плавным сглаживанием), поворот
  // вокруг вертикали — интегрируем гироскоп.
  float accPitch, accRoll, gz = 0.f;
  if (hasImu_) {
    float ax = 0, ay = 0, az = 0, gx = 0, gy = 0;
    M5.Imu.getAccel(&ax, &ay, &az);
    M5.Imu.getGyro(&gx, &gy, &gz);
    accPitch = atan2f(ay, az);
    accRoll = atan2f(-ax, sqrtf(ay * ay + az * az));
  } else {
    // Эмулятор или нет датчика: кубик просто медленно кружится.
    const float t = now / 1000.f;
    accPitch = 0.5f * sinf(t * 0.7f);
    accRoll = 0.4f * sinf(t * 0.9f);
    gz = 40.f;
  }
  const float k = std::min(1.f, dt * 8.f);
  pitch_ += (accPitch - pitch_) * k;
  roll_ += (accRoll - roll_) * k;
  if (fabsf(gz) > 1.5f) yaw_ += gz * kDeg * dt;  // мелкий дрейф гироскопа не копим

  gfx::Surface s = gfx::surfaceOf(g);
  if (!s) return false;
  gfx::clearScreen(s);
  const gfx::Rgb accent = settings.accent();
  gfx::frame(s, accent);

  constexpr float cx = 120.f, cy = 68.f, scale = 120.f, dist = 5.f;
  V3 r[8];
  float px[8], py[8];
  for (int i = 0; i < 8; ++i) {
    r[i] = rotate(kVerts[i], pitch_, roll_, yaw_);
    const float f = scale / (dist + r[i].z);
    px[i] = cx + r[i].x * f;
    py[i] = cy + r[i].y * f;
  }

  if (mode_ >= 1) {
    for (const auto& f : kFaces) {
      // Видна ли грань — по направлению обхода на экране.
      const float ax = px[f[1]] - px[f[0]], ay = py[f[1]] - py[f[0]];
      const float bx = px[f[2]] - px[f[0]], by = py[f[2]] - py[f[0]];
      const float area = ax * by - ay * bx;
      if (area <= 0.f) continue;
      // Чем прямее грань смотрит на нас, тем она светлее.
      const V3& a = r[f[0]];
      const V3& b = r[f[1]];
      const V3& c = r[f[2]];
      const float nx = (b.y - a.y) * (c.z - a.z) - (b.z - a.z) * (c.y - a.y);
      const float ny = (b.z - a.z) * (c.x - a.x) - (b.x - a.x) * (c.z - a.z);
      const float nz = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
      const float len = sqrtf(nx * nx + ny * ny + nz * nz);
      const float shade = 0.3f + 0.7f * fabsf(nz) / (len > 0 ? len : 1.f);
      const gfx::Rgb col = gfx::mix(gfx::kBg, accent, shade);
      gfx::fillTriangle(s, px[f[0]], py[f[0]], px[f[1]], py[f[1]], px[f[2]], py[f[2]], col);
      gfx::fillTriangle(s, px[f[0]], py[f[0]], px[f[2]], py[f[2]], px[f[3]], py[f[3]], col);
    }
  }
  if (mode_ != 1) {
    const gfx::Rgb edge = mode_ == 0 ? accent : gfx::kInk;
    for (const auto& e : kEdges)
      gfx::line(s, px[e[0]], py[e[0]], px[e[1]], py[e[1]], 1.6f, edge, 1.f);
  }

  char buf[32];
  snprintf(buf, sizeof(buf), "%+3d %+3d", int(pitch_ / kDeg), int(roll_ / kDeg));
  gfx::textAA(g, buf, 10.f, 12.f, &fonts::Font0, 1.f, gfx::kInkDim, gfx::Align::Left);
  if (!hasImu_) gfx::textAA(g, "no IMU: demo", 230.f, 12.f, &fonts::Font0, 1.f, gfx::kInkDim,
                            gfx::Align::Right);
  gfx::hint(g, s, "OK style   NEXT reset   PWR back");
  return true;
}

}  // namespace hyper
