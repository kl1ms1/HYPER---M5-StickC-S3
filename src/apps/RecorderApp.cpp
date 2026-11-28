#include "RecorderApp.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include <algorithm>

#include "../core/Settings.h"
#include "../core/Sound.h"

#if defined(ARDUINO)
#include <esp_heap_caps.h>
#endif

namespace hyper {
namespace {

using gfx::kInk;
using gfx::kInkDim;
using gfx::Rgb;

constexpr uint32_t kRate = 8000;      // Гц: голосу хватает, памяти уходит вдвое меньше
constexpr uint32_t kMaxSeconds = 20;
constexpr int kPlayCh = 2;            // свой канал динамика

struct Effect {
  const char* name;
  float speed;    // во сколько раз быстрее (и выше)
  bool reverse;
  bool robot;
  bool echo;
};
const Effect kEffects[] = {
    {"Normal", 1.f, false, false, false},  {"Reverse", 1.f, true, false, false},
    {"Rewind", 1.9f, true, false, false},  {"Fast", 1.5f, false, false, false},
    {"Chipmunk", 2.f, false, false, false}, {"Slow", 0.7f, false, false, false},
    {"Deep", 0.5f, false, false, false},   {"Robot", 1.f, false, true, false},
    {"Echo", 1.f, false, false, true},
};
constexpr int kEffectCount = sizeof(kEffects) / sizeof(*kEffects);

const lgfx::IFont* const kFont = gfx::kUiFont;
const lgfx::IFont* const kBoldFont = gfx::kUiBoldFont;

// Область волны на экране.
constexpr float kWaveTop = 30.f, kWaveBottom = 90.f;

}  // namespace

void RecorderApp::onEnter() {
  state_ = State::Empty;
  len_ = queued_ = playPos_ = 0;
  dirty_ = true;
  if (buf_) return;
  const size_t want = size_t(kRate) * kMaxSeconds * sizeof(int16_t);
#if defined(ARDUINO)
  buf_ = static_cast<int16_t*>(heap_caps_malloc(want, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  size_t bytes = want;
  if (!buf_) {
    // PSRAM нет — берём из обычной памяти, оставив запас системе и радио.
    const size_t largest = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
    bytes = largest > 90000 ? std::min(want, largest - 70000) : 0;
    buf_ = bytes ? static_cast<int16_t*>(malloc(bytes)) : nullptr;
  }
  cap_ = buf_ ? bytes / sizeof(int16_t) : 0;
#else
  buf_ = static_cast<int16_t*>(malloc(want));
  cap_ = buf_ ? want / sizeof(int16_t) : 0;
#endif
}

void RecorderApp::onBack() {
  if (state_ == State::Recording) stopRecording();
  if (state_ == State::Playing) stopPlayback();
  free(buf_);
  buf_ = nullptr;
  cap_ = len_ = 0;
  requestExit();
}

void RecorderApp::onSelect() {
  switch (state_) {
    case State::Recording: stopRecording(); break;
    case State::Playing:   stopPlayback(); break;
    default:               startRecording(); break;
  }
  dirty_ = true;
}

void RecorderApp::onPrev() {
  if (state_ == State::Ready) {
    startPlayback();
  } else if (state_ == State::Playing) {
    stopPlayback();
  }
  dirty_ = true;
}

void RecorderApp::onNext() {
  if (state_ == State::Recording) return;
  effect_ = uint8_t((effect_ + 1) % kEffectCount);
  if (state_ == State::Playing) startPlayback();  // сразу услышать новый эффект
  dirty_ = true;
}

// ---------------------------------------------------------------------------
// Запись
// ---------------------------------------------------------------------------

void RecorderApp::startRecording() {
  if (!buf_ || cap_ < kChunk) return;
  len_ = queued_ = 0;
  recStart_ = lgfx::millis();
#if defined(ARDUINO)
  sound::releaseSpeaker();  // микрофон и динамик делят один кодек
  if (!M5.Mic.begin()) {
    sound::restoreSpeaker();
    return;
  }
#endif
  state_ = State::Recording;
}

void RecorderApp::pumpRecording() {
#if defined(ARDUINO)
  // Держим в очереди микрофона два куска; готовые — те, что старше очереди.
  while (queued_ + kChunk <= cap_ && M5.Mic.isRecording() < 2) {
    M5.Mic.record(buf_ + queued_, kChunk, kRate);
    queued_ += kChunk;
  }
  len_ = queued_ > 2 * kChunk ? queued_ - 2 * kChunk : 0;
  if (queued_ + kChunk > cap_) stopRecording();
#else
  // Эмулятор: «голос» — гармоники с плавающей громкостью и немного шума.
  const size_t target = std::min(cap_, size_t((lgfx::millis() - recStart_) * kRate / 1000));
  for (; len_ < target; ++len_) {
    const float t = float(len_) / kRate;
    const float env = fmaxf(0.f, sinf(t * 3.1f)) * (0.6f + 0.4f * sinf(t * 11.f));
    const float v = sinf(t * 2.f * 3.14159f * (180.f + 40.f * sinf(t * 2.f))) +
                    0.4f * sinf(t * 2.f * 3.14159f * 520.f) + 0.1f * (rand() % 200 - 100) / 100.f;
    buf_[len_] = int16_t(v * env * 6000.f);
  }
  queued_ = len_;
  if (len_ >= cap_) stopRecording();
#endif
}

void RecorderApp::stopRecording() {
#if defined(ARDUINO)
  // Дождаться, пока микрофон допишет очередь, — иначе хвост останется пустым.
  const uint32_t t0 = lgfx::millis();
  while (M5.Mic.isRecording() && lgfx::millis() - t0 < 300) lgfx::delay(1);
  len_ = queued_;
  M5.Mic.end();
  sound::restoreSpeaker();
#endif
  // Нормализация: тихий микрофон дотягиваем до нормальной громкости.
  int peak = 1;
  for (size_t i = 0; i < len_; ++i) peak = std::max(peak, abs(int(buf_[i])));
  gain_ = std::min(10.f, 26000.f / peak);
  state_ = len_ > kChunk ? State::Ready : State::Empty;
  dirty_ = true;
}

// ---------------------------------------------------------------------------
// Проигрывание
// ---------------------------------------------------------------------------

int16_t RecorderApp::sampleAt(size_t i) const {
  if (i >= len_) return 0;
  return kEffects[effect_].reverse ? buf_[len_ - 1 - i] : buf_[i];
}

void RecorderApp::fillChunk(int16_t* out, size_t from, size_t n) {
  const Effect& e = kEffects[effect_];
  const size_t d1 = kRate * 18 / 100, d2 = kRate * 36 / 100;  // задержки эха
  for (size_t k = 0; k < n; ++k) {
    const size_t i = from + k;
    float v = sampleAt(i);
    if (e.echo) {
      if (i >= d1) v += 0.55f * sampleAt(i - d1);
      if (i >= d2) v += 0.3f * sampleAt(i - d2);
      v *= 0.7f;
    }
    if (e.robot) {
      ringPhase_ += 75.f / kRate;  // 75 Гц — «жестяной» голос
      ringPhase_ -= floorf(ringPhase_);
      v *= 1.4f * sinf(ringPhase_ * 6.2831853f);
    }
    v *= gain_;
    out[k] = int16_t(std::max(-32000.f, std::min(32000.f, v)));
  }
}

void RecorderApp::startPlayback() {
  if (len_ <= kChunk) return;
#if defined(ARDUINO)
  M5.Speaker.stop(kPlayCh);
#endif
  playPos_ = 0;
  outIdx_ = 0;
  ringPhase_ = 0.f;
  playStart_ = lgfx::millis();
  state_ = State::Playing;
}

void RecorderApp::pumpPlayback() {
  const Effect& e = kEffects[effect_];
#if defined(ARDUINO)
  // Три буфера по кругу: один играет, второй в очереди, третий заполняем.
  while (playPos_ < len_ && M5.Speaker.isPlaying(kPlayCh) < 2) {
    const size_t n = std::min(size_t(kChunk), len_ - playPos_);
    fillChunk(out_[outIdx_], playPos_, n);
    M5.Speaker.playRaw(out_[outIdx_], n, uint32_t(kRate * e.speed), false, 1, kPlayCh, false);
    outIdx_ = (outIdx_ + 1) % 3;
    playPos_ += n;
  }
  if (playPos_ >= len_ && !M5.Speaker.isPlaying(kPlayCh)) state_ = State::Ready;
#else
  playPos_ = std::min(len_, size_t((lgfx::millis() - playStart_) * kRate * e.speed / 1000));
  if (playPos_ >= len_) state_ = State::Ready;
#endif
}

void RecorderApp::stopPlayback() {
#if defined(ARDUINO)
  M5.Speaker.stop(kPlayCh);
#endif
  state_ = State::Ready;
}

// ---------------------------------------------------------------------------
// Экран
// ---------------------------------------------------------------------------

bool RecorderApp::render(M5Canvas& g) {
  if (state_ == State::Recording) pumpRecording();
  if (state_ == State::Playing) pumpPlayback();

  const bool live = state_ == State::Recording || state_ == State::Playing;
  const uint32_t now = lgfx::millis();
  if (!dirty_ && !(live && now - lastDraw_ >= 50)) return false;
  dirty_ = false;
  lastDraw_ = now;

  gfx::Surface s = gfx::surfaceOf(g);
  if (!s) return false;
  gfx::clearScreen(s);
  const Rgb accent = settings.accent();
  const float w = float(s.w), cx = w * 0.5f;

  char badge[20];
  const float secs = float(len_) / kRate;
  switch (state_) {
    case State::Recording: snprintf(badge, sizeof(badge), "REC %.1fs", secs); break;
    case State::Playing:   snprintf(badge, sizeof(badge), "play"); break;
    case State::Ready:     snprintf(badge, sizeof(badge), "%.1fs", secs); break;
    default:               snprintf(badge, sizeof(badge), "max %us", unsigned(cap_ / kRate)); break;
  }
  gfx::header(g, s, "Recorder", badge, accent);

  if (!buf_) {
    gfx::textAA(g, "Not enough memory", cx, 60.f, kFont, 0.56f, kInkDim);
    return true;
  }

  // Волна: на каждый столбец экрана — размах отсчётов. Пока пишем, шкала —
  // вся доступная длина, чтобы было видно, сколько осталось.
  const float x0 = gfx::kUiPad + 2.f, x1 = w - gfx::kUiPad - 2.f;
  const float mid = (kWaveTop + kWaveBottom) * 0.5f, half = (kWaveBottom - kWaveTop) * 0.5f;
  gfx::fillRoundRect(s, x0, mid, x1, mid, 0.f, kInkDim, 0.5f);
  const size_t span = state_ == State::Recording ? cap_ : std::max(len_, size_t(kRate));
  const int cols = int(x1 - x0);
  const float k = (state_ == State::Recording ? 3.f : gain_) / 32768.f;
  for (int c = 0; c < cols; ++c) {
    const size_t a = span * c / cols, b = std::min(len_, span * (c + 1) / cols);
    if (a >= b) continue;
    int lo = 0, hi = 0;
    for (size_t i = a; i < b; i += 2) {
      lo = std::min(lo, int(buf_[i]));
      hi = std::max(hi, int(buf_[i]));
    }
    const float y0 = mid - std::min(1.f, hi * k) * half, y1 = mid - std::max(-1.f, lo * k) * half;
    gfx::fillRoundRect(s, x0 + c, y0, x0 + c, std::max(y0, y1), 0.f, accent, 0.9f);
  }

  // Где сейчас проигрывание (задом наперёд — справа налево).
  if (state_ == State::Playing && len_) {
    const float p = float(playPos_) / float(len_);
    const float frac = kEffects[effect_].reverse ? 1.f - p : p;
    const float px = x0 + (x1 - x0) * float(len_) / float(span) * frac;
    gfx::fillRoundRect(s, px, kWaveTop - 2.f, px + 1.f, kWaveBottom + 2.f, 0.f, kInk, 1.f);
  }
  if (state_ == State::Recording && ((now / 400) & 1))
    gfx::fillCircle(s, x1 - 4.f, kWaveTop + 4.f, 4.f, gfx::rgb(0xFF3B30));
  if (state_ == State::Empty)
    gfx::textAA(g, "press OK to record", cx, mid, kFont, 0.5f, kInkDim);

  // Эффект: «‹ Reverse ›».
  char eff[24];
  snprintf(eff, sizeof(eff), "< %s >", kEffects[effect_].name);
  gfx::textAA(g, eff, cx, 106.f, kBoldFont, 0.62f, accent);

  const char* hint = state_ == State::Recording ? "OK stop"
                     : state_ == State::Playing ? "PWR stop   NEXT effect"
                     : state_ == State::Ready   ? "OK rec   NEXT effect   PWR play"
                                                : "OK rec   NEXT effect";
  gfx::hint(g, s, hint);
  return true;
}

}  // namespace hyper
