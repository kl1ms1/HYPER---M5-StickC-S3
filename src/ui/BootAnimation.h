#pragma once

#include <M5Unified.h>

namespace astra {

// Boot animation for Astra (~3.8 s):
//   1. a bright sparkle flashes in the centre and the letters of "Astra"
//      burst out of it, spinning and popping into place with an overshoot;
//   2. a light shine sweeps across the word;
//   3. rounded four-point sparkles bloom around the word in two waves,
//      the "hero" sparkles stay and gently pulse;
//   4. the frame fades to black.
//
// Everything is drawn into one off-screen canvas (240x135x16 bit) and pushed
// in a single transfer, so there is no flicker. Animation is time-based:
// a slower frame rate only skips frames, never slows the timeline.
class BootAnimation {
 public:
  // Blocking. Returns when the animation has finished. Any button press
  // jumps straight to the fade-out.
  static void play(M5GFX& display);
};

}  // namespace astra
