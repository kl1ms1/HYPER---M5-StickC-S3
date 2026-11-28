#pragma once
//
// Icons — векторные иконки приложений, как крупные значки в меню Bruce.
//
// Рисуются примитивами ui/Gfx со сглаживанием, поэтому один и тот же значок
// годится и на 60 точек в центре главного экрана, и на 16 в строке списка.
// Цвет один — так иконка перекрашивается вместе с темой.
//
#include "Gfx.h"

namespace hyper {

enum class Icon : uint8_t {
  None,
  Wifi,
  Bluetooth,
  Infrared,
  Tools,
  System,
  Settings,
  Clock,
  Power,
  Apps,      // сетка 2x2 — «приложения»
  Keyboard,  // BLE-клавиатура (Bad KB)
  Star,      // кастомизация Astra
  Mic,       // диктофон
  Cube,      // куб от гироскопа
};

namespace icons {

// cx, cy — центр, size — сторона квадрата, в который вписан значок.
void draw(gfx::Surface s, Icon icon, float cx, float cy, float size, gfx::Rgb col,
          float alpha = 1.f);

}  // namespace icons
}  // namespace hyper
