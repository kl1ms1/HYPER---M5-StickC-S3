#include "Ble.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <M5Unified.h>

#if defined(ARDUINO)
#include <Arduino.h>
#include <BLE2902.h>
#include <BLEAdvertisedDevice.h>
#include <BLEDevice.h>
#include <BLEHIDDevice.h>
#include <BLEScan.h>
#include <BLESecurity.h>
#include <BLEServer.h>
#if __has_include(<esp_arduino_version.h>)
#include <esp_arduino_version.h>
#endif
#endif

namespace hyper {
namespace ble {
namespace {

// ---------------------------------------------------------------------------
// Справочники
// ---------------------------------------------------------------------------

struct Vendor {
  uint16_t id;
  const char* name;
};
// Самые частые идентификаторы компаний Bluetooth SIG.
const Vendor kVendors[] = {
    {0x004C, "Apple"},    {0x0006, "Microsoft"}, {0x0075, "Samsung"}, {0x00E0, "Google"},
    {0x038F, "Xiaomi"},   {0x027D, "Huawei"},    {0x0059, "Nordic"},  {0x02E5, "Espressif"},
    {0x0087, "Garmin"},   {0x012D, "Sony"},      {0x009E, "Bose"},    {0x0171, "Amazon"},
    {0x0002, "Intel"},    {0x000F, "Broadcom"},  {0x00C4, "LG"},      {0x0157, "Huami"},
};

const char* const kKindNames[] = {nullptr, "iBeacon", "Eddystone", "Find My", "AirPods",
                                  "Apple",  "Fast Pair"};

// ---------------------------------------------------------------------------
// Общие данные сканера: пишет поток Bluetooth, читает интерфейс
// ---------------------------------------------------------------------------

Dev devs_[kMaxDevs];
int devCount_ = 0;
volatile bool scanning_ = false;

bool tracking_ = false;
char trackAddr_[18] = "";
volatile int trackRssi_ = -127;
volatile uint32_t trackAt_ = 0;

#if defined(ARDUINO)
portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
#define BLE_LOCK() portENTER_CRITICAL(&mux_)
#define BLE_UNLOCK() portEXIT_CRITICAL(&mux_)
#else
#define BLE_LOCK() ((void)0)
#define BLE_UNLOCK() ((void)0)
#endif

// Добавить устройство или обновить уже найденное. Возвращает его номер.
void upsert(const Dev& d) {
  BLE_LOCK();
  if (tracking_ && strcmp(d.addr, trackAddr_) == 0) {
    trackRssi_ = d.rssi;
    trackAt_ = d.seenAt;
  }
  int i = 0;
  for (; i < devCount_; ++i)
    if (strcmp(devs_[i].addr, d.addr) == 0) break;
  if (i < devCount_) {
    Dev& e = devs_[i];
    e.rssi = d.rssi;
    e.seenAt = d.seenAt;
    if (!e.name[0] && d.name[0]) memcpy(e.name, d.name, sizeof(e.name));
    if (d.txPower != 127) e.txPower = d.txPower;
    if (d.company != 0xFFFF) e.company = d.company;
    if (d.kind != Kind::Unknown) e.kind = d.kind;
    e.services = e.services || d.services;
  } else if (devCount_ < kMaxDevs) {
    devs_[devCount_++] = d;
  }
  BLE_UNLOCK();
}

// Что за устройство — по данным производителя (Apple кладёт тип в первый байт).
void classify(Dev& d, const uint8_t* m, size_t n) {
  if (n < 2) return;
  d.company = uint16_t(m[0] | (m[1] << 8));
  if (d.company != 0x004C || n < 3) return;
  switch (m[2]) {
    case 0x02: d.kind = (n >= 4 && m[3] == 0x15) ? Kind::IBeacon : Kind::Apple; break;
    case 0x07: d.kind = Kind::AirPods; break;
    case 0x12: d.kind = Kind::FindMy; break;
    default:   d.kind = Kind::Apple; break;
  }
}

#if defined(ARDUINO)

// ===========================================================================
// Устройство: Bluedroid из ядра Arduino
// ===========================================================================

#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
using BleStr = String;
#else
using BleStr = std::string;
#endif

constexpr const char* kDeviceName = "Astra OS";

// Ядро Arduino 3.x на ESP32-S3 собрано с NimBLE, 2.x — с Bluedroid: типы
// рекламы и настройка сопряжения у них называются по-разному.
#if defined(CONFIG_NIMBLE_ENABLED)
constexpr uint8_t kAdvConnectable = BLE_GAP_CONN_MODE_UND;
constexpr uint8_t kAdvBeacon = BLE_GAP_CONN_MODE_NON;
#else
constexpr esp_ble_adv_type_t kAdvConnectable = ADV_TYPE_IND;
constexpr esp_ble_adv_type_t kAdvBeacon = ADV_TYPE_NONCONN_IND;
#endif
bool inited_ = false;

void ensureInit() {
  if (inited_) return;
  BLEDevice::init(kDeviceName);
  inited_ = true;
}

class ScanCallbacks : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice ad) override {
    Dev d;
    snprintf(d.addr, sizeof(d.addr), "%s", ad.getAddress().toString().c_str());
    if (ad.haveName()) snprintf(d.name, sizeof(d.name), "%s", ad.getName().c_str());
    d.rssi = int8_t(ad.haveRSSI() ? ad.getRSSI() : -127);
    if (ad.haveTXPower()) d.txPower = ad.getTXPower();
    if (ad.haveManufacturerData()) {
      const BleStr m = ad.getManufacturerData();
      classify(d, reinterpret_cast<const uint8_t*>(m.c_str()), m.length());
    }
    if (ad.haveServiceData()) {
      const BLEUUID u = ad.getServiceDataUUID();
      if (u.equals(BLEUUID(uint16_t(0xFEAA)))) d.kind = Kind::Eddystone;
      if (u.equals(BLEUUID(uint16_t(0xFE2C)))) d.kind = Kind::FastPair;
    }
    d.services = ad.haveServiceUUID();
    d.seenAt = millis();
    upsert(d);
  }
};
ScanCallbacks scanCb_;

void onScanDone(BLEScanResults) { scanning_ = false; }

void startScanning(uint32_t seconds) {
  ensureInit();
  BLEScan* sc = BLEDevice::getScan();
  if (scanning_) sc->stop();
  sc->setAdvertisedDeviceCallbacks(&scanCb_, /*wantDuplicates=*/true);
  // Активный поиск: устройство присылает в ответ своё имя. Подключений нет.
  sc->setActiveScan(true);
  sc->setInterval(100);
  sc->setWindow(90);
  sc->clearResults();
  scanning_ = sc->start(seconds, onScanDone, false);
}

void stopScanning() {
  if (!inited_ || !scanning_) return;
  BLEDevice::getScan()->stop();
  BLEDevice::getScan()->clearResults();
  scanning_ = false;
}

// --- HID ------------------------------------------------------------------

// Клавиатура (ID 1) и медиа-клавиши (ID 2).
const uint8_t kReportMap[] = {
    0x05, 0x01, 0x09, 0x06, 0xA1, 0x01, 0x85, 0x01,  // Keyboard, report 1
    0x05, 0x07, 0x19, 0xE0, 0x29, 0xE7, 0x15, 0x00,  //   modifiers
    0x25, 0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02,
    0x95, 0x01, 0x75, 0x08, 0x81, 0x01,              //   reserved
    0x95, 0x06, 0x75, 0x08, 0x15, 0x00, 0x25, 0x65,  //   6 keys
    0x05, 0x07, 0x19, 0x00, 0x29, 0x65, 0x81, 0x00,
    0xC0,
    0x05, 0x0C, 0x09, 0x01, 0xA1, 0x01, 0x85, 0x02,  // Consumer, report 2
    0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x10,  //   16 one-bit keys
    0x09, 0xB5, 0x09, 0xB6, 0x09, 0xB7, 0x09, 0xCD,  //   next, prev, stop, play/pause
    0x09, 0xE2, 0x09, 0xE9, 0x09, 0xEA,              //   mute, vol+, vol-
    0x0A, 0x23, 0x02, 0x0A, 0x94, 0x01, 0x0A, 0x92, 0x01, 0x0A, 0x2A, 0x02,
    0x0A, 0x21, 0x02, 0x0A, 0x26, 0x02, 0x0A, 0x24, 0x02, 0x0A, 0x83, 0x01,
    0x0A, 0x8A, 0x01,
    0x81, 0x02, 0xC0,
};

BLEServer* server_ = nullptr;
BLEHIDDevice* hid_ = nullptr;
BLECharacteristic* kbIn_ = nullptr;
BLECharacteristic* mediaIn_ = nullptr;
volatile bool connected_ = false;
volatile bool readvertise_ = false;
volatile uint16_t connId_ = 0;
bool remoteOn_ = false;
bool beaconOn_ = false;

class ServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer* s) override {
    connId_ = s->getConnId();
    connected_ = true;
  }
  void onDisconnect(BLEServer*) override {
    connected_ = false;
    readvertise_ = true;  // снова вещать — уже из основного цикла
  }
};
ServerCallbacks serverCb_;

