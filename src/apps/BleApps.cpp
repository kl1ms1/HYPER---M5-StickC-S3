#include "BleApps.h"

#include <stdio.h>
#include <string.h>

#include <algorithm>

#include "../core/Radio.h"
#include "../core/Settings.h"

namespace hyper {
namespace {

using gfx::kInk;
using gfx::kInkDim;
using gfx::Rgb;

constexpr uint32_t kScanSeconds = 6;
constexpr uint32_t kRefreshMs = 250;   // как часто подхватывать новые находки
constexpr uint32_t kLostMs = 3000;     // столько не слышно — «потерян»

const lgfx::IFont* const kFont = gfx::kUiFont;
const lgfx::IFont* const kBoldFont = gfx::kUiBoldFont;
const lgfx::IFont* const kBigFont = &fonts::FreeSansBold24pt7b;

// Подпись устройства: имя, а без имени — производитель и хвост адреса.
void deviceLabel(const ble::Dev& d, char* out, size_t n) {
  if (d.name[0]) {
    snprintf(out, n, "%s", d.name);
    return;
  }
  const char* kind = ble::kindName(d.kind);
  const char* vendor = ble::vendorName(d.company);
  const char* tag = kind ? kind : vendor;
  const size_t len = strlen(d.addr);
  const char* tail = len > 5 ? d.addr + len - 5 : d.addr;
  if (tag) {
    snprintf(out, n, "%s %s", tag, tail);
  } else {
    snprintf(out, n, "%s", d.addr);
  }
}

const char* proximity(int rssi) {
  if (rssi >= -50) return "very close";
  if (rssi >= -64) return "close";
  if (rssi >= -76) return "near";
  if (rssi >= -88) return "far";
  return "very far";
}

}  // namespace

// ===========================================================================
// Сканер
// ===========================================================================

void BleScanApp::onEnter() {
  list_.reset();
  startScan();
}

void BleScanApp::startScan() {
  count_ = 0;
  done_ = false;
  lastRefresh_ = 0;
  list_.select(0);
  ble::scanStart(kScanSeconds);
}

void BleScanApp::refresh(bool final) {
  count_ = ble::results(devs_, ble::kMaxDevs);
  // Пока ищем, порядок — по времени находки, чтобы строки не прыгали под
  // курсором. Когда поиск закончен, самые сильные — наверх.
  if (final)
    std::stable_sort(devs_, devs_ + count_,
                     [](const ble::Dev& a, const ble::Dev& b) { return a.rssi > b.rssi; });
  for (int i = 0; i < count_; ++i) {
    deviceLabel(devs_[i], left_[i], sizeof(left_[i]));
    snprintf(right_[i], sizeof(right_[i]), "%d", devs_[i].rssi);
  }
  list_.clampTo(rowCount());
  list_.markDirty();
}

void BleScanApp::onSelect() {
  const int i = list_.selected();
  if (i < count_) {
    detail_.setDevice(devs_[i]);
    openChild(&detail_);
  } else if (i == count_) {
    startScan();
  } else {
    onBack();
  }
}

void BleScanApp::onBack() {
  ble::scanStop();
  requestExit();
}

bool BleScanApp::render(M5Canvas& g) {
  if (!done_) {
    const bool running = ble::scanning();
    if (!running || lgfx::millis() - lastRefresh_ >= kRefreshMs) {
      lastRefresh_ = lgfx::millis();
      refresh(!running);
      done_ = !running;
    }
    if (done_) {
      snprintf(badge_, sizeof(badge_), "%d found", count_);
    } else {
      static const char kSpin[] = "|/-\\";
      snprintf(badge_, sizeof(badge_), "%c %d", kSpin[(lgfx::millis() / 150) % 4], count_);
      list_.markDirty();
    }
  }

  return list_.draw(
      g, "Bluetooth", badge_, rowCount(),
      [](void* ctx, int i) -> ListRow {
        auto* self = static_cast<BleScanApp*>(ctx);
        if (i == self->count_) return {"Rescan", "", -1};
        if (i > self->count_) return {"Back", "", -1};
        return {self->left_[i], self->right_[i], int8_t(radio::bars(self->devs_[i].rssi))};
      },
      this, "");
}

// ===========================================================================
// Подробности об устройстве
// ===========================================================================

namespace {
const char* const kFieldTitles[] = {"Name", "Address", "Signal", "Vendor", "Type", "TX power",
                                    "Services"};
}  // namespace

void BleDeviceApp::setDevice(const ble::Dev& d) {
  dev_ = d;
  snprintf(values_[0], sizeof(values_[0]), "%s", d.name[0] ? d.name : "-");
  snprintf(values_[1], sizeof(values_[1]), "%s", d.addr);
  snprintf(values_[2], sizeof(values_[2]), "%d dBm", d.rssi);
  const char* vendor = ble::vendorName(d.company);
  if (vendor) {
    snprintf(values_[3], sizeof(values_[3]), "%s", vendor);
  } else if (d.company != 0xFFFF) {
    snprintf(values_[3], sizeof(values_[3]), "0x%04X", d.company);
  } else {
    snprintf(values_[3], sizeof(values_[3]), "-");
  }
  const char* kind = ble::kindName(d.kind);
  snprintf(values_[4], sizeof(values_[4]), "%s", kind ? kind : "-");
  if (d.txPower != 127) {
    snprintf(values_[5], sizeof(values_[5]), "%d dBm", d.txPower);
  } else {
    snprintf(values_[5], sizeof(values_[5]), "-");
  }
  snprintf(values_[6], sizeof(values_[6]), "%s", d.services ? "yes" : "no");
}

void BleDeviceApp::onSelect() {
  const int i = list_.selected();
  if (i == kFields) {
    track_.setTarget(dev_);
    openChild(&track_);
  } else if (i > kFields) {
    requestExit();
  }
}

bool BleDeviceApp::render(M5Canvas& g) {
  return list_.draw(
      g, "Device", "", kRows,
      [](void* ctx, int i) -> ListRow {
        auto* self = static_cast<BleDeviceApp*>(ctx);
        if (i == kFields) return {"Track signal", ">", -1};
        if (i > kFields) return {"Back", "", -1};
        ListRow r{kFieldTitles[i], self->values_[i], -1};
        if (i == 2) r.bars = int8_t(radio::bars(self->dev_.rssi));
        return r;
      },
      this, "");
}

// ===========================================================================
// Трекер сигнала
// ===========================================================================

void BleTrackApp::setTarget(const ble::Dev& d) {
  snprintf(addr_, sizeof(addr_), "%s", d.addr);
  deviceLabel(d, title_, sizeof(title_));
}

void BleTrackApp::onEnter() {
  histLen_ = 0;
  rssi_ = -127;
  lost_ = true;
  lastSample_ = 0;
  dirty_ = true;
  ble::trackStart(addr_);
}

void BleTrackApp::onBack() {
  ble::trackStop();
  requestExit();
}

bool BleTrackApp::render(M5Canvas& g) {
  ble::trackTick();

  // Замер пять раз в секунду; старые точки графика уезжают влево.
  const uint32_t now = lgfx::millis();
  if (now - lastSample_ >= 200) {
    lastSample_ = now;
    int r = -127;
    uint32_t age = 0;
    const bool heard = ble::trackSample(&r, &age);
    lost_ = !heard || age > kLostMs;
    if (!lost_) rssi_ = r;
    if (histLen_ == kHistory) {
      memmove(history_, history_ + 1, kHistory - 1);
      --histLen_;
    }
    history_[histLen_++] = int8_t(lost_ ? -127 : rssi_);
    dirty_ = true;
  }
  if (!dirty_) return false;
  dirty_ = false;

  gfx::Surface s = gfx::surfaceOf(g);
  if (!s) return false;
  gfx::clearScreen(s);
  const Rgb accent = settings.accent();
  const float w = float(s.w);
  gfx::header(g, s, "Track", title_, accent);

  // Крупно уровень, справа — словами, насколько близко.
  char buf[16];
  if (lost_) {
    snprintf(buf, sizeof(buf), "--");
  } else {
    snprintf(buf, sizeof(buf), "%d", rssi_);
  }
  gfx::textAA(g, buf, gfx::kUiPad, 47.f, kBigFont, 0.78f, lost_ ? kInkDim : kInk,
              gfx::Align::Left);
  const float numW = gfx::textWidth(buf, kBigFont, 0.78f);
  gfx::textAA(g, "dBm", gfx::kUiPad + numW + 5.f, 55.f, kFont, 0.5f, kInkDim, gfx::Align::Left);
  gfx::textAA(g, lost_ ? "searching" : proximity(rssi_), w - gfx::kUiPad, 47.f, kBoldFont, 0.62f,
              lost_ ? kInkDim : accent, gfx::Align::Right);

  // Шкала: от -100 до -30 dBm.
  constexpr float kMeterY0 = 69.f, kMeterY1 = 77.f;
  const float x0 = gfx::kUiPad, x1 = w - gfx::kUiPad;
  gfx::strokeRoundRect(s, x0, kMeterY0, x1, kMeterY1, 3.f, 1.f, kInkDim, 0.7f);
  if (!lost_) {
    const float k = gfx::clamp01((rssi_ + 100) / 70.f);
    if (k > 0.02f)
      gfx::fillRoundRect(s, x0 + 2.f, kMeterY0 + 2.f, x0 + 2.f + (x1 - x0 - 4.f) * k,
                         kMeterY1 - 2.f, 2.f, accent, 1.f);
  }

  // График последних секунд.
  constexpr float kGraphY0 = 85.f, kGraphY1 = 128.f;
  gfx::fillRoundRect(s, x0, kGraphY1, x1, kGraphY1, 0.f, kInkDim, 0.4f);
  const float step = (x1 - x0) / float(kHistory - 1);
  auto yOf = [&](int r) {
    return kGraphY1 - (kGraphY1 - kGraphY0) * gfx::clamp01((r + 100) / 70.f);
  };
  for (int i = 1; i < histLen_; ++i) {
    if (history_[i - 1] == -127 || history_[i] == -127) continue;
    const float xa = x1 - (histLen_ - i) * step, xb = x1 - (histLen_ - 1 - i) * step;
    gfx::line(s, xa, yOf(history_[i - 1]), xb, yOf(history_[i]), 1.6f, accent, 1.f);
  }
  return true;
}

// ===========================================================================
// Пульт: медиа-клавиши
// ===========================================================================

namespace {

struct RemoteAction {
  const char* name;
  uint16_t media;  // 0 — не медиа-клавиша
};
const RemoteAction kActions[] = {
    {"Play / Pause", ble::kPlayPause}, {"Next track", ble::kNextTrack},
    {"Prev track", ble::kPrevTrack},   {"Volume +", ble::kVolumeUp},
    {"Volume -", ble::kVolumeDown},    {"Mute", ble::kMute},
    {"Camera shutter", ble::kVolumeUp},  // телефоны снимают по Vol+
};
constexpr int kActionCount = sizeof(kActions) / sizeof(*kActions);
constexpr int kPresenterRow = kActionCount;
constexpr int kRemoteRows = kActionCount + 2;  // действия, «Presenter», «Back»

}  // namespace

void BleRemoteApp::onEnter() {
  list_.reset();
  sentRow_ = -1;
  linked_ = false;
  ble::remoteStart();
}

void BleRemoteApp::onBack() {
  ble::remoteStop();
  requestExit();
}

void BleRemoteApp::onSelect() {
  const int i = list_.selected();
  if (i < kActionCount) {
    if (!ble::remoteConnected()) return;
    ble::sendMedia(kActions[i].media);
    sentRow_ = i;
    sentAt_ = lgfx::millis();
    list_.markDirty();
  } else if (i == kPresenterRow) {
    openChild(&presenter_);
  } else {
    onBack();
  }
}

bool BleRemoteApp::render(M5Canvas& g) {
  ble::remoteTick();
  const bool linked = ble::remoteConnected();
  if (linked != linked_) {
    linked_ = linked;
    list_.markDirty();
  }
  if (sentRow_ >= 0 && lgfx::millis() - sentAt_ > 500) {
    sentRow_ = -1;
    list_.markDirty();
  }
  return list_.draw(
      g, "Remote", linked_ ? "linked" : "pairing...", kRemoteRows,
      [](void* ctx, int i) -> ListRow {
        auto* self = static_cast<BleRemoteApp*>(ctx);
        if (i == kPresenterRow) return {"Presenter", ">", -1};
        if (i > kPresenterRow) return {"Back", "", -1};
        const char* right = !self->linked_ ? "-" : (i == self->sentRow_ ? "sent" : "");
        ListRow r{kActions[i].name, right, -1};
        r.accentRight = i == self->sentRow_;
        return r;
      },
      this, "");
}

// ===========================================================================
// Листалка слайдов
// ===========================================================================

void BlePresenterApp::onEnter() {
  ownsRemote_ = !ble::remoteActive();
  ble::remoteStart();
  slide_ = 1;
  lastDir_ = 0;
  started_ = lgfx::millis();
  shownSec_ = -1;
  dirty_ = true;
}

void BlePresenterApp::onBack() {
  if (ownsRemote_) ble::remoteStop();
  requestExit();
}

void BlePresenterApp::send(bool forward) {
  if (!ble::remoteConnected()) return;
  ble::sendKey(forward ? ble::kKeyRight : ble::kKeyLeft);
  slide_ = std::max(1, slide_ + (forward ? 1 : -1));
  lastDir_ = forward ? 1 : -1;
  lastAt_ = lgfx::millis();
  dirty_ = true;
}

void BlePresenterApp::onNext() { send(true); }
void BlePresenterApp::onPrev() { send(false); }
void BlePresenterApp::onSelect() { send(true); }

bool BlePresenterApp::render(M5Canvas& g) {
  ble::remoteTick();
  const bool linked = ble::remoteConnected();
  if (linked != linked_) {
    linked_ = linked;
    dirty_ = true;
  }
  const uint32_t now = lgfx::millis();
  const int sec = int((now - started_) / 1000);
  if (sec != shownSec_) {
    shownSec_ = sec;
    dirty_ = true;
  }
  if (lastDir_ && now - lastAt_ > 400) {
    lastDir_ = 0;
    dirty_ = true;
  }
  if (!dirty_) return false;
  dirty_ = false;

  gfx::Surface s = gfx::surfaceOf(g);
  if (!s) return false;
  gfx::clearScreen(s);
  const Rgb accent = settings.accent();
  const float w = float(s.w), cx = w * 0.5f;
  gfx::header(g, s, "Presenter", linked_ ? "linked" : "pairing...", accent);

  if (!linked_) {
    gfx::textAA(g, "Pair \"Astra OS\"", cx, 58.f, kBoldFont, 0.66f, kInk);
    gfx::textAA(g, "in Bluetooth settings", cx, 80.f, kFont, 0.56f, kInkDim);
    gfx::hint(g, s, "hold OK: back");
    return true;
  }

  // Номер слайда крупно, по бокам стрелки — подсвечивается та, что нажали.
  char buf[12];
  snprintf(buf, sizeof(buf), "%d", slide_);
  gfx::textAA(g, buf, cx, 58.f, kBigFont, 0.9f, kInk);
  const float ay = 58.f;
  gfx::fillTriangle(s, 30.f, ay - 13.f, 30.f, ay + 13.f, 14.f, ay, accent,
                    lastDir_ < 0 ? 1.f : 0.35f);
  gfx::fillTriangle(s, w - 31.f, ay - 13.f, w - 31.f, ay + 13.f, w - 15.f, ay, accent,
                    lastDir_ > 0 ? 1.f : 0.35f);

  snprintf(buf, sizeof(buf), "%02d:%02d", sec / 60, sec % 60);
  gfx::textAA(g, buf, cx, 95.f, kBoldFont, 0.6f, accent);
  gfx::hint(g, s, "OK next   PWR prev   hold OK: back");
  return true;
}

// ===========================================================================
// Маяк
// ===========================================================================

void BleBeaconApp::onSelect() {
  switch (list_.selected()) {
    case 0:  // тип
      type_ = ble::Beacon((int(type_) + 1) % int(ble::Beacon::Count));
      if (ble::beaconActive()) ble::beaconStart(type_);
      break;
    case 1:  // вкл/выкл
      if (ble::beaconActive()) {
        ble::beaconStop();
      } else {
        ble::beaconStart(type_);
      }
      break;
    default:
      onBack();
      return;
  }
  list_.markDirty();
}

void BleBeaconApp::onBack() {
  ble::beaconStop();
  requestExit();
}

bool BleBeaconApp::render(M5Canvas& g) {
  return list_.draw(
      g, "Beacon", ble::beaconActive() ? "on air" : "", 3,
      [](void* ctx, int i) -> ListRow {
        auto* self = static_cast<BleBeaconApp*>(ctx);
        ListRow r;
        if (i == 0) {
          r.left = "Type";
          r.right = ble::beaconName(self->type_);
          r.accentRight = true;
        } else if (i == 1) {
          r.left = "Broadcast";
          r.right = ble::beaconActive() ? "ON" : "OFF";
          r.accentRight = true;
        } else {
          r.left = "Back";
        }
        return r;
      },
      this, "");
}

}  // namespace hyper
