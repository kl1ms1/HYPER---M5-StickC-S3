#pragma once
//
// ToolMenu — подменю категории: список утилит плюс «Back».
//
// Плитка на главном экране открывает не сразу инструмент, а этот список, так
// что под одной категорией живёт сколько угодно утилит. Сам список ничего не
// знает про них: ему передают таблицу пунктов, а выбранный экран он просит
// открыть через openChild().
//
#include "AppScreen.h"
#include "ListView.h"

namespace hyper {

struct ToolEntry {
  const char* name;
  AppScreen*  screen = nullptr;  // nullptr — пункт ещё не сделан
  const char* note = "";         // правая подпись, например «soon»
  void (*action)() = nullptr;    // вместо экрана — просто действие (Reboot)
};

class ToolMenu : public AppScreen {
 public:
  // items должен жить не меньше самого меню (обычно это static-таблица).
  void setup(const char* title, const ToolEntry* items, int count);

  void onEnter() override { list_.reset(); }
  void onReveal() override { list_.markDirty(); }
  void onNext() override { list_.next(); }
  void onPrev() override { list_.prev(); }
  void onSelect() override;
  bool render(M5Canvas& g) override;

 private:
  int rowCount() const { return count_ + 1; }  // пункты плюс «Back»

  const char*      title_ = "";
  const ToolEntry* items_ = nullptr;
  int              count_ = 0;
  ListView         list_;
};

}  // namespace hyper
