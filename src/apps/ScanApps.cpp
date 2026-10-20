#include "ScanApps.h"

#include <stdio.h>

namespace hyper {
namespace {

// Две последние строки списка — служебные.
ListRow extraRow(int fromEnd) {
  return fromEnd == ScanAppBase::kRescanRow ? ListRow{"Rescan", "", -1} : ListRow{"Back", "", -1};
}

}  // namespace

void ScanAppBase::onSelect() {
  const int fromEnd = list_.selected() - count_;
  if (fromEnd == kBackRow) {
    radio::stop();
    requestExit();
  } else if (fromEnd == kRescanRow) {
    startScan();
  }
  // На самой сети или устройстве выбирать нечего.
}

// ---------------------------------------------------------------------------
// Wi-Fi
// ---------------------------------------------------------------------------

void WifiScanApp::startScan() {
  count_ = 0;
  badge_[0] = '\0';
  state_ = radio::State::Running;
  list_.reset();
  radio::wifiStart();
}

void WifiScanApp::onEnter() { startScan(); }

bool WifiScanApp::render(M5Canvas& g) {
  if (state_ == radio::State::Running) {
    const radio::State now = radio::wifiState();
    if (now == radio::State::Done) {
      count_ = radio::wifiResults(nets_, radio::kMaxResults);
      for (int i = 0; i < count_; ++i)
        snprintf(right_[i], sizeof(right_[i]), "ch%u%s", nets_[i].channel,
                 nets_[i].open ? " open" : "");
      snprintf(badge_, sizeof(badge_), "%d", count_);
      state_ = now;
      list_.clampTo(rowCount());
      list_.markDirty();
    } else if (now == radio::State::Failed) {
      state_ = now;
      list_.markDirty();
    }
  }

  const char* empty = state_ == radio::State::Running ? "Scanning\xE2\x80\xA6"
                      : state_ == radio::State::Failed ? "Scan failed"
                                                       : "Nothing found";
  // Пока идёт поиск, служебных строк нет — показываем только сообщение.
  const int rows = state_ == radio::State::Done ? rowCount() : 0;
  return list_.draw(
      g, "Wi-Fi", badge_, rows,
      [](void* ctx, int i) -> ListRow {
        auto* self = static_cast<WifiScanApp*>(ctx);
        if (i >= self->count_) return extraRow(i - self->count_);
        return {self->nets_[i].ssid, self->right_[i], int8_t(radio::bars(self->nets_[i].rssi))};
      },
      this, empty);
}

// ---------------------------------------------------------------------------
// BLE
// ---------------------------------------------------------------------------

void BleScanApp::startScan() {
  count_ = 0;
  badge_[0] = '\0';
  state_ = radio::State::Running;
  pendingScan_ = true;
  list_.reset();
  radio::bleBegin();
}

void BleScanApp::onEnter() { startScan(); }

bool BleScanApp::render(M5Canvas& g) {
  const char* empty = state_ == radio::State::Running ? "Scanning\xE2\x80\xA6" : "Nothing found";
  const int rows = state_ == radio::State::Done ? rowCount() : 0;
  const bool drawn = list_.draw(
      g, "Bluetooth", badge_, rows,
      [](void* ctx, int i) -> ListRow {
        auto* self = static_cast<BleScanApp*>(ctx);
        if (i >= self->count_) return extraRow(i - self->count_);
        const radio::Dev& d = self->devs_[i];
        return {d.name[0] ? d.name : d.addr, self->right_[i], int8_t(radio::bars(d.rssi))};
      },
      this, empty);

  // Поиск BLE занимает несколько секунд и останавливает цикл, поэтому запускаем
  // его только после того, как кадр с «Scanning» ушёл на экран.
  if (pendingScan_ && drawn) {
    pendingScan_ = false;
    radio::bleRun();
    count_ = radio::bleResults(devs_, radio::kMaxResults);
    for (int i = 0; i < count_; ++i) snprintf(right_[i], sizeof(right_[i]), "%d", devs_[i].rssi);
    snprintf(badge_, sizeof(badge_), "%d", count_);
    state_ = radio::State::Done;
    list_.clampTo(rowCount());
    list_.markDirty();
  }
  return drawn;
}

}  // namespace hyper
