#include "MenuScreen.h"

#include "../core/Sound.h"

namespace hyper {

void MenuScreen::onSelect() {
  const int i = list_.selected();
  if (i >= count_) {
    requestExit();
    return;
  }
  const Opt o = opts_[i];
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
      g, title_, "", count_ + 1,
      [](void* ctx, int i) -> ListRow {
        auto* self = static_cast<MenuScreen*>(ctx);
        if (i >= self->count_) return {"Back", "", -1};
        const Opt o = self->opts_[i];
        ListRow r;
        r.left = optionDef(o).title;
        r.right = settings.choiceName(o);
        r.accentRight = true;
        return r;
      },
      this, "");
}

}  // namespace hyper
