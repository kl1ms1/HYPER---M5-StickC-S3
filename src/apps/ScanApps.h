#pragma once
//
// Сканеры Wi-Fi. Только слушают — ничего не передают и никуда не подключаются
// (см. core/Radio). Bluetooth — в apps/BleApps.
//
// Кнопки как везде: боковая — вниз по списку, нижняя — вверх, OK — выбрать,
// удержание OK — назад. Под результатами две служебные строки: «Rescan» —
// искать заново, «Back» — выйти.
//
#include "../core/Radio.h"
#include "../ui/AppScreen.h"
#include "../ui/ListView.h"

namespace hyper {

// Общая часть обоих сканеров: список результатов плюс строки Rescan и Back.
class ScanAppBase : public AppScreen {
 public:
  // Номера служебных строк, считая от конца списка результатов.
  enum Extra { kRescanRow = 0, kBackRow = 1, kExtraRows = 2 };

  void onNext() override { list_.next(); }
  void onPrev() override { list_.prev(); }
  void onReveal() override { list_.markDirty(); }
  void onSelect() override;
  void onBack() override;

 protected:
  virtual void startScan() = 0;
  virtual void stopScan() = 0;
  int rowCount() const { return count_ + kExtraRows; }

  ListView     list_;
  int          count_ = 0;
  radio::State state_ = radio::State::Idle;
  char         badge_[8] = "";
};

class WifiScanApp : public ScanAppBase {
 public:
  void onEnter() override;
  bool render(M5Canvas& g) override;

 private:
  void startScan() override;
  void stopScan() override;

  radio::Net nets_[radio::kMaxResults];
  // Подписи строк живут между кадрами: список берёт их по указателю.
  char right_[radio::kMaxResults][12];
};

// Сколько сетей на каждом канале 2.4 ГГц — видно, где в эфире тесно.
class WifiChannelsApp : public AppScreen {
 public:
  void onEnter() override;
  void onNext() override {}                 // здесь нечего листать
  void onPrev() override { onBack(); }      // нижняя кнопка — тоже выход
  void onSelect() override;                 // OK — пересчитать
  void onBack() override;
  void onReveal() override { dirty_ = true; }
  bool render(M5Canvas& g) override;

 private:
  static constexpr int kChannels = 13;      // 2.4 ГГц, каналы 1..13

  void collect();

  radio::Net   nets_[radio::kMaxResults];
  uint8_t      perChannel_[kChannels] = {};
  uint8_t      peak_ = 0;
  int          total_ = 0;
  radio::State state_ = radio::State::Idle;
  bool         dirty_ = true;
};

}  // namespace hyper
