#include "MenuScreen.h"

namespace hyper {

void MenuScreen::onSelect() {
  const int i = list_.selected();
  if (i >= kOptCount) {
    requestExit();
    return;
  }
  settings.cycle(kMenuOrder[i]);
  list_.markDirty();
}

bool MenuScreen::render(M5Canvas& g) {
  return list_.draw(
      g, "Settings", "", kRows,
      [](void*, int i) -> ListRow {
        if (i >= kOptCount) return {"Back", "", -1};
        const Opt o = kMenuOrder[i];
        ListRow r;
        r.left = optionDef(o).title;
        r.right = settings.choiceName(o);
        r.accentRight = true;
        return r;
      },
      this, "");
}

}  // namespace hyper
