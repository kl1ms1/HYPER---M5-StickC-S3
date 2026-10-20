#include "Radio.h"

#include <string.h>

#include <algorithm>

#if defined(ARDUINO)
#include <BLEAdvertisedDevice.h>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <WiFi.h>
#else
#include <M5Unified.h>  // ради lgfx::millis() в заглушке
#endif

namespace hyper {
namespace radio {
namespace {

constexpr int kBleScanSeconds = 4;

State bleState_ = State::Idle;
Dev bleFound_[kMaxResults];
int bleCount_ = 0;

void addDev(const char* name, const char* addr, int rssi) {
  for (int i = 0; i < bleCount_; ++i)
    if (strcmp(bleFound_[i].addr, addr) == 0) {  // то же устройство — обновим уровень
      bleFound_[i].rssi = int8_t(rssi);
      return;
    }
  if (bleCount_ >= kMaxResults) return;
  Dev& d = bleFound_[bleCount_++];
  snprintf(d.name, sizeof(d.name), "%s", (name && *name) ? name : addr);
  snprintf(d.addr, sizeof(d.addr), "%s", addr);
  d.rssi = int8_t(rssi);
}

void sortDevs() {
  std::sort(bleFound_, bleFound_ + bleCount_,
            [](const Dev& a, const Dev& b) { return a.rssi > b.rssi; });
}

#if defined(ARDUINO)

bool wifiStarted_ = false;

class ScanCallbacks : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice d) override {
    addDev(d.haveName() ? d.getName().c_str() : "", d.getAddress().toString().c_str(),
           d.haveRSSI() ? d.getRSSI() : -127);
  }
};
ScanCallbacks bleCallbacks_;
bool bleInited_ = false;

#else  // эмулятор: заранее заготовленный список

constexpr uint32_t kFakeScanMs = 1200;
uint32_t fakeStart_ = 0;

const Net kFakeNets[] = {
    {"MyHome_5G", -41, 36, false}, {"TP-LINK_A8F2", -58, 6, false},
    {"Guest", -63, 11, true},      {"Keenetic-1204", -70, 1, false},
    {"iPhone (Klim)", -74, 44, false}, {"MGTS_GPON_8821", -79, 9, false},
    {"DIR-300", -86, 3, true},     {"Rostelecom_B2", -91, 13, false},
};
const Dev kFakeDevs[] = {
    {"Mi Band 8", "DE:12:9A:04:11:7C", -44},  {"AirPods Pro", "4C:8A:21:E0:5B:33", -61},
    {"Redmi Buds", "A0:6F:AA:18:92:0D", -68}, {"Tile Mate", "F1:22:3C:71:08:B9", -73},
    {"", "C8:91:02:7E:44:1A", -81},           {"TV Samsung", "50:32:75:1C:66:2E", -88},
};

#endif

}  // namespace

int bars(int rssi) {
  if (rssi >= -55) return 4;
  if (rssi >= -67) return 3;
  if (rssi >= -78) return 2;
  if (rssi >= -88) return 1;
  return 0;
}

// ---------------------------------------------------------------------------
// Wi-Fi
// ---------------------------------------------------------------------------

#if defined(ARDUINO)

void wifiStart() {
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(false, false);  // не подключаемся, только слушаем
  WiFi.scanDelete();
  // passive=true: слушаем маяки сетей и не шлём probe-запросы.
  wifiStarted_ =
      WiFi.scanNetworks(/*async=*/true, /*show_hidden=*/true, /*passive=*/true) != WIFI_SCAN_FAILED;
}

State wifiState() {
  if (!wifiStarted_) return State::Idle;
  const int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) return State::Running;
  if (n == WIFI_SCAN_FAILED) return State::Failed;
  return State::Done;
}

int wifiResults(Net* out, int max) {
  const int n = WiFi.scanComplete();
  if (n <= 0) return 0;
  const int count = std::min(n, max);
  for (int i = 0; i < count; ++i) {
    snprintf(out[i].ssid, sizeof(out[i].ssid), "%s", WiFi.SSID(i).c_str());
    if (!out[i].ssid[0]) snprintf(out[i].ssid, sizeof(out[i].ssid), "<hidden>");
    out[i].rssi = int8_t(WiFi.RSSI(i));
    out[i].channel = uint8_t(WiFi.channel(i));
    out[i].open = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
  }
  return count;  // ядро уже отдаёт сети по убыванию уровня
}

#else

void wifiStart() { fakeStart_ = lgfx::millis(); }

State wifiState() {
  if (!fakeStart_) return State::Idle;
  return (lgfx::millis() - fakeStart_ < kFakeScanMs) ? State::Running : State::Done;
}

int wifiResults(Net* out, int max) {
  if (wifiState() != State::Done) return 0;
  const int count = std::min<int>(sizeof(kFakeNets) / sizeof(*kFakeNets), max);
  for (int i = 0; i < count; ++i) out[i] = kFakeNets[i];
  return count;
}

#endif

// ---------------------------------------------------------------------------
// BLE
// ---------------------------------------------------------------------------

void bleBegin() {
  bleCount_ = 0;
  bleState_ = State::Running;
#if !defined(ARDUINO)
  fakeStart_ = lgfx::millis();
#endif
}

void bleRun() {
  if (bleState_ != State::Running) return;

#if defined(ARDUINO)
  if (!bleInited_) {
    BLEDevice::init("");
    bleInited_ = true;
  }
  BLEScan* scan = BLEDevice::getScan();
  scan->setAdvertisedDeviceCallbacks(&bleCallbacks_, /*wantDuplicates=*/false);
  scan->setActiveScan(false);  // пассивно: не запрашиваем имена дополнительно
  scan->setInterval(100);
  scan->setWindow(99);
  scan->start(kBleScanSeconds, false);
  scan->clearResults();
#else
  for (const Dev& d : kFakeDevs) addDev(d.name, d.addr, d.rssi);
#endif

  sortDevs();
  bleState_ = State::Done;
}

State bleState() { return bleState_; }

int bleResults(Dev* out, int max) {
  const int count = std::min(bleCount_, max);
  for (int i = 0; i < count; ++i) out[i] = bleFound_[i];
  return count;
}

void stop() {
  bleState_ = State::Idle;
  bleCount_ = 0;
#if defined(ARDUINO)
  if (bleInited_) {
    BLEDevice::deinit(true);
    bleInited_ = false;
  }
  WiFi.scanDelete();
  WiFi.mode(WIFI_OFF);
  wifiStarted_ = false;
#else
  fakeStart_ = 0;
#endif
}

}  // namespace radio
}  // namespace hyper