void setupHid() {
  if (hid_) return;
  ensureInit();
  server_ = BLEDevice::createServer();
  server_->setCallbacks(&serverCb_);
  hid_ = new BLEHIDDevice(server_);
  kbIn_ = hid_->inputReport(1);
  mediaIn_ = hid_->inputReport(2);
  hid_->manufacturer()->setValue("Astra");
  hid_->pnp(0x02, 0x05AC, 0x820A, 0x0210);
  hid_->hidInfo(0x00, 0x01);

#if defined(CONFIG_NIMBLE_ENABLED)
  BLESecurity::setAuthenticationMode(/*bonding=*/true, /*mitm=*/false, /*sc=*/true);
#else
  BLESecurity* sec = new BLESecurity();
  sec->setAuthenticationMode(ESP_LE_AUTH_BOND);
#endif

  hid_->reportMap(const_cast<uint8_t*>(kReportMap), sizeof(kReportMap));
  hid_->startServices();
  const int pct = M5.Power.getBatteryLevel();
  hid_->setBatteryLevel(uint8_t(pct >= 0 && pct <= 100 ? pct : 100));
}

void advertiseRemote() {
  BLEAdvertising* adv = BLEDevice::getAdvertising();
  adv->stop();
  BLEAdvertisementData ad;
  ad.setFlags(0x06);
  ad.setAppearance(0x03C1);  // клавиатура
  ad.setCompleteServices(BLEUUID(uint16_t(0x1812)));
  ad.setName(kDeviceName);
  adv->setAdvertisementData(ad);
  adv->setAdvertisementType(kAdvConnectable);
  adv->start();
}

