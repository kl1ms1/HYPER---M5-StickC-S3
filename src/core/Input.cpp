#include "Input.h"

#if !defined(ARDUINO)
#if __has_include(<SDL2/SDL.h>)
#include <SDL2/SDL.h>
#else
#include <SDL.h>
#endif
#endif

namespace hyper {
namespace input {

#if defined(ARDUINO)

namespace {
m5::Button_Class& button(Key k) {
  switch (k) {
    case Key::Next:   return M5.BtnA;
    case Key::Select: return M5.BtnB;
    default:          return M5.BtnPWR;
  }
}
}  // namespace

void update() { M5.update(); }
bool clicked(Key k) { return button(k).wasClicked(); }
bool heldFor(Key k, uint32_t ms) { return button(k).pressedFor(ms); }
bool anyPressed() { return M5.BtnA.wasPressed() || M5.BtnB.wasPressed() || M5.BtnPWR.wasPressed(); }

#else  // эмулятор: опрашиваем клавиатуру SDL

namespace {
constexpr uint32_t kClickMaxMs = 600;  // дольше — уже удержание, а не клик

struct State {
  bool down = false, pressed = false, clicked = false;
  uint32_t since = 0;
};
State states[3];

bool keyDown(const Uint8* ks, Key k) {
  switch (k) {
    case Key::Next:   return ks[SDL_SCANCODE_RIGHT] || ks[SDL_SCANCODE_A];
    case Key::Select: return ks[SDL_SCANCODE_RETURN] || ks[SDL_SCANCODE_B];
    default:          return ks[SDL_SCANCODE_ESCAPE] || ks[SDL_SCANCODE_BACKSPACE];
  }
}
}  // namespace

void update() {
  M5.update();
  const Uint8* ks = SDL_GetKeyboardState(nullptr);
  const uint32_t now = lgfx::millis();
  for (int i = 0; i < 3; ++i) {
    State& s = states[i];
    const bool d = keyDown(ks, Key(i));
    s.pressed = d && !s.down;
    s.clicked = !d && s.down && now - s.since < kClickMaxMs;
    if (s.pressed) s.since = now;
    s.down = d;
  }
}
bool clicked(Key k) { return states[int(k)].clicked; }
bool heldFor(Key k, uint32_t ms) {
  const State& s = states[int(k)];
  return s.down && lgfx::millis() - s.since >= ms;
}
bool anyPressed() { return states[0].pressed || states[1].pressed || states[2].pressed; }

#endif

}  // namespace input
}  // namespace hyper
