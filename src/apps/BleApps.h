#pragma once
//
// Приложения Bluetooth (поверх core/Ble):
//
//   BleScanApp      — устройства рядом; список растёт прямо во время поиска,
//                     после поиска сортируется по уровню. OK на устройстве —
//                     подробности.
//   BleDeviceApp    — всё, что известно об устройстве, и «Track signal».
//   BleTrackApp     — крупный уровень сигнала, шкала и график: «горячо-холодно».
//   BleRemoteApp    — стик как BLE-клавиатура: плей/пауза, треки, громкость,
//                     затвор камеры (Vol+).
//   BlePresenterApp — листалка слайдов: OK и боковая — вперёд, нижняя — назад.
//   BleBeaconApp    — свой маяк iBeacon или Eddystone-URL.
//
// Кнопки как везде: боковая — вниз, нижняя — вверх, OK — выбрать, удержание
// OK — назад. Уходя из приложения, радио выключается.
//
#include "../core/Ble.h"
#include "../ui/AppScreen.h"
#include "../ui/ListView.h"

namespace hyper {

class BleTrackApp : public AppScreen {
 public:
  void setTarget(const ble::Dev& d);
  void onEnter() override;
  void onReveal() override { dirty_ = true; }
  void onPrev() override { onBack(); }
  void onBack() override;
  bool render(M5Canvas& g) override;

 private:
  static constexpr int kHistory = 56;

  char     addr_[18] = "";
  char     title_[25] = "";
  int8_t   history_[kHistory] = {};
  int      histLen_ = 0;
  int      rssi_ = -127;
  bool     lost_ = true;
  uint32_t lastSample_ = 0;
  bool     dirty_ = true;
};

class BleDeviceApp : public AppScreen {
 public:
  void setDevice(const ble::Dev& d);
  void onEnter() override { list_.reset(); }
  void onReveal() override { list_.markDirty(); }
  void onNext() override { list_.next(); }
  void onPrev() override { list_.prev(); }
  void onSelect() override;
  bool render(M5Canvas& g) override;

 private:
  static constexpr int kFields = 7;
  static constexpr int kRows = kFields + 2;  // поля, «Track signal», «Back»

  ble::Dev    dev_;
  char        values_[kFields][24] = {};
  ListView    list_;
  BleTrackApp track_;
};

class BleScanApp : public AppScreen {
 public:
  void onEnter() override;
  void onReveal() override { list_.markDirty(); }
  void onNext() override { list_.next(); }
  void onPrev() override { list_.prev(); }
  void onSelect() override;
  void onBack() override;
  bool render(M5Canvas& g) override;

 private:
  void startScan();
  void refresh(bool final);
  int rowCount() const { return count_ + 2; }  // устройства, «Rescan», «Back»

  ble::Dev     devs_[ble::kMaxDevs];
  char         left_[ble::kMaxDevs][26];
  char         right_[ble::kMaxDevs][8];
  int          count_ = 0;
  bool         done_ = false;
  uint32_t     lastRefresh_ = 0;
  char         badge_[12] = "";
  ListView     list_;
  BleDeviceApp detail_;
};

class BlePresenterApp : public AppScreen {
 public:
  void onEnter() override;
  void onReveal() override { dirty_ = true; }
  void onNext() override;    // боковая — следующий слайд
  void onPrev() override;    // нижняя — предыдущий
  void onSelect() override;  // OK — следующий слайд
  void onBack() override;
  bool render(M5Canvas& g) override;

 private:
  void send(bool forward);

  bool     ownsRemote_ = false;  // пульт включили мы — нам и выключать
  bool     linked_ = false;
  int      slide_ = 1;
  int      lastDir_ = 0;
  uint32_t lastAt_ = 0;
  uint32_t started_ = 0;
  int      shownSec_ = -1;
  bool     dirty_ = true;
};

class BleRemoteApp : public AppScreen {
 public:
  void onEnter() override;
  void onReveal() override { list_.markDirty(); }
  void onNext() override { list_.next(); }
  void onPrev() override { list_.prev(); }
  void onSelect() override;
  void onBack() override;
  bool render(M5Canvas& g) override;

 private:
  ListView        list_;
  bool            linked_ = false;
  int             sentRow_ = -1;
  uint32_t        sentAt_ = 0;
  BlePresenterApp presenter_;
};

class BleBeaconApp : public AppScreen {
 public:
  void onEnter() override { list_.reset(); }
  void onReveal() override { list_.markDirty(); }
  void onNext() override { list_.next(); }
  void onPrev() override { list_.prev(); }
  void onSelect() override;
  void onBack() override;
  bool render(M5Canvas& g) override;

 private:
  ListView    list_;
  ble::Beacon type_ = ble::Beacon::IBeacon;
};

}  // namespace hyper
