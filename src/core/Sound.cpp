#include "Sound.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <M5Unified.h>

#if defined(ARDUINO)
#include <LittleFS.h>
#endif

namespace hyper {
namespace sound {
namespace {

constexpr uint32_t kSynthRate = 16000;
constexpr int kMelodyCh = 0;   // звук включения и мелодии
constexpr int kClickCh = 1;    // щелчки — отдельно, чтобы не обрывать мелодию

struct Note {
  float freq;      // 0 — пауза
  uint16_t ms;
};

enum class Wave : uint8_t { Sine, Square };

const Note kChime[] = {{1318.5f, 90}, {1568.f, 90}, {2093.f, 90}, {2637.f, 320}};
const Note kRetro[] = {{523.3f, 55}, {659.3f, 55}, {784.f, 55}, {1046.5f, 55},
                       {0.f, 30},    {1046.5f, 70}, {1568.f, 180}};
const Note kBeep[] = {{1000.f, 130}};

int16_t* melody_ = nullptr;   // буфер синтезированной мелодии
size_t melodyLen_ = 0;
uint8_t* wavBoot_ = nullptr;  // свой звук включения: живёт, пока играет
uint8_t* wavClick_ = nullptr; // свой щелчок: кэш на всё время работы
size_t wavClickLen_ = 0;
bool fsOk_ = false;
bool speakerOn_ = false;

#if defined(ARDUINO)
uint8_t* loadFile(const char* path, size_t* len, size_t maxLen) {
  if (!fsOk_ || !LittleFS.exists(path)) return nullptr;
  File f = LittleFS.open(path, "r");
  if (!f) return nullptr;
  const size_t n = f.size();
  if (n < 44 || n > maxLen) {
    f.close();
    return nullptr;
  }
  auto* buf = static_cast<uint8_t*>(malloc(n));
  if (buf && f.read(buf, n) != n) {
    free(buf);
    buf = nullptr;
  }
  f.close();
  if (buf && len) *len = n;
  return buf;
}
#endif

// Синтез последовательности нот: короткая атака и плавное затухание каждой.
void synth(const Note* notes, int count, Wave wave) {
#if defined(ARDUINO)
  M5.Speaker.stop(kMelodyCh);  // буфер сейчас перепишем — старый звук не доигрывать
#endif
  size_t total = 0;
  for (int i = 0; i < count; ++i) total += kSynthRate * notes[i].ms / 1000;
  if (total > melodyLen_) {
    free(melody_);
    melody_ = static_cast<int16_t*>(malloc(total * sizeof(int16_t)));
    melodyLen_ = melody_ ? total : 0;
  }
  if (!melody_) return;
  size_t pos = 0;
  float phase = 0.f;
  for (int i = 0; i < count; ++i) {
    const size_t n = kSynthRate * notes[i].ms / 1000;
    const float step = notes[i].freq / kSynthRate;
    for (size_t k = 0; k < n; ++k, ++pos) {
      if (notes[i].freq <= 0.f) {
        melody_[pos] = 0;
        continue;
      }
      phase += step;
      phase -= floorf(phase);
      const float t = float(k) / kSynthRate;
      const float env = fminf(1.f, t / 0.004f) * expf(-t * 7.f);
      const float v = wave == Wave::Sine ? sinf(phase * 6.2831853f) : (phase < 0.5f ? 0.6f : -0.6f);
      melody_[pos] = int16_t(v * env * 14000.f);
    }
  }
#if defined(ARDUINO)
  M5.Speaker.playRaw(melody_, pos, kSynthRate, false, 1, kMelodyCh, true);
#endif
}

}  // namespace

void begin() {
#if defined(ARDUINO)
  // Первый запуск: раздел пустой — форматируем (пару секунд, один раз).
  fsOk_ = LittleFS.begin(true);
  speakerOn_ = M5.Speaker.begin();
  applyVolume();
#endif
}

void applyVolume() {
#if defined(ARDUINO)
  M5.Speaker.setVolume(settings.volume());
#endif
}

void tick() {
#if defined(ARDUINO)
  if (wavBoot_ && !M5.Speaker.isPlaying(kMelodyCh)) {
    free(wavBoot_);
    wavBoot_ = nullptr;
  }
#endif
}

void playBoot(BootSound s) {
  if (!speakerOn_) return;
  switch (s) {
    case BootSound::Chime: synth(kChime, sizeof(kChime) / sizeof(*kChime), Wave::Sine); break;
    case BootSound::Retro: synth(kRetro, sizeof(kRetro) / sizeof(*kRetro), Wave::Square); break;
    case BootSound::Beep:  synth(kBeep, 1, Wave::Sine); break;
    case BootSound::Custom: {
#if defined(ARDUINO)
      M5.Speaker.stop(kMelodyCh);
      free(wavBoot_);
      size_t n = 0;
      wavBoot_ = loadFile(kBootFile, &n, 300 * 1024);
      if (wavBoot_) {
        M5.Speaker.playWav(wavBoot_, n, 1, kMelodyCh, true);
      } else {
        synth(kChime, sizeof(kChime) / sizeof(*kChime), Wave::Sine);  // файла нет
      }
#endif
      break;
    }
    default: break;
  }
}

void boot() { playBoot(settings.bootSound()); }

void playClick(ClickSound s) {
  if (!speakerOn_) return;
#if defined(ARDUINO)
  switch (s) {
    case ClickSound::Soft:  M5.Speaker.tone(2400, 8, kClickCh, true); break;
    case ClickSound::Retro: M5.Speaker.tone(880, 18, kClickCh, true); break;
    case ClickSound::Custom:
      if (!wavClick_) wavClick_ = loadFile(kClickFile, &wavClickLen_, 48 * 1024);
      if (wavClick_) {
        M5.Speaker.playWav(wavClick_, wavClickLen_, 1, kClickCh, true);
      } else {
        M5.Speaker.tone(2400, 8, kClickCh, true);
      }
      break;
    default: break;
  }
#else
  (void)s;
#endif
}

void click() { playClick(settings.clickSound()); }

bool fsReady() { return fsOk_; }

bool hasFile(const char* path) { return fileSize(path) > 0; }

size_t fileSize(const char* path) {
#if defined(ARDUINO)
  if (!fsOk_ || !LittleFS.exists(path)) return 0;
  File f = LittleFS.open(path, "r");
  const size_t n = f ? f.size() : 0;
  if (f) f.close();
  return n;
#else
  (void)path;
  return 0;
#endif
}

void forgetCustom() {
#if defined(ARDUINO)
  if (wavClick_) {
    M5.Speaker.stop(kClickCh);
    free(wavClick_);
    wavClick_ = nullptr;
  }
#endif
}

bool removeFile(const char* path) {
#if defined(ARDUINO)
  if (strcmp(path, kClickFile) == 0) forgetCustom();
  return fsOk_ && LittleFS.remove(path);
#else
  (void)path;
  return false;
#endif
}

void releaseSpeaker() {
#if defined(ARDUINO)
  M5.Speaker.stop();
  M5.Speaker.end();
  speakerOn_ = false;
#endif
}

void restoreSpeaker() {
#if defined(ARDUINO)
  speakerOn_ = M5.Speaker.begin();
  applyVolume();
  // Свой щелчок могли заменить, пока динамик был занят, — перечитаем.
  free(wavClick_);
  wavClick_ = nullptr;
#endif
}

}  // namespace sound
}  // namespace hyper
