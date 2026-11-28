#pragma once
//
// Settings — настройки Astra OS: цвет, вид лаунчера, заставка, яркость, сон.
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

// Новые пункты добавляются только в конец: в памяти устройства значения
// лежат по порядку, и так старые сохранённые настройки не съезжают.
enum class Opt : uint8_t {
  Launcher, Color, Boot, Brightness, Sleep, Rotate, BootLogo, Keys, Count
};
constexpr int kOptCount = int(Opt::Count);

struct OptionDef {
  const char* title;              // как называется настройка
  const char* const* choices;     // подписи вариантов
  uint8_t count;                  // сколько вариантов
};

const OptionDef& optionDef(Opt o);

// В каком порядке пункты показаны на экране настроек.
extern const Opt kMenuOrder[kOptCount];

// Варианты заставки (настройка Boot logo).
enum class BootStyle : uint8_t { Console, Logo, Matrix, Radar, Random, Count };

class Settings {
 public:
  void begin();   // прочитать сохранённое
  void save();    // записать

  uint8_t get(Opt o) const { return v_[int(o)]; }
  void cycle(Opt o);                       // следующий вариант по кругу
  const char* choiceName(Opt o) const;     // подпись текущего варианта

  gfx::Rgb accent() const;                 // единственный цвет интерфейса
  uint8_t  brightness() const;             // 0..255 для setBrightness
  uint32_t sleepAfterMs() const;           // 0 — не засыпать
  uint32_t dimAfterMs() const;

  // Поворот для setRotation. Оба варианта — ландшафт, отличаются на 180
  // градусов, поэтому размер экрана не меняется и холст пересоздавать не надо.
  uint8_t rotation() const;

  // Скорость boot-анимации: 0 — не показывать вовсе.
  float bootSpeed() const;
  BootStyle bootStyle() const { return BootStyle(get(Opt::BootLogo)); }

  // Каким показывать главный экран.
  enum class Style : uint8_t { Icons, List, Carousel };
  Style launcherStyle() const { return Style(get(Opt::Launcher)); }

  // true — «OK» на боковой кнопке, а листает передняя (на случай другой
  // раскладки корпуса). По умолчанию OK — большая передняя кнопка.
  bool keysSwapped() const { return get(Opt::Keys) != 0; }

 private:
  // крупные иконки, зелёный, заставка, яркость 75%, сон 1 мин, поворот как
  // в platformio.ini, заставка-консоль, OK на передней кнопке
  uint8_t v_[kOptCount] = {0, 0, 0, 2, 1, 0, 0, 0};
};

extern Settings settings;

}  // namespace hyper
