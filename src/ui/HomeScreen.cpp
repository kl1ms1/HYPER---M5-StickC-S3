#include "HomeScreen.h"

namespace hyper {

static uint16_t lerp565(uint16_t a, uint16_t b, uint8_t t) {
  int ar=(a>>11)&0x1F, ag=(a>>5)&0x3F, ab=a&0x1F;
  int br=(b>>11)&0x1F, bg=(b>>5)&0x3F, bb=b&0x1F;
  return (((ar+(br-ar)*t/255)<<11)|((ag+(bg-ag)*t/255)<<5)|(ab+(bb-ab)*t/255));
}

void HomeScreen::drawStatusBar(M5Canvas& g, int w) {
  g.setTextColor(0xFFFF);
  g.setTextSize(1);
  g.setTextDatum(middle_left);
  g.drawString("HYPER", 6, 9);
  if (!clock_.empty()) { g.setTextDatum(middle_center); g.drawString(clock_.c_str(), w/2, 9); }
  if (batt_ >= 0) {
    const int bw=22, bh=11, bx=w-bw-8, by=3;
    g.drawRoundRect(bx, by, bw, bh, 2, 0xFFFF);
    g.fillRect(bx+bw, by+3, 2, 5, 0xFFFF);
    g.fillRect(bx+2, by+2, (bw-4)*batt_/100, bh-4, batt_>20 ? 0x07FF : 0xF9A0);
  }
}

// Закруглённая иконка-квадрат (squircle) с бликом и подписью под ней.
void HomeScreen::drawIcon(M5Canvas& g, const AppTile& t, int cx, int cy, int box, bool sel) {
  const int hs = box / 2;
  const int x = cx - hs, y = cy - hs, rad = box / 4;   // скругление ~25% стороны

  // Заливка squircle вертикальным градиентом c1->c2 (построчно, с учётом скруглённых углов).
  for (int dy = 0; dy < box; ++dy) {
    int inset = 0;
    if (dy < rad)            inset = rad - (int)(sqrtf((float)(rad*rad - (rad-dy)*(rad-dy))) + 0.5f);
    else if (dy >= box-rad)  { int d = dy - (box-rad); inset = rad - (int)(sqrtf((float)(rad*rad - d*d)) + 0.5f); }
    uint16_t col = lerp565(t.c1, t.c2, (uint8_t)(dy * 255 / box));
    g.drawFastHLine(x + inset, y + dy, box - 2*inset, col);
  }

  // Верхний диагональный блик.
  g.fillCircle(x + box/3, y + box/3, box/6, 0xFFFF);

  // Рамка / выделение.
  if (sel) { g.drawRoundRect(x-2, y-2, box+4, box+4, rad+2, 0x07FF);
             g.drawRoundRect(x-3, y-3, box+6, box+6, rad+3, 0x07FF); }
  else     { g.drawRoundRect(x, y, box, box, rad, 0x4A69); }

  // Символ по центру.
  g.setTextColor(0xFFFF); g.setTextSize(2); g.setTextDatum(middle_center);
  g.drawString(t.glyph.c_str(), cx, cy);

  // Подпись под иконкой.
  g.setTextSize(1);
  g.setTextColor(sel ? 0x07FF : 0xC618);
  g.setTextDatum(top_center);
  g.drawString(t.name.c_str(), cx, y + box + 5);
}

bool HomeScreen::render(M5Canvas& g) {
  if (!dirty_) return false;
  const int W = g.width(), H = g.height();

  // Обои: диагональный градиент.
  for (int i = 0; i < H; ++i)
    g.drawFastHLine(0, i, W, lerp565(0x10BB, 0x1808, (uint8_t)(i*255/H)));

  drawStatusBar(g, W);

  // Две иконки текущей страницы в ряд.
  const int top = 22, bottom = 12;
  const int areaH = H - top - bottom;
  const int cellW = W / kCols, cellH = areaH / kRows;
  const int box = 56;                            // сторона squircle (крупнее, как раньше)
  int base = page() * kPerPage;
  for (int k = 0; k < kPerPage; ++k) {
    int i = base + k; if (i >= (int)tiles_.size()) break;
    int col = k % kCols, row = k / kCols;
    int cx = col * cellW + cellW / 2;
    int cy = top + row * cellH + cellH / 2 - 8;  // -8: место под подпись
    drawIcon(g, tiles_[i], cx, cy, box, i == sel_);
  }

  // Точки страниц снизу по центру.
  int pc = pageCount();
  if (pc > 1) {
    int dx = W/2 - pc*5;
    for (int p = 0; p < pc; ++p) {
      bool on = (p == page());
      g.fillRoundRect(dx + p*10, H-7, on?8:3, 3, 1, on ? 0x07FF : 0x4A69);
    }
  }

  dirty_ = false;
  return true;
}

}  // namespace hyper
