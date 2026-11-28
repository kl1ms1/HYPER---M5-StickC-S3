#include "MenuScreen.h"

#include "../core/Sound.h"

namespace hyper {

void MenuScreen::onSelect() {
  const int i = list_.selected();
  if (i >= kOptCount) {
    requestExit();
    return;
  }
  const Opt o = kMenuOrder[i];
  settings.cycle(o);
  list_.markDirty();
  // Звуковые настройки сразу дают послушать, что выбрали.
  if (o == Opt::BootSound) sound::boot();
  if (o == Opt::Clicks) sound::click();
  if (o == Opt::Volume) {
    sound::applyVolume();
    sound::playBoot(BootSound::Beep);
  }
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
