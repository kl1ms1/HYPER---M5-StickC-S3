#pragma once
//
// Ble — всё, что Astra OS делает по Bluetooth Low Energy.
//
//   Сканер   — ищет устройства в фоне, список обновляется прямо во время
//              поиска; для каждого — имя, адрес, уровень, производитель и тип
//              (iBeacon, Eddystone, AirTag и т. п.) по рекламным данным.
//   Трекер   — следит за уровнем сигнала одного устройства: «горячо-холодно»,
//              чтобы найти потерянный браслет или наушники.
//   Пульт    — стик притворяется BLE-клавиатурой (HID): медиа-кнопки,
//              громкость, затвор камеры, листание слайдов. Сопрягается с
//              телефоном или компьютером как обычная клавиатура «Astra OS».
//   Маяк     — стик сам вещает iBeacon или Eddystone-URL: удобно проверять
//              приложения, которые работают с маяками.
//
// Сканер и трекер только слушают эфир; пульт и маяк вещают только свои
// собственные данные и никому ничего не навязывают.
//
// В эмуляторе на ПК радио нет: там выдаётся правдоподобная заготовка, чтобы
// можно было проверить интерфейс.
//
#include <stdint.h>

namespace hyper {
namespace ble {

constexpr int kMaxDevs = 32;

enum class Kind : uint8_t { Unknown, IBeacon, Eddystone, FindMy, AirPods, Apple, FastPair };

struct Dev {
  char     name[25] = "";
  char     addr[18] = "";
  int8_t   rssi = -127;
  int8_t   txPower = 127;       // 127 — устройство не сообщает
  uint16_t company = 0xFFFF;   // производитель из manufacturer data; 0xFFFF — нет
  Kind     kind = Kind::Unknown;
  bool     services = false;   // объявляет GATT-сервисы
  uint32_t seenAt = 0;         // millis() последнего пакета
};

const char* vendorName(uint16_t company);  // «Apple», «Samsung»…; nullptr — неизвестен
const char* kindName(Kind k);              // «iBeacon»…; nullptr — ничего особенного

// --- Сканер ----------------------------------------------------------------
void scanStart(uint32_t seconds);   // в фоне; повторный вызов начинает заново
void scanStop();
bool scanning();
int  results(Dev* out, int max);    // снимок найденного, в порядке обнаружения

// --- Трекер одного устройства ---------------------------------------------
// Пока трекер включён, сканирование идёт непрерывно.
void trackStart(const char* addr);
void trackStop();
// Последний замер уровня. false — устройство ещё ни разу не слышно.
bool trackSample(int* rssi, uint32_t* ageMs);
void trackTick();                   // раз за кадр: перезапускает поиск

// --- Пульт (BLE HID) ---------------------------------------------------------
void remoteStart();                 // начать вещать «Astra OS» как клавиатуру
void remoteStop();                  // отключиться и замолчать
bool remoteActive();
bool remoteConnected();
void remoteTick();                  // раз за кадр: после разрыва снова вещать

// Медиа-клавиши (Consumer Control).
enum Media : uint16_t {
  kNextTrack = 1 << 0,
  kPrevTrack = 1 << 1,
  kStop = 1 << 2,
  kPlayPause = 1 << 3,
  kMute = 1 << 4,
  kVolumeUp = 1 << 5,
  kVolumeDown = 1 << 6,
};
void sendMedia(uint16_t keys);                    // нажать и отпустить
void sendKey(uint8_t keycode, uint8_t mods = 0);  // HID usage клавиатуры

// Коды клавиш клавиатуры (HID usage page 0x07), что нужны пульту.
constexpr uint8_t kKeyEnter = 0x28;
constexpr uint8_t kKeySpace = 0x2C;
constexpr uint8_t kKeyF5 = 0x3E;
constexpr uint8_t kKeyPageUp = 0x4B;
constexpr uint8_t kKeyPageDown = 0x4E;
constexpr uint8_t kKeyRight = 0x4F;
constexpr uint8_t kKeyLeft = 0x50;
constexpr uint8_t kKeyB = 0x05;
constexpr uint8_t kKeyEsc = 0x29;

// --- Маяк ------------------------------------------------------------------
enum class Beacon : uint8_t { IBeacon, EddystoneUrl, Count };
const char* beaconName(Beacon b);
void beaconStart(Beacon b);
void beaconStop();
bool beaconActive();

}  // namespace ble
}  // namespace hyper
