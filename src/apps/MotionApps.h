#pragma once
//
// CubeApp — куб, который крутится вместе со стиком (как в заводской
// прошивке M5StickC Plus): наклоны берутся из акселерометра, поворот вокруг
// вертикали — из гироскопа.
//
// Кнопки: OK — вид (каркас / грани / грани с рёбрами), боковая — обнулить
// поворот, нижняя или удержание OK — выход.
//
#include "../ui/AppScreen.h"

namespace hyper {

class CubeApp : public AppScreen {
 public:
  void onEnter() override;
  void onReveal() override {}
  void onNext() override { yaw_ = 0.f; }
  void onPrev() override { requestExit(); }
  void onSelect() override { mode_ = uint8_t((mode_ + 1) % 3); }
  bool render(M5Canvas& g) override;

 private:
  float    pitch_ = 0.f, roll_ = 0.f, yaw_ = 0.f;  // радианы
  uint32_t last_ = 0;
  uint8_t  mode_ = 1;
  bool     hasImu_ = false;
};

}  // namespace hyper
