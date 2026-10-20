#include "BootAnimation.h"

#include <math.h>
#include <algorithm>
#include <stdlib.h>
#include <string.h>

#if __has_include(<esp_heap_caps.h>)
#include <esp_heap_caps.h>
#define HYPER_HAS_HEAP_CAPS 1
#endif

#include "core/Input.h"

namespace hyper {
namespace {

// ---------------------------------------------------------------------------
// Tunables
// ---------------------------------------------------------------------------

constexpr char kWord[] = "Astra";
constexpr char kSuffix[] = "OS";
constexpr int kWordLen = sizeof(kWord) - 1;
constexpr int kSuffixLen = sizeof(kSuffix) - 1;
constexpr int kGlyphCount = kWordLen + kSuffixLen;  // glyph i >= kWordLen belongs to the suffix
const lgfx::IFont* const kFont = &fonts::FreeSansBold24pt7b;
// Letters are rendered large and drawn slightly scaled down, so the
// anti-aliased zoom smooths the bitmap font edges.
constexpr float kWordZoom = 0.85f;
constexpr float kSuffixGap = 8.f;  // px between "Astra" and "OS" in the final lockup

// Timeline, ms from start.
constexpr uint32_t kIntroDur = 560;       // centre flash sparkle
constexpr uint32_t kLetterStart = 230;    // first letter leaves the flash
constexpr uint32_t kLetterStagger = 70;   // delay between letters
constexpr uint32_t kLetterDur = 650;      // flight time of one letter
constexpr uint32_t kShineStart = 1050;
constexpr uint32_t kShineDur = 550;
// Finale: "Astra" lights up and slides left, "OS" whooshes up from below.
constexpr uint32_t kIgniteStart = 2600;
constexpr uint32_t kIgniteDur = 520;
constexpr uint32_t kSlideStart = 2700;
constexpr uint32_t kSlideDur = 520;
constexpr uint32_t kSuffixStart = 2850;
constexpr uint32_t kSuffixStagger = 90;
constexpr uint32_t kSuffixDur = 560;
constexpr uint32_t kSuffixShineStart = 3480;
constexpr uint32_t kSuffixShineDur = 450;
constexpr uint32_t kFadeStart = 4500;
constexpr uint32_t kFadeDur = 450;
constexpr uint32_t kTotalDur = kFadeStart + kFadeDur;

constexpr uint32_t kHeroAppearDur = 420;  // persistent sparkles pop in this fast

struct SparkleSpec {
  float ox, oy;      // offset from the initial word centre, in word half-widths/half-heights
  float size;        // tip radius, px
  uint16_t delay;    // ms from start
  uint16_t life;     // ms; 0 = persistent (stays until the fade-out)
  uint32_t color;    // RGB888
  int16_t spin;      // initial rotation, degrees; settles to 0
};

// Hand-placed rather than random: looks composed and is the same every boot.
// Sparkles are anchored to the screen, not to the word: when "Astra" slides
// aside for "OS", they stay where they are.
constexpr SparkleSpec kSparkles[] = {
    // hero pair at the top-right, they stay (and end up above "OS")
    {1.12f, -2.25f, 12.5f, 1150, 0, 0xEAFBFF, 90},
    {1.62f, -2.75f, 5.5f, 1300, 0, 0xFFD6F5, -90},
    // first wave
    {-1.18f, -1.30f, 9.0f, 1220, 1100, 0xFF9BE0, -90},
    {-0.80f, 1.70f, 6.0f, 1330, 1000, 0x8FF3FF, 90},
    {0.62f, 1.80f, 8.0f, 1400, 1050, 0xC6B3FF, -90},
    {0.05f, -2.10f, 5.5f, 1480, 950, 0xFFE9A8, 90},
    {-1.45f, 0.35f, 5.0f, 1560, 900, 0xFFFFFF, 90},
    {1.52f, 0.80f, 6.0f, 1620, 1000, 0xFF9BE0, -90},
    {-0.25f, 2.15f, 4.5f, 1700, 850, 0xFFFFFF, 90},
    // second wave
    {-1.05f, -1.95f, 5.5f, 2150, 900, 0x8FF3FF, -90},
    {0.95f, 2.00f, 5.0f, 2250, 850, 0xFFE9A8, 90},
    {-1.55f, 1.30f, 6.0f, 2350, 900, 0xC6B3FF, -90},
    {0.45f, -1.90f, 4.5f, 2450, 800, 0xFFFFFF, 90},
};

constexpr int kStarCount = 28;  // faint twinkling background stars

// ---------------------------------------------------------------------------
// Math / easing
// ---------------------------------------------------------------------------

inline float clamp01(float v) { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float easeOutCubic(float t) { t = 1.f - t; return 1.f - t * t * t; }
inline float easeInCubic(float t) { return t * t * t; }
inline float easeInOutCubic(float t) {
  return t < 0.5f ? 4.f * t * t * t : 1.f - powf(-2.f * t + 2.f, 3.f) * 0.5f;
}
inline float easeOutBack(float t, float s = 1.70158f) {
  t -= 1.f;
  return 1.f + t * t * ((s + 1.f) * t + s);
}
inline float progress(uint32_t t, uint32_t start, uint32_t dur) {
  return t <= start ? 0.f : clamp01(float(t - start) / float(dur));
}

// ---------------------------------------------------------------------------
// RGB565 helpers. 16-bit sprite buffers keep pixels byte-swapped.
// ---------------------------------------------------------------------------

struct Rgb {
  int r, g, b;
};

inline Rgb rgb(uint32_t c) { return {int(c >> 16) & 0xFF, int(c >> 8) & 0xFF, int(c) & 0xFF}; }
inline Rgb mix(Rgb a, Rgb b, float t) {
  return {int(lerpf(a.r, b.r, t)), int(lerpf(a.g, b.g, t)), int(lerpf(a.b, b.b, t))};
}
inline uint16_t pack565(int r, int g, int b) {
  r = r < 0 ? 0 : (r > 255 ? 255 : r);
  g = g < 0 ? 0 : (g > 255 ? 255 : g);
  b = b < 0 ? 0 : (b > 255 ? 255 : b);
  return uint16_t(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}
inline Rgb unpack565(uint16_t c) {
  return {((c >> 8) & 0xF8) | (c >> 13), ((c >> 3) & 0xFC) | ((c >> 9) & 0x03),
          ((c << 3) & 0xF8) | ((c >> 2) & 0x07)};
}
inline uint16_t loadPx(const uint16_t* p) { return __builtin_bswap16(*p); }
inline void storePx(uint16_t* p, uint16_t c) { *p = __builtin_bswap16(c); }

// Normal "over" blend, a in [0..1].
inline void blendPx(uint16_t* p, Rgb c, float a) {
  int ia = int(a * 256.f);
  if (ia <= 0) return;
  if (ia > 256) ia = 256;
  Rgb d = unpack565(loadPx(p));
  storePx(p, pack565(d.r + (((c.r - d.r) * ia) >> 8), d.g + (((c.g - d.g) * ia) >> 8),
                     d.b + (((c.b - d.b) * ia) >> 8)));
}

// Additive blend - for light: glows, stars.
inline void addPx(uint16_t* p, Rgb c, float a) {
  int ia = int(a * 256.f);
  if (ia <= 0) return;
  Rgb d = unpack565(loadPx(p));
  storePx(p, pack565(d.r + ((c.r * ia) >> 8), d.g + ((c.g * ia) >> 8), d.b + ((c.b * ia) >> 8)));
}

// ---------------------------------------------------------------------------
// Drawing primitives working directly on the canvas buffer
// ---------------------------------------------------------------------------

struct Surface {
  uint16_t* px;
  int w, h;
};

struct Box {
  int x0, y0, x1, y1;
};

Box clip(Surface s, Box b) {
  return {std::max(b.x0, 0), std::max(b.y0, 0), std::min(b.x1, s.w - 1), std::min(b.y1, s.h - 1)};
}

// Deep-space gradient with a soft violet nebula behind the word.
// Ordered dithering hides RGB565 banding in the dark tones.
void buildBackground(Surface s) {
  static const uint8_t kBayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  const float cx = s.w * 0.5f, cy = s.h * 0.47f;
  const float rx = 1.f / (s.w * 0.45f), ry = 1.f / (s.h * 0.55f);
  for (int y = 0; y < s.h; ++y) {
    const float v = float(y) / float(s.h - 1);
    for (int x = 0; x < s.w; ++x) {
      float r = lerpf(9, 16, v), g = lerpf(7, 9, v), b = lerpf(26, 40, v);
      const float dx = (x - cx) * rx, dy = (y - cy) * ry;
      const float d2 = dx * dx + dy * dy;
      if (d2 < 1.f) {
        const float glow = (1.f - d2) * (1.f - d2);
        r += 48 * glow;
        g += 26 * glow;
        b += 100 * glow;
      }
      const float dith = kBayer[y & 3][x & 3] / 16.f - 0.5f;
      storePx(&s.px[y * s.w + x], pack565(int(r + dith * 8), int(g + dith * 4), int(b + dith * 8)));
    }
  }
}

// Rounded four-point sparkle "✦" of tip radius k. The body is the curve
// sqrt(|x|/k) + sqrt(|y|/k) = 1 (concave sides, slim arms), clipped to the
// disc of radius k and dilated by `round` px so the tips end softly.
// Signed distance is approximated as f/|grad f|, giving coverage-based
// anti-aliasing that stays clean down to 3-4 px sparkles.
// Under the body there is an additive glow; the centre is hot (whiter).
void drawSparkle(Surface s, float cx, float cy, float k, float angleDeg, Rgb col, float alpha,
                 float glowGain = 0.35f) {
  if (k < 0.35f || alpha <= 0.01f) return;
  const float round = 0.25f + k * 0.04f;
  const float invK = 1.f / k;
  const float glowR = k * 1.7f;
  const float reach = glowR + 1.f;
  const Box b = clip(s, {int(floorf(cx - reach)), int(floorf(cy - reach)), int(ceilf(cx + reach)),
                         int(ceilf(cy + reach))});
  const float a = angleDeg * float(M_PI / 180.0);
  const float ca = cosf(a), sa = sinf(a);
  const float invGlow = 1.f / glowR, invCore = 1.f / (k * 0.5f);
  const Rgb white = {255, 255, 255};

  for (int y = b.y0; y <= b.y1; ++y) {
    uint16_t* row = &s.px[y * s.w];
    for (int x = b.x0; x <= b.x1; ++x) {
      const float px = x + 0.5f - cx, py = y + 0.5f - cy;
      const float ux = fabsf(px * ca + py * sa), uy = fabsf(py * ca - px * sa);
      const float r = sqrtf(ux * ux + uy * uy);

      const float q = r * invGlow;
      float glow = 0.f;
      if (q < 1.f) {
        glow = 1.f - q * q;
        glow *= glow * glowGain * alpha;
      }

      // Clamp away from the axes, where the gradient blows up.
      const float sx = fmaxf(ux, 0.35f), sy = fmaxf(uy, 0.35f);
      const float ax = sqrtf(sx * invK), ay = sqrtf(sy * invK);
      const float gx = 0.5f * ax / sx, gy = 0.5f * ay / sy;
      const float dBody = (1.f - ax - ay) / sqrtf(gx * gx + gy * gy);  // > 0: inside
      const float dDisc = k - r;                                       // > 0: inside
      const float cover = clamp01(fminf(dBody, dDisc) + round + 0.5f) * alpha;

      if (glow > 0.004f) addPx(&row[x], col, glow);
      if (cover > 0.f) {
        const float hot = clamp01(1.f - r * invCore);
        blendPx(&row[x], mix(col, white, 0.25f + 0.75f * hot), cover);
      }
    }
  }
}

// Soft additive elliptical glow (bloom behind the word when it lights up).
void drawGlow(Surface s, float cx, float cy, float rx, float ry, Rgb col, float alpha) {
  if (alpha <= 0.01f) return;
  const Box b = clip(s, {int(cx - rx), int(cy - ry), int(cx + rx), int(cy + ry)});
  const float irx = 1.f / rx, iry = 1.f / ry;
  for (int y = b.y0; y <= b.y1; ++y) {
    for (int x = b.x0; x <= b.x1; ++x) {
      const float dx = (x - cx) * irx, dy = (y - cy) * iry;
      const float d2 = dx * dx + dy * dy;
      if (d2 >= 1.f) continue;
      const float g = (1.f - d2) * (1.f - d2);
      addPx(&s.px[y * s.w + x], col, g * alpha);
    }
  }
}

// Motion smear under a letter flying upwards: a column of light that fades
// out downwards and towards its edges.
void drawTrail(Surface s, float cx, float yTop, float halfW, float len, Rgb col, float alpha) {
  if (len < 1.f || alpha <= 0.01f) return;
  const Box b = clip(s, {int(cx - halfW), int(yTop), int(cx + halfW), int(yTop + len)});
  const float ihw = 1.f / halfW, il = 1.f / len;
  for (int y = b.y0; y <= b.y1; ++y) {
    const float fy = 1.f - (y - yTop) * il;
    if (fy <= 0.f) continue;
    for (int x = b.x0; x <= b.x1; ++x) {
      const float fx = 1.f - fabsf(x + 0.5f - cx) * ihw;
      if (fx <= 0.f) continue;
      addPx(&s.px[y * s.w + x], col, fx * fx * fy * fy * alpha);
    }
  }
}

// Light band sweeping over letters (pixels that differ from the background).
// `center` is measured along x + 0.6 * y, so the band is diagonal.
void applyShine(Surface s, const uint16_t* bg, Box box, float center, float halfWidth) {
  box = clip(s, box);
  const Rgb white = {255, 255, 255};
  const float inv = 1.f / halfWidth;
  for (int y = box.y0; y <= box.y1; ++y) {
    for (int x = box.x0; x <= box.x1; ++x) {
      const float d = fabsf(x + (y - box.y0) * 0.6f - center) * inv;
      if (d >= 1.f) continue;
      const int i = y * s.w + x;
      if (s.px[i] == bg[i]) continue;
      const float k = 1.f - d;
      blendPx(&s.px[i], white, k * k * 0.85f);
    }
  }
}

// Sweeps the band across the whole box as p goes 0 -> 1.
void sweepShine(Surface s, const uint16_t* bg, Box box, float p) {
  const float halfWidth = 14.f;
  const float from = box.x0 - halfWidth, to = box.x1 + (box.y1 - box.y0) * 0.6f + halfWidth;
  applyShine(s, bg, box, lerpf(from, to, easeOutCubic(p)), halfWidth);
}

// Pushes letter pixels inside the box towards white ("lights up").
void brighten(Surface s, const uint16_t* bg, Box box, float amount) {
  if (amount <= 0.01f) return;
  box = clip(s, box);
  const Rgb white = {255, 255, 255};
  for (int y = box.y0; y <= box.y1; ++y) {
    for (int x = box.x0; x <= box.x1; ++x) {
      const int i = y * s.w + x;
      if (s.px[i] != bg[i]) blendPx(&s.px[i], white, amount);
    }
  }
}

void darken(Surface s, float k) {
  const int ik = int(clamp01(k) * 256.f);
  const int n = s.w * s.h;
  for (int i = 0; i < n; ++i) {
    Rgb c = unpack565(loadPx(&s.px[i]));
    storePx(&s.px[i], pack565((c.r * ik) >> 8, (c.g * ik) >> 8, (c.b * ik) >> 8));
  }
}

// ---------------------------------------------------------------------------
// Scene objects
// ---------------------------------------------------------------------------

struct Star {
  int16_t x, y;
  float base, phase, speed;
};

struct Letter {
  M5Canvas sprite;
  float slotX, slotY;  // resting centre on screen ("Astra": before the slide)
  float halfW;         // half advance at kWordZoom
};

// Word geometry, filled by prepareLetters().
struct WordLayout {
  float cx, cy;          // initial centre of "Astra"
  float halfW, halfH;    // half extents of "Astra" ink at kWordZoom
  float slide;           // how far "Astra" moves (negative = left) to make room for "OS"
  float suffixX0, suffixX1;  // final horizontal extent of "OS"
};

uint32_t lcg(uint32_t& seed) {
  seed = seed * 1664525u + 1013904223u;
  return seed >> 8;
}

char glyphAt(int i) { return i < kWordLen ? kWord[i] : kSuffix[i - kWordLen]; }

// Renders every letter into its own small sprite, tightly cropped to the
// common ink height so all baselines line up. "Astra" gets a horizontal
// cyan -> violet -> pink gradient with a glassy highlight on the upper half;
// "OS" is pearl white fading to lavender.
bool prepareLetters(Letter* letters, int screenW, int screenH, WordLayout& out) {
  constexpr int kPad = 4;
  M5Canvas probe;
  probe.setColorDepth(16);
  probe.setFont(kFont);
  const int fh = probe.fontHeight();

  int adv[kGlyphCount], prefix[kGlyphCount], maxAdv = 0;
  int wordTotal = 0, suffixTotal = 0;
  char ch[2] = {0, 0};
  for (int i = 0; i < kGlyphCount; ++i) {
    ch[0] = glyphAt(i);
    adv[i] = probe.textWidth(ch);
    int& total = i < kWordLen ? wordTotal : suffixTotal;
    prefix[i] = total;
    total += adv[i];
    maxAdv = std::max(maxAdv, adv[i]);
  }

  // Pass 1: find the vertical ink extent shared by all letters.
  if (!probe.createSprite(maxAdv + kPad * 2, fh * 2)) return false;
  probe.setTextDatum(baseline_left);
  probe.setTextColor(TFT_WHITE);
  int inkTop = probe.height(), inkBottom = -1;
  for (int i = 0; i < kGlyphCount; ++i) {
    ch[0] = glyphAt(i);
    probe.fillSprite(0);
    probe.drawString(ch, kPad, fh);
    for (int y = 0; y < probe.height(); ++y)
      for (int x = 0; x < probe.width(); ++x)
        if (probe.readPixel(x, y)) {
          inkTop = std::min(inkTop, y);
          inkBottom = std::max(inkBottom, y);
        }
  }
  probe.deleteSprite();
  if (inkBottom < inkTop) return false;
  const int inkH = inkBottom - inkTop + 1;

  const float wordW = wordTotal * kWordZoom, suffixW = suffixTotal * kWordZoom;
  const float lockupW = wordW + kSuffixGap + suffixW;
  out.cx = screenW * 0.5f;
  out.cy = screenH * 0.5f - 2.f;
  out.halfW = wordW * 0.5f;
  out.halfH = inkH * kWordZoom * 0.5f;
  out.slide = (screenW - lockupW) * 0.5f + out.halfW - out.cx;
  out.suffixX0 = (screenW + lockupW) * 0.5f - suffixW;
  out.suffixX1 = out.suffixX0 + suffixW;

  const Rgb stops[3] = {rgb(0x7DF9FF), rgb(0xB79CFF), rgb(0xFF8FD8)};
  const Rgb pearl = rgb(0xFFFFFF), lavender = rgb(0xC9B8FF);
  const Rgb white = {255, 255, 255};

  // Pass 2: the real sprites.
  for (int i = 0; i < kGlyphCount; ++i) {
    const bool suffix = i >= kWordLen;
    M5Canvas& s = letters[i].sprite;
    s.setColorDepth(16);
    if (!s.createSprite(adv[i] + kPad * 2, inkH + 4)) return false;
    s.setFont(kFont);
    s.setTextDatum(baseline_left);
    s.setTextColor(TFT_WHITE);
    s.fillSprite(0);  // 0 = transparent key
    ch[0] = glyphAt(i);
    s.drawString(ch, kPad, fh - inkTop + 2);

    for (int y = 0; y < s.height(); ++y) {
      const float gy = float(y - 2) / float(inkH);
      for (int x = 0; x < s.width(); ++x) {
        if (!s.readPixel(x, y)) continue;
        Rgb c;
        if (suffix) {
          c = mix(pearl, lavender, clamp01(gy));
        } else {
          const float gx = clamp01(float(prefix[i] + x - kPad) / float(wordTotal));
          c = gx < 0.5f ? mix(stops[0], stops[1], gx * 2.f) : mix(stops[1], stops[2], gx * 2.f - 1.f);
          if (gy < 0.5f) c = mix(c, white, (0.5f - gy) * 0.7f);
        }
        s.drawPixel(x, y, pack565(c.r, c.g, c.b) | 0x0020);  // never 0 = never transparent
      }
    }
    s.setPivot(s.width() * 0.5f, s.height() * 0.5f);
    const float center = prefix[i] + adv[i] * 0.5f;
    letters[i].slotX = suffix ? out.suffixX0 + center * kWordZoom
                              : out.cx + (center - wordTotal * 0.5f) * kWordZoom;
    letters[i].slotY = out.cy;
    letters[i].halfW = adv[i] * kWordZoom * 0.5f;
  }
  return true;
}

// Scale envelope of a sparkle: pop with overshoot, twinkle, shrink away.
float sparkleScale(const SparkleSpec& sp, uint32_t t) {
  if (t < sp.delay) return 0.f;
  const uint32_t e = t - sp.delay;
  if (sp.life == 0) {
    if (e < kHeroAppearDur) return easeOutBack(float(e) / kHeroAppearDur, 2.6f);
    return 1.f + 0.07f * sinf((e - kHeroAppearDur) * 0.0065f);  // gentle breathing
  }
  if (e >= sp.life) return 0.f;
  const float u = float(e) / sp.life;
  if (u < 0.3f) return easeOutBack(u / 0.3f, 2.6f);
  if (u < 0.62f) return 1.f + 0.08f * sinf((u - 0.3f) * 30.f);
  return 1.f - easeInCubic((u - 0.62f) / 0.38f);
}

}  // namespace

void BootAnimation::play(M5GFX& display) {
  const int W = display.width(), H = display.height();

  M5Canvas canvas(&display);
  canvas.setColorDepth(16);
  if (!canvas.createSprite(W, H)) return;  // not enough RAM - just skip the animation
  Surface frame = {static_cast<uint16_t*>(canvas.getBuffer()), W, H};

  const size_t bytes = size_t(W) * H * sizeof(uint16_t);
  uint16_t* bg = nullptr;
#ifdef HYPER_HAS_HEAP_CAPS
  bg = static_cast<uint16_t*>(heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
#endif
  if (!bg) bg = static_cast<uint16_t*>(malloc(bytes));
  if (!bg) return;
  buildBackground({bg, W, H});

  Letter letters[kGlyphCount];
  WordLayout word;
  if (!prepareLetters(letters, W, H, word)) {
    free(bg);
    return;
  }

  // Background stars, kept away from the final "Astra OS" lockup.
  Star stars[kStarCount];
  uint32_t seed = 0xA57A;
  const float lockCx = (word.cx + word.slide - word.halfW + word.suffixX1) * 0.5f;
  const float lockHalfW = (word.suffixX1 - (word.cx + word.slide - word.halfW)) * 0.5f;
  for (int i = 0; i < kStarCount;) {
    const int x = lcg(seed) % W, y = lcg(seed) % H;
    const float dx = (x - lockCx) / (lockHalfW + 14.f), dy = (y - word.cy) / (word.halfH + 12.f);
    if (dx * dx + dy * dy < 1.f) continue;
    stars[i++] = {int16_t(x), int16_t(y), 0.25f + (lcg(seed) % 100) / 180.f,
                  float(lcg(seed) % 628) / 100.f, 0.002f + (lcg(seed) % 100) / 25000.f};
  }

  const Rgb white = {255, 255, 255};
  const Rgb starTint = {200, 210, 255};
  const Rgb bloomTint = {150, 120, 255};
  const Rgb trailTint = {190, 170, 255};
  const int wordTop = int(word.cy - word.halfH) - 3, wordBottom = int(word.cy + word.halfH) + 3;

  uint32_t start = lgfx::millis();
  for (;;) {
    uint32_t t = lgfx::millis() - start;

    input::update();
    if (t < kFadeStart && input::anyPressed()) {
      start -= kFadeStart - t;  // skip to the final frame and fade out
      t = kFadeStart;
    }
    if (t >= kTotalDur) break;

    memcpy(frame.px, bg, bytes);

    // Twinkling star field, fades in at the start.
    const float starFade = progress(t, 0, 700);
    for (const Star& st : stars) {
      const float a = st.base * starFade * (0.55f + 0.45f * sinf(t * st.speed + st.phase));
      uint16_t* p = &frame.px[st.y * W + st.x];
      addPx(p, starTint, a);
      if (st.base > 0.65f && st.x > 0 && st.x < W - 1 && st.y > 0 && st.y < H - 1) {
        addPx(p - 1, starTint, a * 0.35f);
        addPx(p + 1, starTint, a * 0.35f);
        addPx(p - W, starTint, a * 0.35f);
        addPx(p + W, starTint, a * 0.35f);
      }
    }

    // Finale: "Astra" slides aside and lights up.
    const float slide = word.slide * easeInOutCubic(progress(t, kSlideStart, kSlideDur));
    const float ignite = sinf(float(M_PI) * progress(t, kIgniteStart, kIgniteDur));

    // Letters burst out of the centre: arc flight + spin + zoom with overshoot.
    for (int i = 0; i < kWordLen; ++i) {
      const float p = progress(t, kLetterStart + i * kLetterStagger, kLetterDur);
      if (p <= 0.f) continue;
      const float e = easeOutBack(p, 1.4f);
      const float x = lerpf(word.cx, letters[i].slotX, e) + slide;
      const float y = lerpf(word.cy + 6.f, letters[i].slotY, e) - sinf(float(M_PI) * p) * 12.f;
      const float zoom = kWordZoom * lerpf(0.15f, 1.f, easeOutBack(p, 2.2f));
      const float angle = (1.f - easeOutCubic(p)) * (i - (kWordLen - 1) * 0.5f) * 30.f;
      if (zoom > 0.02f)
        letters[i].sprite.pushRotateZoomWithAA(&canvas, x, y, angle, zoom, zoom, (uint16_t)0);
    }

    const Box wordBox = {int(word.cx + slide - word.halfW) - 3, wordTop,
                         int(word.cx + slide + word.halfW) + 3, wordBottom};
    if (t >= kShineStart && t < kShineStart + kShineDur)
      sweepShine(frame, bg, wordBox, progress(t, kShineStart, kShineDur));
    brighten(frame, bg, wordBox, ignite * 0.5f);
    // Additive bloom; drawn after brighten(), which treats any non-background pixel as a letter.
    drawGlow(frame, word.cx + slide, word.cy, word.halfW + 26.f, word.halfH + 22.f, bloomTint,
             ignite * 0.45f);

    // "OS" whooshes up from below the screen: stretched while fast, a small
    // squash on landing, with a light smear trailing underneath.
    for (int i = kWordLen; i < kGlyphCount; ++i) {
      const float p = progress(t, kSuffixStart + (i - kWordLen) * kSuffixStagger, kSuffixDur);
      if (p <= 0.f) continue;
      Letter& l = letters[i];
      const float rise = H - l.slotY + word.halfH * 2.f + 10.f;  // starts fully off-screen
      const float y = l.slotY + rise * (1.f - easeOutBack(p, 1.5f));
      const float q = 1.f - p;
      const float stretch = 0.55f * q * q * q - 0.14f * sinf(float(M_PI) * clamp01((p - 0.45f) / 0.4f));
      const float zy = kWordZoom * (1.f + stretch), zx = kWordZoom * (1.f - 0.5f * stretch);
      if (p < 0.6f) {
        const float k = 1.f - p / 0.6f;
        drawTrail(frame, l.slotX, y + word.halfH * (1.f + stretch) - 6.f, l.halfW * 0.7f, 46.f * k,
                  trailTint, 0.6f * k);
      }
      l.sprite.pushRotateZoomWithAA(&canvas, l.slotX, y, 0.f, zx, zy, (uint16_t)0);
    }
    if (t >= kSuffixShineStart && t < kSuffixShineStart + kSuffixShineDur)
      sweepShine(frame, bg, {int(word.suffixX0) - 3, wordTop, int(word.suffixX1) + 3, wordBottom},
                 progress(t, kSuffixShineStart, kSuffixShineDur));

    // Centre flash the letters come out of.
    if (t < kIntroDur) {
      const float p = float(t) / kIntroDur;
      const float sc = p < 0.45f ? easeOutBack(p / 0.45f, 2.f) : 1.f - easeInCubic((p - 0.45f) / 0.55f);
      drawSparkle(frame, word.cx, word.cy, 20.f * sc, 90.f * easeOutCubic(p), white, 1.f, 0.6f);
    }

    // Sparkles, anchored to the screen.
    for (const SparkleSpec& sp : kSparkles) {
      const float sc = sparkleScale(sp, t);
      if (sc <= 0.f) continue;
      const uint32_t e = t - sp.delay;
      const float bx = word.cx + sp.ox * word.halfW, by = word.cy + sp.oy * word.halfH;
      float x = bx, y = by;
      if (sp.life) {  // drift slightly outwards while alive
        const float dx = bx - word.cx, dy = by - word.cy;
        const float len = sqrtf(dx * dx + dy * dy) + 0.001f;
        const float d = 5.f * easeOutCubic(clamp01(float(e) / sp.life));
        x += dx / len * d;
        y += dy / len * d;
      }
      const float angle = sp.spin * (1.f - easeOutCubic(clamp01(e / 500.f))) + 4.f * sinf(e * 0.004f);
      drawSparkle(frame, x, y, sp.size * sc, angle, rgb(sp.color), clamp01(sc * 1.5f));
    }

    if (t >= kFadeStart) darken(frame, 1.f - easeInCubic(progress(t, kFadeStart, kFadeDur)));

    canvas.pushSprite(0, 0);
    lgfx::delay(1);  // let the idle task feed the watchdog
  }

  display.fillScreen(TFT_BLACK);
  free(bg);
}

}  // namespace hyper