void notify(BLECharacteristic* c, uint8_t* data, size_t len) {
  c->setValue(data, len);
  c->notify();
}

#else  // !ARDUINO

// ===========================================================================
// Эмулятор: заготовленные устройства появляются постепенно
// ===========================================================================

struct Fake {
  const char* name;
  const char* addr;
  int rssi;
  uint16_t company;
  Kind kind;
  uint32_t at;  // через сколько мс после начала поиска «нашлось»
};
const Fake kFakes[] = {
    {"Mi Band 8", "DE:12:9A:04:11:7C", -44, 0x038F, Kind::Unknown, 300},
    {"AirPods Pro", "4C:8A:21:E0:5B:33", -61, 0x004C, Kind::AirPods, 700},
    {"", "7A:01:9C:3E:55:12", -70, 0x004C, Kind::FindMy, 1100},
    {"Redmi Buds", "A0:6F:AA:18:92:0D", -68, 0x038F, Kind::Unknown, 1500},
    {"", "C8:91:02:7E:44:1A", -81, 0xFFFF, Kind::Unknown, 1900},
    {"TV Samsung", "50:32:75:1C:66:2E", -88, 0x0075, Kind::Unknown, 2300},
    {"", "F1:22:3C:71:08:B9", -73, 0x004C, Kind::IBeacon, 2800},
    {"Pixel 8", "3D:5E:77:01:AC:90", -77, 0x00E0, Kind::FastPair, 3300},
};
uint32_t scanBegan_ = 0, scanLen_ = 0;
uint32_t fed_ = 0;  // сколько заготовок уже выдали
bool remoteOn_ = false, beaconOn_ = false;
uint32_t remoteSince_ = 0;

