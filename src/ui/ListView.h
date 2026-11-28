#pragma once
//
// ListView — прокручиваемый список в стиле Astra: шапка с названием и
// счётчиком, крупные строки «слева подпись, справа значение», при
// необходимости полоски уровня сигнала. Выбранная строка залита акцентом,
// текст на ней чёрный — как подсветка в терминале. Справа узкая полоса
// прокрутки, список плавно доезжает до выбранной строки.
//
// Строки не хранятся внутри: список спрашивает их у владельца через функцию
// RowFn, поэтому сканеры отдают свои результаты без лишнего копирования.
//
#include <M5Unified.h>

#include "Gfx.h"
#include "Icons.h"

namespace hyper {

struct ListRow {
  const char* left = "";
  const char* right = "";
  int8_t bars = -1;            // 0..4 — полоски уровня; -1 — не рисовать
  bool accentRight = false;    // значение справа — цветом темы (настройки)
  Icon icon = Icon::None;      // маленький значок перед подписью
};

// Вернуть строку под номером index. ctx — то, что передали в draw().
using RowFn = ListRow (*)(void* ctx, int index);

class ListView {
 public:
  void reset() { sel_ = 0; pending_ = 0; scroll_ = 0.f; dirty_ = true; }
  void next() { step(+1); }
  void prev() { step(-1); }
  void markDirty() { dirty_ = true; }

  int selected() const { return sel_; }
  void select(int i) { sel_ = i < 0 ? 0 : i; pending_ = 0; dirty_ = true; }
  // Список стал короче — не даём выбору уехать за край.
  void clampTo(int count);

  // true — кадр нарисован.
  bool draw(M5Canvas& g, const char* title, const char* badge, int count, RowFn fn, void* ctx,
            const char* emptyText);

  static constexpr int kVisibleRows = gfx::kUiRows;

 private:
  void step(int d) { pending_ += d; dirty_ = true; }
  bool advance(int count);

  int      sel_ = 0;
  int      pending_ = 0;   // нажатия, учтём их, когда узнаем длину списка
  float    scroll_ = 0.f;  // номер верхней видимой строки
  uint32_t lastFrame_ = 0;
  bool     dirty_ = true;
};

}  // namespace hyper
