#include "ToolApps.h"

#include "../core/Settings.h"

namespace hyper {
namespace {

using gfx::Rgb;
using gfx::rgb;

// Тёплый и красный оттенки не слепят в темноте, красный ещё и не сбивает
// привыкшие к темноте глаза.
const uint32_t kTints[] = {0xFFFFFF, 0xFFE0B0, 0xFF4030};
const char* const kTintNames[] = {"white", "warm", "red"};
const uint8_t kLevels[] = {64, 128, 192, 255};

const lgfx::IFont* const kFont = &fonts::FreeSans12pt7b;

}  // namespace

void TorchApp::onEnter() {
  dirty_ = true;
  M5.Display.setBrightness(kLevels[level_]);
}

void TorchApp::onNext() {
  level_ = uint8_t((level_ + 1) % (sizeof(kLevels) / sizeof(*kLevels)));
  M5.Display.setBrightness(kLevels[level_]);
  dirty_ = true;
}

void TorchApp::onSelect() {
  tint_ = uint8_t((tint_ + 1) % (sizeof(kTints) / sizeof(*kTints)));
  dirty_ = true;
}

void TorchApp::onPrev() {
  M5.Display.setBrightness(settings.brightness());  // вернуть яркость системы
  requestExit();
}

bool TorchApp::render(M5Canvas& g) {
  if (!dirty_) return false;
  dirty_ = false;

  gfx::Surface s = gfx::surfaceOf(g);
  if (!s) return false;

  const Rgb c = gfx::rgb(kTints[tint_]);
  const uint16_t px = gfx::pack565(c);
  for (int i = 0, n = s.w * s.h; i < n; ++i) gfx::storePx(&s.px[i], px);

  // Подсказка тёмным по светлому, чтобы читалась на любом оттенке.
  char buf[48];
  snprintf(buf, sizeof(buf), "%s  %d%%   B tint  A level  PWR back", kTintNames[tint_],
           (level_ + 1) * 25);
  gfx::textAA(g, buf, s.w * 0.5f, s.h - 11.f, kFont, 0.5f, {0, 0, 0}, gfx::Align::Center, 0.45f);
  return true;
}

}  // namespace hyper
