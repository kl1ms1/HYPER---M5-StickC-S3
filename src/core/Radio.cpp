#include "Radio.h"

#include <stdio.h>
#include <string.h>

#include <algorithm>

#if defined(ARDUINO)
#include <WiFi.h>
#else
#include <M5Unified.h>  // ради lgfx::millis() в заглушке
#endif

namespace hyper {
namespace radio {
namespace {

#if defined(ARDUINO)

bool wifiStarted_ = false;

#else  // эмулятор: заранее заготовленный список

constexpr uint32_t kFakeScanMs = 1200;
uint32_t fakeStart_ = 0;

const Net kFakeNets[] = {
    {"MyHome_5G", -41, 36, false}, {"TP-LINK_A8F2", -58, 6, false},
    {"Guest", -63, 11, true},      {"Keenetic-1204", -70, 1, false},
    {"iPhone (Klim)", -74, 44, false}, {"MGTS_GPON_8821", -79, 9, false},
    {"DIR-300", -86, 3, true},     {"Rostelecom_B2", -91, 13, false},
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

void stop() {
#if defined(ARDUINO)
  WiFi.scanDelete();
  WiFi.mode(WIFI_OFF);
  wifiStarted_ = false;
#else
  fakeStart_ = 0;
#endif
}

}  // namespace radio
}  // namespace hyper
