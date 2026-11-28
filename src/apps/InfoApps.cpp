#include "InfoApps.h"

#include <stdio.h>

#include "../core/Settings.h"

#if !defined(ARDUINO)
#include <time.h>
#endif

namespace hyper {
namespace {

using gfx::kInk;
using gfx::kInkDim;
using gfx::Rgb;

const lgfx::IFont* const kBigFont = &fonts::FreeSansBold24pt7b;
const lgfx::IFont* const kFont = gfx::kUiFont;
const lgfx::IFont* const kBoldFont = gfx::kUiBoldFont;

const char* const kWeekDays[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
const char* const kMonths[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                               "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

struct Wall {
  int h = 0, m = 0, s = 0;
  int day = 0, month = 1, weekDay = 0;
  bool valid = false;
};

// Время берём из часов реального времени, а когда их нет (или они не заведены)
// — считаем от момента включения, чтобы экран всё равно был осмысленным.
Wall wallClock() {
  Wall w;
#if defined(ARDUINO)
  if (M5.Rtc.isEnabled()) {
    const auto t = M5.Rtc.getTime();
    const auto d = M5.Rtc.getDate();
    w = {t.hours, t.minutes, t.seconds, d.date, d.month, d.weekDay, true};
    return w;
  }
#else
  const time_t now = time(nullptr);
  if (const tm* lt = localtime(&now)) {
    w = {lt->tm_hour, lt->tm_min, lt->tm_sec, lt->tm_mday, lt->tm_mon + 1, lt->tm_wday, true};
    return w;
  }
#endif
  const uint32_t up = lgfx::millis() / 1000;
  w = {int(up / 3600 % 24), int(up / 60 % 60), int(up % 60), 0, 1, 0, false};
  return w;
}

const char* const kSysTitles[] = {"Battery", "Voltage", "Charging", "CPU", "Free RAM", "Uptime"};

}  // namespace

// ---------------------------------------------------------------------------
// Часы и секундомер
// ---------------------------------------------------------------------------

void ClockApp::onEnter() {
  dirty_ = true;
  lastSecond_ = -1;
}

void ClockApp::onNext() {
  running_ = false;
  accumulated_ = 0;
  dirty_ = true;
}

void ClockApp::onSelect() {
  if (running_) {
    accumulated_ += lgfx::millis() - startedAt_;
  } else {
    startedAt_ = lgfx::millis();
  }
  running_ = !running_;
  dirty_ = true;
}

uint32_t ClockApp::elapsed() const {
  return accumulated_ + (running_ ? lgfx::millis() - startedAt_ : 0);
}

bool ClockApp::render(M5Canvas& g) {
  const Wall w = wallClock();
  const uint32_t sw = elapsed();
  // Перерисовываем раз в секунду, а с запущенным секундомером — раз в 50 мс,
  // чтобы были видны сотые.
  const bool tick = w.s != lastSecond_ || (running_ && lgfx::millis() - lastShown_ >= 50);
  if (!dirty_ && !tick) return false;
  lastSecond_ = w.s;
  lastShown_ = lgfx::millis();
  dirty_ = false;

  gfx::Surface s = gfx::surfaceOf(g);
  if (!s) return false;
  gfx::clearScreen(s);

  const Rgb accent = settings.accent();
  const float cx = s.w * 0.5f;
  gfx::header(g, s, "Clock", running_ ? "running" : "", accent);

  // Часы с минутами крупно, секунды мельче сбоку; центрируем всю группу,
  // иначе она уезжает влево на ширину секунд.
  char hhmm[8], sec[4];
  snprintf(hhmm, sizeof(hhmm), "%02d:%02d", w.h, w.m);
  snprintf(sec, sizeof(sec), "%02d", w.s);
  constexpr float kBigZoom = 0.9f, kSecZoom = 0.66f, kSecGap = 7.f;
  const float wBig = gfx::textWidth(hhmm, kBigFont, kBigZoom);
  const float wSec = gfx::textWidth(sec, kBoldFont, kSecZoom);
  const float left = cx - (wBig + kSecGap + wSec) * 0.5f;
  gfx::textAA(g, hhmm, left, 48.f, kBigFont, kBigZoom, kInk, gfx::Align::Left);
  gfx::textAA(g, sec, left + wBig + kSecGap, 56.f, kBoldFont, kSecZoom, accent, gfx::Align::Left);

  char buf[32];
  if (w.valid) {
    snprintf(buf, sizeof(buf), "%s, %d %s", kWeekDays[w.weekDay % 7], w.day,
             kMonths[(w.month - 1) % 12]);
  } else {
    snprintf(buf, sizeof(buf), "since boot");
  }
  gfx::textAA(g, buf, cx, 75.f, kFont, 0.52f, kInkDim);

  // Секундомер: на ходу — полоса акцентом с чёрными цифрами, на паузе контур.
  constexpr float kSwTop = 88.f, kSwBottom = 110.f;
  snprintf(buf, sizeof(buf), "%02u:%02u.%02u", sw / 60000, sw / 1000 % 60, sw % 1000 / 10);
  if (running_) {
    gfx::selectRow(s, gfx::kUiPad, kSwTop, s.w - gfx::kUiPad - 1.f, kSwBottom, accent);
  } else {
    gfx::strokeRoundRect(s, gfx::kUiPad, kSwTop, s.w - gfx::kUiPad - 1.f, kSwBottom, 0.f, 1.f,
                         accent, 0.45f);
  }
  gfx::textAA(g, buf, cx, (kSwTop + kSwBottom) * 0.5f, kBoldFont, 0.66f,
              running_ ? accent : kInkDim);

  gfx::hint(g, s, running_ ? "OK stop   NEXT reset   PWR back" : "OK start   NEXT reset   PWR back");
  return true;
}

// ---------------------------------------------------------------------------
// Система и батарея
// ---------------------------------------------------------------------------

void SysInfoApp::onEnter() {
  list_.reset();
  lastRefresh_ = 0;
  refresh();
}

void SysInfoApp::onSelect() {
  if (list_.selected() == kRows - 1) requestExit();  // «Back»
}

void SysInfoApp::refresh() {
  const int pct = M5.Power.getBatteryLevel();
  if (pct >= 0) {
    snprintf(values_[0], sizeof(values_[0]), "%d%%", pct);
  } else {
    snprintf(values_[0], sizeof(values_[0]), "n/a");
  }

  const int mv = M5.Power.getBatteryVoltage();
  if (mv > 0) {
    snprintf(values_[1], sizeof(values_[1]), "%d.%02d V", mv / 1000, mv % 1000 / 10);
  } else {
    snprintf(values_[1], sizeof(values_[1]), "n/a");
  }

  snprintf(values_[2], sizeof(values_[2]), "%s", M5.Power.isCharging() ? "yes" : "no");

#if defined(ARDUINO)
  snprintf(values_[3], sizeof(values_[3]), "%u MHz", unsigned(getCpuFrequencyMhz()));
  snprintf(values_[4], sizeof(values_[4]), "%u KB", unsigned(ESP.getFreeHeap() / 1024));
#else
  snprintf(values_[3], sizeof(values_[3]), "host");
  snprintf(values_[4], sizeof(values_[4]), "n/a");
#endif

  const uint32_t up = lgfx::millis() / 1000;
  snprintf(values_[5], sizeof(values_[5]), "%02u:%02u:%02u", up / 3600, up / 60 % 60, up % 60);

  list_.markDirty();
  lastRefresh_ = lgfx::millis();
}

bool SysInfoApp::render(M5Canvas& g) {
  if (lgfx::millis() - lastRefresh_ >= 1000) refresh();
  return list_.draw(
      g, "System", "", kRows,
      [](void* ctx, int i) -> ListRow {
        auto* self = static_cast<SysInfoApp*>(ctx);
        if (i == kRows - 1) return {"Back", "", -1};
        return {kSysTitles[i], self->values_[i], -1};
      },
      this, "");
}

}  // namespace hyper
