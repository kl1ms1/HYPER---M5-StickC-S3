#include "CollapsibleButton.h"

namespace hyper {

void CollapsibleList::ensureSelectedVisible(int16_t viewH) {
  // Compute the top offset of the selected item and its full height.
  int16_t top = 0;
  for (int i = 0; i < selected_ && i < (int)items_.size(); ++i) top += itemHeight(items_[i]);
  int16_t h = inRange() ? itemHeight(items_[selected_]) : style_.rowH;

  if (top < scroll_) {
    scroll_ = top;                       // selected item is above the viewport
  } else if (top + h > scroll_ + viewH) {
    scroll_ = top + h - viewH;           // selected item is below the viewport
  }
  if (scroll_ < 0) scroll_ = 0;
}

bool CollapsibleList::render(M5Canvas& g) {
  if (!dirty_) return false;

  const int16_t W = g.width();
  const int16_t H = g.height();
  ensureSelectedVisible(H);

  g.fillScreen(style_.bg);
  g.setTextDatum(middle_left);

  int16_t y = -scroll_;
  for (int i = 0; i < (int)items_.size(); ++i) {
    ButtonItem& it = items_[i];
    const bool sel = (i == selected_);

    // Skip rows fully outside the viewport (cheap culling).
    const int16_t rowBottom = y + itemHeight(it);
    if (rowBottom < 0) { y = rowBottom; continue; }
    if (y > H) break;

    // The button head.
    g.fillRoundRect(2, y, W - 4, style_.rowH, 3, sel ? style_.itemSel : style_.item);
    g.setTextColor(sel ? style_.textSel : style_.text);
    g.setTextSize(1);
    // A little caret showing collapsed/expanded state.
    g.drawString(it.expanded ? "v" : ">", style_.padX, y + style_.rowH / 2);
    g.drawString(it.label.c_str(), style_.padX + 12, y + style_.rowH / 2);

    y += style_.rowH;

    // The expanded body: an empty area you own. We only paint the background and,
    // if provided, hand the rect to your draw callback.
    if (it.expanded) {
      const int16_t bx = 4, bw = W - 8, bh = style_.bodyH;
      g.fillRoundRect(bx, y, bw, bh, 3, style_.body);
      if (it.onDrawBody) it.onDrawBody(g, bx, y, bw, bh);
      y += bh;
    }
    y += style_.gap;
  }

  // A thin scrollbar when content overflows.
  int16_t total = 0;
  for (auto& it : items_) total += itemHeight(it);
  if (total > H) {
    const int16_t barH = std::max<int16_t>(12, (int16_t)((int32_t)H * H / total));
    const int16_t barY = (int16_t)((int32_t)scroll_ * (H - barH) / (total - H));
    g.fillRoundRect(W - 3, barY, 2, barH, 1, style_.itemSel);
  }

  dirty_ = false;
  return true;
}

}  // namespace hyper
