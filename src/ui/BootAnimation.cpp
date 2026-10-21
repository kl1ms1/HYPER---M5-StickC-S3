#include "BootAnimation.h"

#include <stdio.h>
#include <string.h>

#include "../core/Input.h"
#include "../core/Settings.h"
#include "Gfx.h"

namespace hyper {
namespace {

using gfx::Rgb;

// Консольная сетка: моноширинный 6x8 даёт 40 колонок на 240 точках.
const lgfx::IFont* const kFont = &fonts::Font0;
constexpr float kCharW = 6.f;
constexpr float kLineH = 9.f;
constexpr float kLeft = 3.f;
constexpr float kTop = 4.f;
constexpr int kRows = 14;          // строк помещается на экран

constexpr char kPrompt[] = "$ ";
constexpr char kCommand[] = "astra os";
constexpr int kCommandLen = sizeof(kCommand) - 1;

// Тайминги, мс от начала.
constexpr uint32_t kPromptDur = 420;                 // мигает пустой курсор
constexpr uint32_t kTypeStep = 85;                   // буква команды
constexpr uint32_t kTypeDur = kCommandLen * kTypeStep;
constexpr uint32_t kHoldDur = 300;                   // пауза перед Enter
constexpr uint32_t kEnterAt = kPromptDur + kTypeDur + kHoldDur;
constexpr uint32_t kLogStep = 72;                    // строка лога
constexpr uint32_t kBlinkPeriod = 420;               // мигание курсора

struct LogLine {
  const char* ts;
  const char* msg;
};

// Лог намеренно длиннее экрана: когда строки упираются в низ, он начинает
// прокручиваться, и это читается как настоящая загрузка.
const LogLine kLog[] = {
    {"[ 0.000]", "astra os v0.1"},
    {"[ 0.004]", "boot: esp32-s3 rev 0.2"},
    {"[ 0.009]", "cpu0: 240 mhz, 2 cores"},
    {"[ 0.015]", "flash: 8 mb"},
    {"[ 0.022]", "heap: 312 kb free"},
    {"[ 0.031]", "nvs: mount ok"},
    {"[ 0.038]", "settings: 6 keys loaded"},
    {"[ 0.047]", "spi2: st7789 240x135"},
    {"[ 0.055]", "display: ok"},
    {"[ 0.064]", "pmu: battery ok"},
    {"[ 0.073]", "input: btn a/b/pwr ok"},
    {"[ 0.085]", "rtc: sync"},
    {"[ 0.097]", "wifi: phy init, idle"},
    {"[ 0.112]", "ble: controller idle"},
    {"[ 0.126]", "apps: 6 registered"},
    {"[ 0.140]", "ui: launcher ready"},
    {"[ 0.151]", "boot complete"},
};
constexpr int kLogCount = sizeof(kLog) / sizeof(*kLog);

constexpr uint32_t kLogDur = kLogCount * kLogStep;
constexpr uint32_t kSettleDur = 220;                 // пауза после лога
constexpr uint32_t kFlashOn = 90, kFlashOff = 110;   // одно мигание
constexpr uint32_t kFlashAt = kEnterAt + kLogDur + kSettleDur;
constexpr uint32_t kFlashDur = 2 * (kFlashOn + kFlashOff);
constexpr uint32_t kTotalDur = kFlashAt + kFlashDur;

// Моноширинный шрифт рисуем как есть: прозрачность размывает тонкие штрихи,
// поэтому приглушаем не альфой, а самим цветом на чёрном фоне.
void putText(M5Canvas& g, const char* text, float x, float y, Rgb col) {
  gfx::textAA(g, text, x, y, kFont, 1.f, col, gfx::Align::Left);
}

void putCursor(gfx::Surface s, float col, float row, Rgb accent) {
  const float x = kLeft + col * kCharW, y = kTop + row * kLineH;
  gfx::fillRoundRect(s, x, y, x + kCharW - 2.f, y + 7.f, 0.f, accent, 1.f);
}

}  // namespace

void BootAnimation::play(M5GFX& display, float speed) {
  if (speed <= 0.01f) return;

  M5Canvas canvas(&display);
  canvas.setColorDepth(16);
  if (!canvas.createSprite(display.width(), display.height())) return;
  gfx::Surface frame = gfx::surfaceOf(canvas);
  if (!frame) return;

  const Rgb accent = settings.accent();
  const Rgb dim = gfx::mix(gfx::kBlack, accent, 0.45f);   // отметки времени
  const Rgb bright = gfx::mix(accent, {255, 255, 255}, 0.35f);

  char line[48];
  uint32_t start = lgfx::millis();
  for (;;) {
    uint32_t t = uint32_t((lgfx::millis() - start) * speed);

    input::update();
    if (t < kFlashAt && input::anyPressed()) {
      start -= uint32_t((kFlashAt - t) / speed);  // перемотать к миганию
      t = kFlashAt;
    }
    if (t >= kTotalDur) break;

    gfx::clearScreen(frame);

    // Мигание в конце: заливка цветом темы на весь экран.
    if (t >= kFlashAt) {
      const uint32_t f = (t - kFlashAt) % (kFlashOn + kFlashOff);
      if (f < kFlashOn)
        gfx::fillRoundRect(frame, 0.f, 0.f, float(frame.w - 1), float(frame.h - 1), 0.f, accent,
                           1.f);
      canvas.pushSprite(0, 0);
      lgfx::delay(1);
      continue;
    }

    // Сколько букв команды уже набрано.
    const int typed = t < kPromptDur
                          ? 0
                          : std::min(kCommandLen, int((t - kPromptDur) / kTypeStep) + 1);
    snprintf(line, sizeof(line), "%s%.*s", kPrompt, typed, kCommand);

    // Сколько строк лога уже вывелось.
    const int logShown =
        t < kEnterAt ? 0 : std::min(kLogCount, int((t - kEnterAt) / kLogStep) + 1);

    // Всего строк на экране: командная плюс лог. Переполнение — прокрутка.
    const int totalLines = 1 + logShown;
    const int firstLine = std::max(0, totalLines - kRows);

    int row = 0;
    if (firstLine == 0) {
      putText(canvas, line, kLeft, kTop, bright);
      ++row;
    }
    for (int i = std::max(0, firstLine - 1); i < logShown; ++i, ++row) {
      const float y = kTop + row * kLineH;
      putText(canvas, kLog[i].ts, kLeft, y, dim);
      putText(canvas, kLog[i].msg, kLeft + 9 * kCharW, y, accent);
    }

    // Курсор: мигает, пока набирается команда, и стоит в конце лога после.
    const bool blinkOn = ((t / kBlinkPeriod) & 1) == 0;
    if (t < kEnterAt) {
      if (blinkOn) putCursor(frame, float(strlen(line)), 0.f, accent);
    } else if (blinkOn && logShown >= kLogCount) {
      putCursor(frame, 0.f, float(row), accent);
    }

    canvas.pushSprite(0, 0);
    lgfx::delay(1);  // отдать время системным задачам
  }

  display.fillScreen(TFT_BLACK);
}

}  // namespace hyper
