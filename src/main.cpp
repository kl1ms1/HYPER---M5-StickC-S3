#include <M5Unified.h>

#include "ui/BootAnimation.h"

void setup() {
  auto cfg = M5.config();
  M5.begin(cfg);
  M5.Display.setRotation(1);  // landscape 240x135
  M5.Display.setBrightness(160);

  astra::BootAnimation::play(M5.Display);

  // Placeholder until the launcher lands.
  M5.Display.setTextDatum(middle_center);
  M5.Display.setTextColor(TFT_WHITE);
  M5.Display.setFont(&fonts::FreeSansBold12pt7b);
  M5.Display.drawString("Astra", M5.Display.width() / 2, M5.Display.height() / 2);
}

void loop() {
  M5.update();
  delay(10);
}
