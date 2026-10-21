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
constexpr int kOkCol = 36;         // колонка, где выравнивается «ok»

// Набранная команда — крупно и остаётся шапкой, пока бежит лог.
const lgfx::IFont* const kCmdFont = &fonts::FreeSansBold18pt7b;
constexpr float kCmdZoom = 0.7f;
constexpr float kCmdCy = 19.f;

constexpr float kLogTop = 36.f;
constexpr int kRows = 11;          // строк лога помещается под шапкой

constexpr char kPrompt[] = "$ ";
constexpr char kCommand[] = "Astra OS";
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
  bool ok = false;   // дописать «ok» ровной колонкой справа
};

// Лог намеренно длиннее экрана: когда строки упираются в низ, он начинает
// прокручиваться, и это читается как настоящая загрузка.
const LogLine kLog[] = {
    {"[ 0.000]", "Astra OS v0.1"},
    {"[ 0.006]", "esp32-s3 @ 240 mhz"},
    {"[ 0.014]", "flash 8 mb, heap 312 kb"},
    {"[ 0.023]", "nvs: settings loaded"},
    {"[ 0.031]", "display: st7789 240x135"},
    {"[ 0.042]", "input: btn a/b/pwr"},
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
constexpr uint32_t kFlashDur = 2 * (kFlashOn + kFlashOff);
constexpr uint32_t kTotalDur = kFlashAt + kFlashDur;

// Моноширинный шрифт рисуем как есть: прозрачность размывает тонкие штрихи,
// поэтому приглушаем не альфой, а самим цветом на чёрном фоне.
void putText(M5Canvas& g, const char* text, float x, float y, Rgb col) {
  gfx::textAA(g, text, x, y, kFont, 1.f, col, gfx::Align::Left);
}

void putCursor(gfx::Surface s, float col, float row, Rgb accent) {
  const float x = kLeft + col * kCharW, y = kLogTop + row * kLineH;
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

    // Команда — крупной шапкой, она остаётся на месте, пока бежит лог.
    gfx::textAA(canvas, line, kLeft, kCmdCy, kCmdFont, kCmdZoom, bright, gfx::Align::Left);

    const bool blinkOn = ((t / kBlinkPeriod) & 1) == 0;
    if (t < kEnterAt && blinkOn) {
      const float x = kLeft + gfx::textWidth(line, kCmdFont, kCmdZoom) + 2.f;
      gfx::fillRoundRect(frame, x, kCmdCy - 9.f, x + 8.f, kCmdCy + 8.f, 0.f, accent, 1.f);
    }

    // Сколько строк лога уже вывелось; лишние уезжают вверх.
    const int logShown =
        t < kEnterAt ? 0 : std::min(kLogCount, int((t - kEnterAt) / kLogStep) + 1);
    const int firstLine = std::max(0, logShown - kRows);

    int row = 0;
    for (int i = firstLine; i < logShown; ++i, ++row) {
      const float y = kLogTop + row * kLineH;
      putText(canvas, kLog[i].ts, kLeft, y, dim);
      putText(canvas, kLog[i].msg, kLeft + 9 * kCharW, y, accent);
      if (kLog[i].ok) putText(canvas, "ok", kLeft + kOkCol * kCharW, y, bright);
    }

    // После лога курсор ждёт в начале следующей строки.
    if (t >= kEnterAt && blinkOn && logShown >= kLogCount && row < kRows)
      putCursor(frame, 0.f, float(row), accent);

    canvas.pushSprite(0, 0);
    lgfx::delay(1);  // отдать время системным задачам
  }

  display.fillScreen(TFT_BLACK);
}

}  // namespace hyper
