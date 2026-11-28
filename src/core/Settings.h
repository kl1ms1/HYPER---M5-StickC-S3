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
  Launcher, Color, Boot, Brightness, Sleep, Rotate, BootLogo, Keys,
  Theme, BootSound, Clicks, Volume, Transition,
  Font, Desktop, Mascot, AnimSpeed, DeskClock, Count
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
enum class BootStyle : uint8_t { Console, Logo, Matrix, Radar, Glitch, Minimal, Random, Count };

// Звук при включении и щелчки кнопок.
enum class BootSound : uint8_t { Off, Chime, Retro, Beep, Custom, Count };
enum class ClickSound : uint8_t { Off, Soft, Retro, Custom, Count };

// Пресеты оформления: каждый задаёт фон, текст, выделение, рамку и шрифт.
int themeCount();
const gfx::Theme& themePreset(int i);

class Settings {
 public:
  void begin();   // прочитать сохранённое
  void save();    // записать

  uint8_t get(Opt o) const { return v_[int(o)]; }
  void cycle(Opt o);                       // следующий вариант по кругу
  const char* choiceName(Opt o) const;     // подпись текущего варианта

  gfx::Rgb accent() const;                 // цвет темы: из пресета или из Color
  void applyTheme() const;                 // включить пресет в ui/Gfx
  uint8_t  brightness() const;             // 0..255 для setBrightness
  uint32_t sleepAfterMs() const;           // 0 — не засыпать
  uint32_t dimAfterMs() const;

  // Поворот для setRotation. Оба варианта — ландшафт, отличаются на 180
  // градусов, поэтому размер экрана не меняется и холст пересоздавать не надо.
  uint8_t rotation() const;

  // Скорость boot-анимации: 0 — не показывать вовсе.
  float bootSpeed() const;
  BootStyle bootStyle() const { return BootStyle(get(Opt::BootLogo)); }
  BootSound bootSound() const { return BootSound(get(Opt::BootSound)); }
  ClickSound clickSound() const { return ClickSound(get(Opt::Clicks)); }
  uint8_t volume() const;                  // 0..255 для динамика
  gfx::Transition transition() const;      // переход между экранами (Auto — по теме)

  // Каким показывать главное меню (Auto — как принято в пресете). Стили
  // повторяют раскладки главного меню прошивки Momentum для Flipper Zero.
  enum class Style : uint8_t {
    Icons,      // крупная иконка, как в Bruce
    Rows,       // строки со значками (4 на экран)
    List,       // три строки, средняя в рамке
    Wii,        // плитки 3x2
    Dsi,        // ряд значков, выбранный в рамке со START, имя сверху
    Ps4,        // ряд квадратов, выбранный крупнее, имя справа
    Vertical,   // узкая колонка по центру
    C64,        // «BASIC»-экран: нумерованный список в два столбца
    Compact,    // мелкий список в два столбца по 8
    Mntm,       // панель статуса слева, значок в центре, список справа
    CoverFlow,  // карусель «обложек»
  };
  Style launcherStyle() const;

  // Рабочий стол (как экран блокировки Flipper): есть ли он и кто на нём живёт.
  bool desktop() const;
  enum class Mascot : uint8_t { Dolphin, Cat };
  Mascot mascot() const { return Mascot(get(Opt::Mascot)); }
  float animSpeed() const;                 // 0.5 / 1 / 2
  uint8_t deskClock() const { return get(Opt::DeskClock); }  // 0 нет, 1 время, 2 время+дата

  void applyFont() const;                  // включить шрифт из настройки Font

  // true — «OK» на боковой кнопке, а листает передняя (на случай другой
  // раскладки корпуса). По умолчанию OK — большая передняя кнопка.
  bool keysSwapped() const { return get(Opt::Keys) != 0; }

 private:
  // вид и цвет — как в пресете, заставка полная, яркость 75%, сон 1 мин,
  // поворот как в platformio.ini, заставка-консоль, OK на передней кнопке,
  // тема Astra, звук включения «Chime», без щелчков, громкость 50%
  uint8_t v_[kOptCount] = {0, 0, 0, 2, 1, 0, 0, 0, 0, 1, 0, 1, 0, 0, 0, 0, 1, 1};
};

extern Settings settings;

}  // namespace hyper
