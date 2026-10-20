#pragma once
//
// Input — три логические кнопки StickC S3.
// На устройстве это физические кнопки, в эмуляторе на ПК (SDL) — клавиатура:
//   Next   = Btn A   = → или A
//   Select = Btn B   = Enter или B
//   Back   = Btn PWR = Esc или Backspace
//
#include <M5Unified.h>

namespace hyper {

enum class Key : uint8_t { Next, Select, Back };

namespace input {

void update();                         // раз за кадр; заодно вызывает M5.update()
bool clicked(Key k);                   // короткое нажатие отпущено в этом кадре
bool heldFor(Key k, uint32_t ms);      // удерживается не меньше ms
bool anyPressed();                     // любая кнопка нажата в этом кадре

}  // namespace input
}  // namespace hyper
