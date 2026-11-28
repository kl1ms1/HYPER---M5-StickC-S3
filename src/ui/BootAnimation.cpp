#include "BootAnimation.h"

#include <stdio.h>
#include <string.h>

#include "../core/Input.h"
#include "Gfx.h"

namespace hyper {
namespace {

using gfx::Rgb;

constexpr float kPi = 3.14159265f;
constexpr uint32_t kFadeDur = 300;  // общее затухание в конце (кроме Console)

// Надпись заставки — умеренного размера, одна на все варианты.
const lgfx::IFont* const kTitleFont = &fonts::FreeSansBold12pt7b;
constexpr float kTitleZoom = 0.66f;
constexpr char kTitle[] = "Astra OS";
constexpr int kTitleLen = sizeof(kTitle) - 1;

// Моноширинный 6x8 для консоли и «матрицы».
const lgfx::IFont* const kMono = &fonts::Font0;

struct Frame {
  M5Canvas& g;
  gfx::Surface s;
  Rgb accent, dim, bright;
};

// Простой генератор псевдослучайных чисел: одинаковый на стике и в эмуляторе.
uint32_t rngState = 1;
uint32_t rnd() {
  rngState ^= rngState << 13;
  rngState ^= rngState >> 17;
  rngState ^= rngState << 5;
  return rngState;
}
float rndf() { return float(rnd() % 10000) / 10000.f; }

void mono(M5Canvas& g, const char* text, float x, float y, Rgb col,
          gfx::Align a = gfx::Align::Left) {
  gfx::textAA(g, text, x, y, kMono, 1.f, col, a);
}

// ===========================================================================
// Console — загрузка в духе консоли Linux
// ===========================================================================

constexpr float kCharW = 6.f;
constexpr float kLineH = 9.f;
constexpr float kLeft = 3.f;
constexpr int kOkCol = 36;          // колонка, где выравнивается «ok»

// Набранная команда — небольшой шапкой, под ней бежит лог.
constexpr float kCmdCy = 11.f;
constexpr float kLogTop = 25.f;
constexpr int kRows = 12;           // строк лога помещается под шапкой

constexpr char kPrompt[] = "$ ";

constexpr uint32_t kPromptDur = 380;                 // мигает пустой курсор
constexpr uint32_t kTypeStep = 75;                   // буква команды
constexpr uint32_t kTypeDur = kTitleLen * kTypeStep;
constexpr uint32_t kHoldDur = 260;                   // пауза перед Enter
constexpr uint32_t kEnterAt = kPromptDur + kTypeDur + kHoldDur;
constexpr uint32_t kLogStep = 70;                    // строка лога
constexpr uint32_t kBlinkPeriod = 420;               // мигание курсора

struct LogLine {
  const char* ts;
  const char* msg;
  bool ok = false;   // дописать «ok» ровной колонкой справа
};

const LogLine kLog[] = {
    {"[ 0.000]", "Astra OS v0.2"},
    {"[ 0.006]", "esp32-s3 @ 240 mhz"},
    {"[ 0.014]", "flash 8 mb, psram ok"},
    {"[ 0.023]", "nvs: settings loaded"},
    {"[ 0.031]", "display: st7789 240x135"},
    {"[ 0.038]", "pm1: power key -> input"},
    {"[ 0.044]", "input: ok/next/prev"},
    {"[ 0.055]", "app: wifi", true},
    {"[ 0.063]", "app: bluetooth", true},
    {"[ 0.071]", "app: infrared", true},
    {"[ 0.079]", "app: tools", true},
    {"[ 0.087]", "app: system", true},
    {"[ 0.095]", "app: settings", true},
    {"[ 0.108]", "ui: launcher ready"},
    {"[ 0.117]", "boot complete"},
};
constexpr int kLogCount = sizeof(kLog) / sizeof(*kLog);

constexpr uint32_t kLogDur = kLogCount * kLogStep;
constexpr uint32_t kSettleDur = 220;                 // пауза после лога
constexpr uint32_t kFlashOn = 90, kFlashOff = 110;   // одно мигание
constexpr uint32_t kFlashAt = kEnterAt + kLogDur + kSettleDur;
constexpr uint32_t kConsoleDur = kFlashAt + 2 * (kFlashOn + kFlashOff);

void consoleFrame(Frame& f, uint32_t t) {
  if (t >= kFlashAt) {  // мигание в конце: заливка цветом темы
    const uint32_t ph = (t - kFlashAt) % (kFlashOn + kFlashOff);
    if (ph < kFlashOn)
      gfx::fillRoundRect(f.s, 0.f, 0.f, float(f.s.w - 1), float(f.s.h - 1), 0.f, f.accent, 1.f);
    return;
  }

  char line[24];
  const int typed =
      t < kPromptDur ? 0 : std::min(kTitleLen, int((t - kPromptDur) / kTypeStep) + 1);
  snprintf(line, sizeof(line), "%s%.*s", kPrompt, typed, kTitle);
  gfx::textAA(f.g, line, kLeft, kCmdCy, kTitleFont, kTitleZoom, f.bright, gfx::Align::Left);

  const bool blinkOn = ((t / kBlinkPeriod) & 1) == 0;
  if (t < kEnterAt && blinkOn) {
    const float x = kLeft + gfx::textWidth(line, kTitleFont, kTitleZoom) + 2.f;
    gfx::fillRoundRect(f.s, x, kCmdCy - 6.f, x + 6.f, kCmdCy + 6.f, 0.f, f.accent, 1.f);
  }
  gfx::divider(f.s, float(f.s.w), kLogTop - 4.f, f.dim, 0.6f);

  // Сколько строк лога уже вывелось; лишние уезжают вверх.
  const int shown = t < kEnterAt ? 0 : std::min(kLogCount, int((t - kEnterAt) / kLogStep) + 1);
  const int first = std::max(0, shown - kRows);
  int row = 0;
  for (int i = first; i < shown; ++i, ++row) {
    const float y = kLogTop + row * kLineH + 4.f;
    mono(f.g, kLog[i].ts, kLeft, y, f.dim);
    mono(f.g, kLog[i].msg, kLeft + 9 * kCharW, y, f.accent);
    if (kLog[i].ok) mono(f.g, "ok", kLeft + kOkCol * kCharW, y, f.bright);
  }
  if (t >= kEnterAt && blinkOn && shown >= kLogCount && row < kRows) {
    const float y = kLogTop + row * kLineH;
    gfx::fillRoundRect(f.s, kLeft, y, kLeft + kCharW - 2.f, y + 7.f, 0.f, f.accent, 1.f);
  }
}

// ===========================================================================
// Logo — орбита, звезда, название и полоса загрузки
// ===========================================================================

constexpr uint32_t kLogoDur = 2700;

void star(gfx::Surface s, float cx, float cy, float len, float half, Rgb c, float a) {
  gfx::fillTriangle(s, cx, cy - len, cx - half, cy, cx + half, cy, c, a);
  gfx::fillTriangle(s, cx, cy + len, cx - half, cy, cx + half, cy, c, a);
  gfx::fillTriangle(s, cx - len, cy, cx, cy - half, cx, cy + half, c, a);
  gfx::fillTriangle(s, cx + len, cy, cx, cy - half, cx, cy + half, c, a);
}

void logoFrame(Frame& f, uint32_t t) {
  const float cx = f.s.w * 0.5f, cy = 48.f, r = 27.f;

  // Кольцо рисуется по кругу, потом по нему бегает спутник.
  const float ring = gfx::easeInOutCubic(gfx::progress(t, 0, 700));
  if (ring > 0.01f) gfx::arc(f.s, cx, cy, r, 2.5f, -0.5f * kPi, -0.5f * kPi + 2.f * kPi * ring,
                             f.accent, 1.f);
  if (t >= 700) {
    const float ang = -0.5f * kPi + float(t - 700) / 650.f * 2.f * kPi;
    gfx::fillCircle(f.s, cx + r * cosf(ang), cy + r * sinf(ang), 3.5f, f.bright, 1.f);
  }

  // Звезда — «astra» — выпрыгивает из центра.
  const float k = gfx::progress(t, 450, 450);
  if (k > 0.f) {
    const float sc = gfx::easeOutBack(k);
    gfx::radialGlow(f.s, cx, cy, 20.f * sc, 20.f * sc, f.accent, 0.35f * k);
    star(f.s, cx, cy, 17.f * sc, 4.5f * sc, f.bright, 1.f);
    star(f.s, cx, cy, 9.f * sc, 3.f * sc, f.accent, 0.8f);
  }

  // Название и линия под ним.
  const float ta = gfx::progress(t, 900, 400);
  gfx::textAA(f.g, kTitle, cx, 91.f, kTitleFont, kTitleZoom, gfx::kInk, gfx::Align::Center, ta);
  const float ul = 48.f * gfx::easeOutCubic(gfx::progress(t, 1100, 400));
  if (ul > 0.5f) gfx::fillRoundRect(f.s, cx - ul, 102.f, cx + ul, 102.f, 0.f, f.dim, 1.f);

  // Полоса загрузки и подпись под ней.
  if (t >= 1300) {
    const float p = gfx::easeInOutCubic(gfx::progress(t, 1300, 1000));
    gfx::strokeRoundRect(f.s, cx - 50.f, 110.f, cx + 50.f, 116.f, 2.f, 1.f, f.dim, 1.f);
    if (p > 0.01f) gfx::fillRoundRect(f.s, cx - 48.f, 112.f, cx - 48.f + 96.f * p, 114.f, 1.f,
                                      f.accent, 1.f);
    const char* st = p < 0.4f ? "init" : (p < 0.9f ? "loading apps" : "ready");
    mono(f.g, st, cx, 126.f, f.dim, gfx::Align::Center);
  }
}

// ===========================================================================
// Matrix — падающие столбцы символов, в центре проявляется название
// ===========================================================================

constexpr uint32_t kMatrixDur = 2900;
constexpr int kMaxCols = 40;
constexpr char kGlyphs[] = "0123456789ABCDEF<>#$%&*+=?/";

struct Drop {
  float offset, speed;  // строки; строк в секунду
  int len;
  uint32_t seed;
};
Drop drops[kMaxCols];

void matrixInit() {
  for (Drop& d : drops) {
    d.offset = -rndf() * 18.f;
    d.speed = 9.f + rndf() * 14.f;
    d.len = 5 + int(rnd() % 8);
    d.seed = rnd();
  }
}

void matrixFrame(Frame& f, uint32_t t) {
  const int cols = std::min(kMaxCols, f.s.w / 6);
  const int rows = f.s.h / 9 + 1;
  const float sec = t / 1000.f;
  char ch[2] = {0, 0};
  f.g.setFont(kMono);
  f.g.setTextDatum(top_left);

  for (int c = 0; c < cols; ++c) {
    const Drop& d = drops[c];
    const float period = float(rows + d.len + 4);
    const float head = fmodf(d.offset + d.speed * sec + period * 4.f, period) - 2.f;
    for (int k = 0; k <= d.len; ++k) {
      const int row = int(head) - k;
      if (row < 0 || row >= rows) continue;
      // Символ в клетке иногда меняется — «шум» потока.
      const uint32_t h = (d.seed ^ (uint32_t(row) * 2654435761u)) + (t / 140) * (k == 0 ? 7 : 1);
      ch[0] = kGlyphs[(h >> 7) % (sizeof(kGlyphs) - 1)];
      const float fade = 1.f - float(k) / float(d.len + 1);
      const Rgb col = k == 0 ? f.bright : gfx::mix(gfx::kBg, f.accent, fade * fade * 0.9f);
      f.g.setTextColor(gfx::pack565(col));
      f.g.drawString(ch, c * 6, row * 9);
    }
  }

  // Окно с названием: печатается по буквам поверх потока.
  if (t >= 900) {
    const float cx = f.s.w * 0.5f, cy = f.s.h * 0.5f;
    const float open = gfx::easeOutCubic(gfx::progress(t, 900, 250));
    const float hw = 62.f * open, hh = 19.f * open;
    gfx::fillRoundRect(f.s, cx - hw, cy - hh, cx + hw, cy + hh, 3.f, gfx::kBg, 1.f);
    gfx::strokeRoundRect(f.s, cx - hw, cy - hh, cx + hw, cy + hh, 3.f, 1.f, f.accent, open);
    if (t >= 1150) {
      const int n = std::min(kTitleLen, int((t - 1150) / 80) + 1);
      char buf[16];
      snprintf(buf, sizeof(buf), "%.*s", n, kTitle);
      const float tw = gfx::textWidth(kTitle, kTitleFont, kTitleZoom);
      const float x = cx - tw * 0.5f;
      gfx::textAA(f.g, buf, x, cy, kTitleFont, kTitleZoom, f.bright, gfx::Align::Left);
      if (((t / 300) & 1) == 0) {
        const float cxr = x + gfx::textWidth(buf, kTitleFont, kTitleZoom) + 2.f;
        gfx::fillRoundRect(f.s, cxr, cy - 6.f, cxr + 5.f, cy + 6.f, 0.f, f.accent, 1.f);
      }
    }
  }
}

// ===========================================================================
// Radar — круговой обзор с лучом и отметками, справа название
// ===========================================================================

constexpr uint32_t kRadarDur = 2900;
constexpr uint32_t kSweepMs = 1100;  // оборот луча

struct Blip {
  float ang, dist;  // радианы; доля радиуса
};
const Blip kBlips[] = {{-1.1f, 0.62f}, {0.35f, 0.82f}, {1.9f, 0.45f},
                       {2.8f, 0.74f},  {-2.3f, 0.3f},  {0.95f, 0.28f}};

float wrap2pi(float a) {
  while (a < 0.f) a += 2.f * kPi;
  while (a >= 2.f * kPi) a -= 2.f * kPi;
  return a;
}

void radarFrame(Frame& f, uint32_t t) {
  constexpr float cx = 64.f, cy = 69.f, R = 50.f;
  const float grow = gfx::easeOutCubic(gfx::progress(t, 0, 450));
  for (int i = 1; i <= 3; ++i)
    gfx::strokeCircle(f.s, cx, cy, R * i / 3.f * grow, 1.f, f.dim, 0.9f);
  gfx::line(f.s, cx - R * grow, cy, cx + R * grow, cy, 1.f, f.dim, 0.6f);
  gfx::line(f.s, cx, cy - R * grow, cx, cy + R * grow, 1.f, f.dim, 0.6f);
  if (t < 300) return;

  const float sweep = -0.5f * kPi + float(t - 300) / kSweepMs * 2.f * kPi;

  // Шлейф за лучом: чем дальше от луча, тем бледнее.
  constexpr float kTrail = 1.1f;
  const gfx::Box b = gfx::clip(f.s, gfx::boxAround(cx, cy, R, R));
  for (int y = b.y0; y <= b.y1; ++y) {
    uint16_t* row = f.s.row(y);
    const float dy = y + 0.5f - cy;
    for (int x = b.x0; x <= b.x1; ++x) {
      const float dx = x + 0.5f - cx;
      const float d2 = dx * dx + dy * dy;
      if (d2 > R * R) continue;
      const float diff = wrap2pi(sweep - atan2f(dy, dx));
      if (diff > kTrail) continue;
      const float k = 1.f - diff / kTrail;
      gfx::blendPx(&row[x], f.accent, k * k * 0.45f);
    }
  }
  gfx::line(f.s, cx, cy, cx + R * cosf(sweep), cy + R * sinf(sweep), 1.6f, f.bright, 1.f);

  // Отметки вспыхивают, когда по ним проходит луч, и медленно гаснут.
  const float swept = float(t - 300) / kSweepMs * 2.f * kPi;
  for (const Blip& bl : kBlips) {
    const float since = wrap2pi(sweep - bl.ang);
    if (swept < wrap2pi(bl.ang + 0.5f * kPi)) continue;  // луч сюда ещё не дошёл
    const float a = gfx::clamp01(1.f - since / 4.f);
    const float bx = cx + R * bl.dist * cosf(bl.ang), by = cy + R * bl.dist * sinf(bl.ang);
    gfx::radialGlow(f.s, bx, by, 6.f, 6.f, f.accent, 0.5f * a);
    gfx::fillCircle(f.s, bx, by, 2.4f, f.bright, a);
  }

  // Название и строка состояния справа.
  const float tx = 174.f;
  gfx::textAA(f.g, kTitle, tx, 56.f, kTitleFont, kTitleZoom, gfx::kInk, gfx::Align::Center,
              gfx::progress(t, 700, 400));
  if (t >= 1100) {
    const bool ready = t >= 2000;
    char buf[20];
    if (ready) {
      snprintf(buf, sizeof(buf), "system ready");
    } else {
      snprintf(buf, sizeof(buf), "scanning%.*s", int((t / 250) % 4), "...");
    }
    mono(f.g, buf, tx, 76.f, ready ? f.accent : f.dim, gfx::Align::Center);
  }
}

// ===========================================================================
// Glitch — название рвётся помехами, сдвигами строк и цветными двойниками,
// потом собирается в чистое
// ===========================================================================

constexpr uint32_t kGlitchDur = 2500;

// Сдвинуть строки [y0, y1) по горизонтали на dx (с заворотом).
void shiftRows(gfx::Surface s, int y0, int y1, int dx) {
  uint16_t tmp[320];
  if (s.w > 320) return;
  y0 = std::max(0, y0);
  y1 = std::min(s.h, y1);
  for (int y = y0; y < y1; ++y) {
    uint16_t* row = s.row(y);
    for (int x = 0; x < s.w; ++x) tmp[((x + dx) % s.w + s.w) % s.w] = row[x];
    memcpy(row, tmp, s.w * sizeof(uint16_t));
  }
}

void glitchFrame(Frame& f, uint32_t t) {
  const float cx = f.s.w * 0.5f, cy = f.s.h * 0.5f;
  // Сила помех падает к 1.7 с, потом остаются редкие вспышки.
  const float calm = gfx::progress(t, 300, 1400);
  float power = 1.f - calm;
  if (t > 1900 && t % 600 < 60) power = 0.35f;
  rngState = 0x9E3779B9u ^ (t / 70);  // одинаковые помехи в пределах кадра-«такта»

  const gfx::Rgb red = gfx::rgb(0xFF2050), cyan = gfx::rgb(0x20E0FF);
  const float off = 5.f * power;
  if (off > 0.5f) {
    gfx::textAA(f.g, kTitle, cx - off, cy, kTitleFont, 0.9f, red, gfx::Align::Center, 0.8f);
    gfx::textAA(f.g, kTitle, cx + off, cy, kTitleFont, 0.9f, cyan, gfx::Align::Center, 0.8f);
  }
  gfx::textAA(f.g, kTitle, cx, cy, kTitleFont, 0.9f, f.bright, gfx::Align::Center,
              0.4f + 0.6f * calm);

  // Порванные полосы и шумные линии.
  const int tears = int(6 * power);
  for (int i = 0; i < tears; ++i) {
    const int y = int(rnd() % f.s.h), hgt = 2 + int(rnd() % 8);
    shiftRows(f.s, y, y + hgt, int(rnd() % 40) - 20);
  }
  const int noise = int(10 * power);
  for (int i = 0; i < noise; ++i) {
    const float y = float(rnd() % f.s.h), x = float(rnd() % f.s.w), len = float(10 + rnd() % 60);
    gfx::fillRoundRect(f.s, x, y, x + len, y, 0.f, f.accent, 0.6f);
  }
  if (t > 1600) mono(f.g, "> signal locked", cx, cy + 26.f, f.dim, gfx::Align::Center);
}

// ===========================================================================
// Minimal — название проявляется, под ним вытягивается тонкая линия
// ===========================================================================

constexpr uint32_t kMinimalDur = 1900;

void minimalFrame(Frame& f, uint32_t t) {
  const float cx = f.s.w * 0.5f, cy = f.s.h * 0.5f - 4.f;
  const float a = gfx::easeOutCubic(gfx::progress(t, 100, 700));
  gfx::textAA(f.g, kTitle, cx, cy - 4.f * (1.f - a), kTitleFont, kTitleZoom, gfx::kInk,
              gfx::Align::Center, a);
  const float l = 40.f * gfx::easeInOutCubic(gfx::progress(t, 500, 700));
  if (l > 0.5f) gfx::fillRoundRect(f.s, cx - l, cy + 13.f, cx + l, cy + 13.f, 0.f, f.accent, 1.f);
}

}  // namespace

void BootAnimation::play(M5GFX& display, float speed, BootStyle style) {
  if (speed <= 0.01f) return;

#if defined(ARDUINO)
  rngState = esp_random() | 1u;
#else
  rngState = (lgfx::millis() * 2654435761u) | 1u;
#endif
  if (style == BootStyle::Random || style >= BootStyle::Count)
    style = BootStyle(rnd() % uint32_t(BootStyle::Random));

  M5Canvas canvas(&display);
  canvas.setColorDepth(16);
  if (!canvas.createSprite(display.width(), display.height())) return;
  gfx::Surface surf = gfx::surfaceOf(canvas);
  if (!surf) return;

  const Rgb accent = settings.accent();
  Frame f{canvas, surf, accent, gfx::mix(gfx::kBg, accent, 0.45f),
          gfx::mix(accent, gfx::kInk, 0.4f)};

  uint32_t dur = kConsoleDur;
  switch (style) {
    case BootStyle::Logo:   dur = kLogoDur; break;
    case BootStyle::Matrix: dur = kMatrixDur; matrixInit(); break;
    case BootStyle::Radar:  dur = kRadarDur; break;
    case BootStyle::Glitch: dur = kGlitchDur; break;
    case BootStyle::Minimal: dur = kMinimalDur; break;
    default: break;
  }

  // Кнопка, которой включали стик или открыли предпросмотр, ещё может быть
  // нажата: запоминаем её и не считаем это пропуском.
  input::update();
  input::flush();
  const uint32_t start = lgfx::millis();
  for (;;) {
    const uint32_t t = uint32_t((lgfx::millis() - start) * speed);
    input::update();
    if (input::anyPressed() || t >= dur) break;  // любая кнопка — пропустить

    gfx::clearScreen(surf);
    switch (style) {
      case BootStyle::Logo:   logoFrame(f, t); break;
      case BootStyle::Matrix: matrixFrame(f, t); break;
      case BootStyle::Radar:  radarFrame(f, t); break;
      case BootStyle::Glitch: glitchFrame(f, t); break;
      case BootStyle::Minimal: minimalFrame(f, t); break;
      default:                consoleFrame(f, t); break;
    }
    if (style != BootStyle::Console && t + kFadeDur > dur)
      gfx::fillRoundRect(surf, 0.f, 0.f, surf.w - 1.f, surf.h - 1.f, 0.f, gfx::kBg,
                         gfx::progress(t, dur - kFadeDur, kFadeDur));  // растворить в фон

    canvas.pushSprite(0, 0);
    lgfx::delay(1);  // отдать время системным задачам
  }

  canvas.deleteSprite();
  display.fillScreen(gfx::pack565(gfx::kBg));
  input::flush();  // нажатие-пропуск не должно стать кликом в меню
}

}  // namespace hyper
