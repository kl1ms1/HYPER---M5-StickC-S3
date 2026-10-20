#pragma once

#include <M5Unified.h>

namespace hyper {

// Boot animation for Astra OS (~5 s):
//   1. a bright sparkle flashes in the centre and the letters of "Astra"
//      burst out of it, spinning and popping into place with an overshoot;
//   2. a light shine sweeps across the word;
//   3. rounded four-point sparkles bloom around the word in two waves,
//      the "hero" sparkles stay and gently pulse;
//   4. "Astra" lights up and slides left while "OS" whooshes up from below
//      the screen next to it; the sparkles stay where they are;
//   5. the frame fades to black.
//
// Everything is drawn into one off-screen canvas (240x135x16 bit) and pushed
// in a single transfer, so there is no flicker. Animation is time-based:
// a slower frame rate only skips frames, never slows the timeline.
// Needs ~130 KB of RAM while playing; call it before allocating other
// full-screen sprites.
class BootAnimation {
 public:
  // Blocking. Returns when the animation has finished. Any button press
  // jumps straight to the final frame and the fade-out.
  // speed scales the timeline: 2 plays it twice as fast, 0 skips it entirely.
  static void play(M5GFX& display, float speed = 1.f);
};

}  // namespace hyper
