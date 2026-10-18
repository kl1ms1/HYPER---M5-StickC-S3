#include "HomeScreen.h"

namespace hyper {

// Линейная интерполяция двух RGB565 цветов (t: 0..255).
static uint16_t lerp565(uint16_t a, uint16_t b, uint8_t t) {
  int ar=(a>>11)&0x1F, ag=(a>>5)&0x3F, ab=a&0x1F;
  int br=(b>>11)&0x1F, bg=(b>>5)&0x3F, bb=b&0x1F;
  int r=ar+(br-ar)*t/255, gg=ag+(bg-ag)*t/255, bl=ab+(bb-ab)*t/255;
  return (r<<11)|(gg<<5)|bl;
}

void HomeScreen::drawStatusBar(M5Canvas& g, int w) {
  g.setTextDatum(middle_left);
  g.setTextColor(0xFFFF);
  g.setTextSize(1);
  g.drawString("HYPER", 6, 10);

  if (!clock_.empty()) {
    g.setTextDatum(middle_center);
    g.drawString(clock_.c_str(), w/2, 10);
  }

  if (batt_ >= 0) {
    const int bw=22, bh=11, bx=w-bw-10, by=5;
    g.drawRoundRect(bx, by, bw, bh, 2, 0xFFFF);
    g.fillRect(bx+bw, by+3, 2, 5, 0xFFFF);
    int fillw = (bw-4) * batt_ / 100;
    uint16_t col = batt_ > 20 ? 0x07FF : 0xF9A0;  // бирюза / оранжевый при низком
    g.fillRect(bx+2, by+2, fillw, bh-4, col);
  }
}

void HomeScreen::drawTile(M5Canvas& g, const AppTile& t, int x, int y, int w, int h, bool sel) {
  const int r = 14;
  // «Стекло»: заливка полупрозрачной панелью (имитация градиентом сверху вниз).
  for (int i = 0; i < h; ++i) {
    uint16_t row = lerp565(0x4208, 0x1082, (uint8_t)(i*255/h)); // светлее сверху
    g.drawFastHLine(x, y+i, w, row);
  }
  g.drawRoundRect(x, y, w, h, r, sel ? 0x07FF : 0x4A69);
  if (sel) g.drawRoundRect(x+1, y+1, w-2, h-2, r-1, 0x07FF); // двойная рамка = выделение

  // Верхний блик стекла.
  g.drawFastHLine(x+r, y+2, w-2*r, 0x9CF3);

  // Иконка-плашка с градиентом c1->c2.
  const int is=40, ix=x+14, iy=y+14;
  for (int i=0;i<is;++i){
    uint16_t col=lerp565(t.c1,t.c2,(uint8_t)(i*255/is));
    g.drawFastHLine(ix, iy+i, is, col);
  }
  g.drawRoundRect(ix, iy, is, is, 10, 0xFFFF);
  g.setTextDatum(middle_center);
  g.setTextColor(0xFFFF);
  g.setTextSize(2);
  g.drawString(t.glyph.c_str(), ix+is/2, iy+is/2);

  // Название.
  g.setTextDatum(bottom_left);
  g.setTextSize(2);
  g.setTextColor(0xFFFF);
  g.drawString(t.name.c_str(), x+14, y+h-12);
}

bool HomeScreen::render(M5Canvas& g) {
  if (!dirty_) return false;
  const int W = g.width(), H = g.height();

  // Фон-обои: вертикальный градиент.
  for (int i=0;i<H;++i){
    uint16_t row=lerp565(0x10BB, 0x1808, (uint8_t)(i*255/H));
    g.drawFastHLine(0,i,W,row);
  }

  drawStatusBar(g, W);

  // Две плитки текущей страницы (вертикально).
  const int top=34, bottom=8, gap=12;
  const int areaH=H-top-bottom;
  const int tileH=(areaH-gap)/kPerPage;
  const int tx=10, tw=W-20;

  int base = page()*kPerPage;
  for (int k=0;k<kPerPage;++k){
    int i=base+k; if (i>=(int)tiles_.size()) break;
    int ty=top + k*(tileH+gap);
    drawTile(g, tiles_[i], tx, ty, tw, tileH, i==sel_);
  }

  // Индикатор страниц справа.
  int pc=pageCount();
  if (pc>1){
    int dy=H/2 - pc*5;
    for (int p=0;p<pc;++p){
      bool on=(p==page());
      g.fillRoundRect(W-5, dy+p*10, 3, on?8:3, 1, on?0x07FF:0x4A69);
    }
  }

  dirty_=false;
  return true;
}

}  // namespace hyper
