#pragma once
//
// Сканеры эфира: Wi-Fi и BLE. Оба только слушают — ничего не передают и никуда
// не подключаются (см. core/Radio).
//
// Кнопки как везде: A — вниз по списку, PWR — вверх, B — выбрать. Под
// результатами две служебные строки: «Rescan» — искать заново, «Back» — выйти
// на главный экран.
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
  void onSelect() override;

 protected:
  virtual void startScan() = 0;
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

  radio::Net nets_[radio::kMaxResults];
  // Подписи строк живут между кадрами: список берёт их по указателю.
  char right_[radio::kMaxResults][12];
};

// Сколько сетей на каждом канале 2.4 ГГц — видно, где в эфире тесно.
class WifiChannelsApp : public AppScreen {
 public:
  void onEnter() override;
  void onNext() override {}                 // здесь нечего листать
  void onPrev() override { requestExit(); }
  void onSelect() override;                 // B — пересчитать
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

class BleScanApp : public ScanAppBase {
 public:
  void onEnter() override;
  bool render(M5Canvas& g) override;

 private:
  void startScan() override;

  radio::Dev devs_[radio::kMaxResults];
  bool       pendingScan_ = false;  // кадр «Scanning» показан, можно искать
  char       right_[radio::kMaxResults][8];
};

}  // namespace hyper