int jitter() { return int(lgfx::millis() / 37 % 7) - 3; }

void feedFakes() {
  if (!scanning_ && !tracking_) return;
  const uint32_t now = lgfx::millis();
  const uint32_t el = now - scanBegan_;
  const int n = int(sizeof(kFakes) / sizeof(*kFakes));
  for (int i = 0; i < n; ++i) {
    if (el < kFakes[i].at) continue;
    if (i < int(fed_) && !tracking_ && (now / 400) % n != uint32_t(i)) continue;
    Dev d;
    snprintf(d.name, sizeof(d.name), "%s", kFakes[i].name);
    snprintf(d.addr, sizeof(d.addr), "%s", kFakes[i].addr);
    d.rssi = int8_t(kFakes[i].rssi + jitter());
    d.company = kFakes[i].company;
    d.kind = kFakes[i].kind;
    d.services = i % 2 == 0;
    d.txPower = i == 6 ? -59 : 127;
    d.seenAt = now;
    upsert(d);
    if (i >= int(fed_)) fed_ = i + 1;
  }
  if (tracking_) {
    // Медленно «подходим» к устройству и отходим от него.
    const float ph = (now % 12000) / 12000.f * 6.2831853f;
    trackRssi_ = int(-72 + 22 * sinf(ph)) + jitter();
    trackAt_ = now;
  }
  if (scanning_ && scanLen_ && el >= scanLen_) scanning_ = false;
}

#endif

}  // namespace

// ---------------------------------------------------------------------------
// Справочники
// ---------------------------------------------------------------------------

const char* vendorName(uint16_t company) {
  for (const Vendor& v : kVendors)
    if (v.id == company) return v.name;
  return nullptr;
}

const char* kindName(Kind k) {
  const int i = int(k);
  return i < int(sizeof(kKindNames) / sizeof(*kKindNames)) ? kKindNames[i] : nullptr;
}

const char* beaconName(Beacon b) { return b == Beacon::IBeacon ? "iBeacon" : "Eddystone"; }

// ---------------------------------------------------------------------------
// Сканер
// ---------------------------------------------------------------------------

void scanStart(uint32_t seconds) {
  BLE_LOCK();
  devCount_ = 0;
  BLE_UNLOCK();
#if defined(ARDUINO)
  startScanning(seconds);
#else
  scanBegan_ = lgfx::millis();
  scanLen_ = seconds * 1000;
  fed_ = 0;
  scanning_ = true;
#endif
}

void scanStop() {
#if defined(ARDUINO)
  if (!tracking_) stopScanning();
#else
  scanning_ = false;
#endif
}

bool scanning() {
#if !defined(ARDUINO)
  feedFakes();
#endif
  return scanning_;
}

int results(Dev* out, int max) {
#if !defined(ARDUINO)
  feedFakes();
#endif
  BLE_LOCK();
  const int n = devCount_ < max ? devCount_ : max;
  for (int i = 0; i < n; ++i) out[i] = devs_[i];
  BLE_UNLOCK();
  return n;
}

// ---------------------------------------------------------------------------
// Трекер
// ---------------------------------------------------------------------------

void trackStart(const char* addr) {
  BLE_LOCK();
  snprintf(trackAddr_, sizeof(trackAddr_), "%s", addr ? addr : "");
  trackRssi_ = -127;
  trackAt_ = 0;
  tracking_ = true;
  BLE_UNLOCK();
#if defined(ARDUINO)
  startScanning(5);
#else
  scanBegan_ = lgfx::millis() - 10000;  // все заготовки уже «найдены»
#endif
}

void trackStop() {
  BLE_LOCK();
  tracking_ = false;
  BLE_UNLOCK();
#if defined(ARDUINO)
  stopScanning();
#endif
}

bool trackSample(int* rssi, uint32_t* ageMs) {
#if !defined(ARDUINO)
  feedFakes();
#endif
  BLE_LOCK();
  const uint32_t at = trackAt_;
  const int r = trackRssi_;
  BLE_UNLOCK();
  if (!at) return false;
  if (rssi) *rssi = r;
  if (ageMs) *ageMs = lgfx::millis() - at;
  return true;
}

