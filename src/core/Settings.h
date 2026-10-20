#pragma once
//
// Settings — настройки Astra OS: тема, заставка, яркость, сон.
//
// Каждая настройка — это выбор из нескольких вариантов, описанный таблицей
// OptionDef. Благодаря этому экран настроек не знает про конкретные пункты и
// просто перебирает таблицу, а добавление настройки сводится к одной строке.
//
// Значения переживают перезагрузку (NVS). В эмуляторе на ПК NVS нет, поэтому
// там они живут только до выхода.
//
#include <stdint.h>

#include "../ui/Gfx.h"

namespace hyper {

enum class Opt : uint8_t { Theme, Boot, Brightness, Sleep, Count };
constexpr int kOptCount = int(Opt::Count);

struct OptionDef {
  const char* title;              // как называется настройка
  const char* const* choices;     // подписи вариантов
  uint8_t count;                  // сколько вариантов
};

const OptionDef& optionDef(Opt o);

class Settings {
 public:
  void begin();   // прочитать сохранённое
  void save();    // записать

  uint8_t get(Opt o) const { return v_[int(o)]; }
  void cycle(Opt o);                       // следующий вариант по кругу
  const char* choiceName(Opt o) const;     // подпись текущего варианта

  gfx::Rgb accent() const;                 // цвет темы
  uint8_t  brightness() const;             // 0..255 для setBrightness
  uint32_t sleepAfterMs() const;           // 0 — не засыпать
  uint32_t dimAfterMs() const;

  // Скорость boot-анимации: 0 — не показывать вовсе.
  float bootSpeed() const;

 private:
  uint8_t v_[kOptCount] = {0, 0, 2, 1};    // тема, заставка, яркость 75%, сон 1 мин
};

extern Settings settings;

}  // namespace hyper
