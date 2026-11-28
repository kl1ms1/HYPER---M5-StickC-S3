#pragma once
//
// Desktop — рабочий стол (экран до главного меню), как на Flipper Zero:
// живёт пиксельный персонаж, сцены сменяют друг друга, а если стик долго не
// трогать — персонаж засыпает.
//
// Персонажи свои, нарисованы здесь по клеточкам (без чужой графики):
//   Dolphin — дельфин: плывёт по волнам, выпрыгивает из воды, машет
//             плавником и что-то говорит, спит на воде;
//   Cat     — кот: моргает, машет хвостом, болтает, спит.
//
#include "../core/Settings.h"
#include "Gfx.h"

namespace hyper {
namespace desktop {

// t — время анимации в мс (уже с учётом скорости), asleep — давно не трогали.
// Рисует под статус-баром (ниже y = 20).
void draw(M5Canvas& g, gfx::Surface s, uint32_t t, bool asleep, Settings::Mascot mascot);

}  // namespace desktop
}  // namespace hyper