void trackTick() {
#if defined(ARDUINO)
  // Поиск идёт кусками по 5 с: так внутренний список библиотеки не растёт.
  if (tracking_ && !scanning_) startScanning(5);
#endif
}

// ---------------------------------------------------------------------------
// Пульт
// ---------------------------------------------------------------------------

void remoteStart() {
  if (beaconActive()) beaconStop();
#if defined(ARDUINO)
  setupHid();
  if (!connected_) advertiseRemote();
#else
  remoteSince_ = lgfx::millis();
#endif
  remoteOn_ = true;
}

void remoteStop() {
  if (!remoteOn_) return;
  remoteOn_ = false;
#if defined(ARDUINO)
  BLEDevice::getAdvertising()->stop();
  // Иначе телефон так и думает, что подключена клавиатура, и прячет экранную.
  if (connected_ && server_) server_->disconnect(connId_);
  readvertise_ = false;
#endif
}

bool remoteActive() { return remoteOn_; }

bool remoteConnected() {
#if defined(ARDUINO)
  return remoteOn_ && connected_;
#else
  return remoteOn_ && lgfx::millis() - remoteSince_ > 1500;
#endif
}

void remoteTick() {
#if defined(ARDUINO)
  if (readvertise_) {
    readvertise_ = false;
    if (remoteOn_) advertiseRemote();
  }
#endif
}

void sendMedia(uint16_t keys) {
  if (!remoteConnected()) return;
#if defined(ARDUINO)
  uint8_t r[2] = {uint8_t(keys & 0xFF), uint8_t(keys >> 8)};
  notify(mediaIn_, r, sizeof(r));
  delay(10);
  uint8_t z[2] = {0, 0};
  notify(mediaIn_, z, sizeof(z));
#else
  (void)keys;
#endif
}

void sendKey(uint8_t keycode, uint8_t mods) {
  if (!remoteConnected()) return;
#if defined(ARDUINO)
  uint8_t r[8] = {mods, 0, keycode, 0, 0, 0, 0, 0};
  notify(kbIn_, r, sizeof(r));
  delay(10);
  uint8_t z[8] = {};
  notify(kbIn_, z, sizeof(z));
#else
  (void)keycode;
  (void)mods;
#endif
}

// ---------------------------------------------------------------------------
// Маяк
// ---------------------------------------------------------------------------

void beaconStart(Beacon b) {
  if (remoteOn_) remoteStop();
#if defined(ARDUINO)
  ensureInit();
  BLEAdvertising* adv = BLEDevice::getAdvertising();
  adv->stop();
  BLEAdvertisementData ad;
  ad.setFlags(0x04);  // только BLE, без подключений
  if (b == Beacon::IBeacon) {
    // Apple iBeacon: UUID свой, major/minor = 1/1, мощность на 1 м = -59 dBm.
    const uint8_t data[] = {0x4C, 0x00, 0x02, 0x15,
                            0xA5, 0x7A, 0x05, 0x00, 0x2E, 0x6B, 0x4C, 0x1F,
                            0x9A, 0x3D, 0x41, 0x53, 0x54, 0x52, 0x41, 0x01,
                            0x00, 0x01, 0x00, 0x01, 0xC5};
    ad.setManufacturerData(BleStr(reinterpret_cast<const char*>(data), sizeof(data)));
  } else {
    // Eddystone-URL: https://github.com
    const uint8_t frame[] = {0x10, 0xEB, 0x03, 'g', 'i', 't', 'h', 'u', 'b', 0x07};
    ad.setCompleteServices(BLEUUID(uint16_t(0xFEAA)));
    ad.setServiceData(BLEUUID(uint16_t(0xFEAA)),
                      BleStr(reinterpret_cast<const char*>(frame), sizeof(frame)));
  }
  adv->setAdvertisementData(ad);
  adv->setAdvertisementType(kAdvBeacon);
  adv->start();
#else
  (void)b;
#endif
  beaconOn_ = true;
}

void beaconStop() {
  if (!beaconOn_) return;
  beaconOn_ = false;
#if defined(ARDUINO)
  BLEDevice::getAdvertising()->stop();
#endif
}

bool beaconActive() { return beaconOn_; }

}  // namespace ble
}  // namespace hyper
