#include "ToolMenu.h"

namespace hyper {

void ToolMenu::setup(const char* title, const ToolEntry* items, int count) {
  title_ = title;
  items_ = items;
  count_ = count;
  list_.reset();
}

void ToolMenu::onSelect() {
  const int i = list_.selected();
  if (i >= count_) {
    requestExit();
    return;
  }
  if (items_[i].screen) {
    openChild(items_[i].screen);
  } else if (items_[i].action) {
    items_[i].action();
  }
  // У пункта без экрана и действия выбирать пока нечего.
}

bool ToolMenu::render(M5Canvas& g) {
  return list_.draw(
      g, title_, "", rowCount(),
      [](void* ctx, int i) -> ListRow {
        auto* self = static_cast<ToolMenu*>(ctx);
        if (i >= self->count_) return {"Back", "", -1};
        return {self->items_[i].name, self->items_[i].note, -1};
      },
      this, "");
}

}  // namespace hyper
