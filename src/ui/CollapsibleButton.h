#pragma once
//
// CollapsibleButton — a generic, reusable UI widget for M5StickC S3 (M5Unified / M5GFX).
//
// It is just a button in a vertical list that can:
//   - be selected / navigated with the device buttons,
//   - scroll when the list is taller than the screen,
//   - expand ("open") to reveal an empty content area below its label, and collapse again.
//
// There is deliberately NO behaviour inside an opened button. The body is an empty
// rectangle that you draw into yourself via the onDrawBody callback. What a button
// does is entirely up to the code you attach to it.
//
#include <M5Unified.h>
#include <functional>
#include <vector>

namespace hyper {

struct ButtonStyle {
  uint16_t bg        = 0x0000;  // list background
  uint16_t item      = 0x18E3;  // unselected item fill
  uint16_t itemSel   = 0x05BF;  // selected item fill
  uint16_t text      = 0xFFFF;  // label colour
  uint16_t textSel   = 0xFFFF;  // selected label colour
  uint16_t body      = 0x0841;  // expanded body fill (empty area you draw into)
  int16_t  rowH      = 22;      // collapsed row height, px
  int16_t  bodyH     = 70;      // expanded body height, px
  int16_t  padX      = 6;       // horizontal text padding
  int16_t  gap       = 2;       // gap between rows
};

// One entry in the list. `label` is shown on the button. `onDrawBody` (optional) is
// called with the pixel rect of the empty area when the button is expanded, so you can
// render whatever you want there later. Leave it null for a blank body.
struct ButtonItem {
  std::string label;
  bool expanded = false;
  std::function<void(M5Canvas& g, int16_t x, int16_t y, int16_t w, int16_t h)> onDrawBody = nullptr;
};

class CollapsibleList {
 public:
  explicit CollapsibleList(ButtonStyle style = ButtonStyle{}) : style_(style) {}

  // Build the list.
  void add(const std::string& label,
           std::function<void(M5Canvas&, int16_t, int16_t, int16_t, int16_t)> onDrawBody = nullptr) {
    items_.push_back(ButtonItem{label, false, std::move(onDrawBody)});
  }
  void clear() { items_.clear(); selected_ = 0; scroll_ = 0; }
  size_t size() const { return items_.size(); }
  int    selectedIndex() const { return selected_; }
  bool   isExpanded(int i) const { return i >= 0 && i < (int)items_.size() && items_[i].expanded; }

  // Navigation — wire these to your buttons however you like.
  void next()   { if (!items_.empty()) { selected_ = (selected_ + 1) % items_.size(); dirty_ = true; } }
  void prev()   { if (!items_.empty()) { selected_ = (selected_ - 1 + items_.size()) % items_.size(); dirty_ = true; } }
  void toggle() { if (inRange()) { items_[selected_].expanded = !items_[selected_].expanded; dirty_ = true; } }
  void collapseAll() { for (auto& it : items_) it.expanded = false; dirty_ = true; }

  void markDirty() { dirty_ = true; }

  // Render into a canvas sized to the screen (or a sub-region). Returns false if nothing
  // changed since the last draw, so you can skip the flush.
  bool render(M5Canvas& g);

 private:
  bool inRange() const { return selected_ >= 0 && selected_ < (int)items_.size(); }
  int16_t itemHeight(const ButtonItem& it) const {
    return style_.rowH + (it.expanded ? style_.bodyH : 0) + style_.gap;
  }
  void ensureSelectedVisible(int16_t viewH);

  ButtonStyle style_;
  std::vector<ButtonItem> items_;
  int     selected_ = 0;
  int16_t scroll_   = 0;      // pixels scrolled from top
  bool    dirty_    = true;
};

}  // namespace hyper
