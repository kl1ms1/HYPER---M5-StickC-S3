#pragma once
//
// Radio — пассивный поиск сетей Wi-Fi. Всё про Bluetooth — в core/Ble.
//
// Только приём: прошивка слушает эфир и показывает, что в нём уже есть.
// Ничего не передаёт, никуда не подключается и ни во что не вмешивается.
//
// В эмуляторе на ПК радио нет, поэтому там выдаётся заготовленный список —
// чтобы можно было проверить интерфейс без железа.
//
#include <stdint.h>

namespace hyper {
namespace radio {

constexpr int kMaxResults = 24;

struct Net {
  char    ssid[33] = "";
  int8_t  rssi = -127;
  uint8_t channel = 0;
  bool    open = false;   // сеть без пароля
};

enum class State : uint8_t { Idle, Running, Done, Failed };

// Wi-Fi: поиск идёт в фоне, состояние спрашиваем каждый кадр.
void  wifiStart();
State wifiState();
int   wifiResults(Net* out, int max);   // сколько записали

// Выключить Wi-Fi, когда приложение закрыли.
void stop();

// Уровень 0..4 по RSSI — для полосок в списке.
int bars(int rssi);

}  // namespace radio
}  // namespace hyper
