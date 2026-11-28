#pragma once
//
// RecorderApp — диктофон с приколами.
//
// Пишет с микрофона (8 кГц), показывает волну и проигрывает с эффектом:
//   Normal   — как есть;
//   Reverse  — задом наперёд;
//   Rewind   — задом наперёд и быстро, как перемотка кассеты;
//   Fast / Chipmunk — быстрее и выше, «бурундук»;
//   Slow / Deep     — медленнее и ниже, «великан»;
//   Robot    — кольцевая модуляция, металлический голос;
//   Echo     — эхо в пустом зале.
//
// Кнопки: OK — запись / стоп, боковая — следующий эффект, нижняя — играть /
// стоп, удержание OK — выход. Запись живёт только в памяти, до выхода.
//
// Длина записи зависит от свободной памяти: с PSRAM — до 20 с, без неё —
// сколько поместится (обычно 6–10 с).
//
#include "../ui/AppScreen.h"

namespace hyper {

class RecorderApp : public AppScreen {
 public:
  void onEnter() override;
  void onReveal() override { dirty_ = true; }
  void onNext() override;    // следующий эффект
  void onPrev() override;    // играть / стоп
  void onSelect() override;  // запись / стоп
  void onBack() override;
  bool render(M5Canvas& g) override;

 private:
  enum class State : uint8_t { Empty, Recording, Ready, Playing };

  static constexpr int kChunk = 256;   // отсчётов в одном куске записи и проигрывания

  void startRecording();
  void stopRecording();
  void startPlayback();
  void stopPlayback();
  void pumpRecording();
  void pumpPlayback();
  int16_t sampleAt(size_t playIdx) const;  // отсчёт исходника в порядке проигрывания
  void fillChunk(int16_t* out, size_t from, size_t n);

  int16_t* buf_ = nullptr;
  size_t   cap_ = 0;        // сколько отсчётов помещается
  size_t   len_ = 0;        // сколько записано
  size_t   queued_ = 0;     // запись: сколько отдано микрофону
  size_t   playPos_ = 0;    // проигрывание: сколько отдано динамику
  uint32_t playStart_ = 0;
  uint32_t recStart_ = 0;
  float    gain_ = 1.f;     // нормализация громкости после записи
  float    ringPhase_ = 0.f;
  int16_t  out_[3][kChunk];
  int      outIdx_ = 0;
  uint8_t  effect_ = 0;
  State    state_ = State::Empty;
  uint32_t lastDraw_ = 0;
  bool     dirty_ = true;
};

}  // namespace hyper
