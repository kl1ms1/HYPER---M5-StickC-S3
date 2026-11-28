#pragma once
//
// CubeApp — куб, который крутится вместе со стиком (как в заводской
// прошивке M5StickC Plus): наклоны берутся из акселерометра, поворот вокруг
// вертикали — из гироскопа.
//
// Грани разноцветные и подписаны: UP / DOWN сверху и снизу, X и -X по бокам,
// Z и -Z спереди и сзади. В левом верхнем углу — показания акселерометра по
// осям X, Y, Z (в g).
//
// Кнопки: OK — калибровка (как держишь стик сейчас — так куб и стоит ровно,
// заодно запоминается дрейф гироскопа), боковая — вид (грани / грани с рёбрами
// / каркас), нижняя или удержание OK — выход.
//
#include "../ui/AppScreen.h"

namespace hyper {

class CubeApp : public AppScreen {
 public:
  void onEnter() override;
  void onReveal() override {}
  void onNext() override { mode_ = uint8_t((mode_ + 1) % 3); }
  void onPrev() override { requestExit(); }
  void onSelect() override;  // калибровка
  bool render(M5Canvas& g) override;

 private:
  void readSensors(uint32_t now);

  float    ax_ = 0.f, ay_ = 0.f, az_ = 1.f;     // ускорение, g
  float    gz_ = 0.f;                          // вращение вокруг Z, °/с
  float    pitch_ = 0.f, roll_ = 0.f, yaw_ = 0.f;  // радианы, сглаженные
  float    pitch0_ = 0.f, roll0_ = 0.f;        // «ровно» после калибровки
  float    gzBias_ = 0.f;                      // дрейф гироскопа
  uint32_t last_ = 0;
  uint32_t calibratedAt_ = 0;                  // для надписи «calibrated»
  uint8_t  mode_ = 0;
  bool     hasImu_ = false;
};

}  // namespace hyper
