#include "Input.h"

#include "Settings.h"

#if !defined(ARDUINO)
#if __has_include(<SDL2/SDL.h>)
#include <SDL2/SDL.h>
#else
#include <SDL.h>
#endif
#endif

namespace hyper {
namespace input {
namespace {

constexpr int kKeys = int(Key::Count);

// Состояние одной логической кнопки. События живут ровно один кадр.
struct State {
  bool down = false;        // нажата по сырым данным
  bool suppressed = false;  // нажата до flush(): ждём отпускания молча
  bool longFired = false;   // удержание уже сработало, клика не будет
  uint32_t since = 0;       // когда нажали
  uint32_t lastRepeat = 0;
  bool pressedEv = false, clickedEv = false, longEv = false, repeatEv = false;
};
State states[kKeys];

void feed(State& s, bool raw, uint32_t now) {
  s.pressedEv = s.clickedEv = s.longEv = s.repeatEv = false;
  if (raw && !s.down) {  // нажали
    s.down = true;
    s.suppressed = false;
    s.longFired = false;
    s.since = now;
    s.pressedEv = true;
    return;
  }
  if (!raw && s.down) {  // отпустили
    s.down = false;
    s.clickedEv = !s.longFired && !s.suppressed;
    s.suppressed = false;
    return;
  }
  if (!raw || s.suppressed) return;
  if (!s.longFired && now - s.since >= kLongMs) {
    s.longFired = true;
    s.longEv = true;
    s.repeatEv = true;  // первый шаг автоповтора — вместе с удержанием
    s.lastRepeat = now;
  } else if (s.longFired && now - s.lastRepeat >= kRepeatMs) {
    s.repeatEv = true;
    s.lastRepeat = now;
  }
}

#if defined(ARDUINO)

// Контроллер питания M5PM1 на StickS3 (адрес и регистры — по документации
// M5Stack к M5PM1).
constexpr uint8_t kPm1Addr = 0x6E;
constexpr uint8_t kPm1BtnStatus = 0x48;  // [0] кнопка нажата сейчас
constexpr uint8_t kPm1BtnCfg1 = 0x49;    // [0] SINGLE_RST_DIS: клик не перезагружает
constexpr uint8_t kPm1BtnCfg2 = 0x4A;    // [0] DOUBLE_OFF_DIS: двойной клик не выключает
constexpr uint32_t kPm1Freq = 400000;
constexpr uint32_t kPm1PollMs = 15;

bool pm1Button = false;  // кнопка питания читается из PM1
bool pm1Raw = false;
bool pm1Last = false;
uint32_t pm1PolledAt = 0;

bool readPwr(uint32_t now) {
  if (!pm1Button) return M5.BtnPWR.isPressed();
  if (now - pm1PolledAt >= kPm1PollMs) {
    pm1PolledAt = now;
    const bool v = (M5.In_I2C.readRegister8(kPm1Addr, kPm1BtnStatus, kPm1Freq) & 0x01) != 0;
    // Два одинаковых чтения подряд — защита от дребезга.
    if (v == pm1Last) pm1Raw = v;
    pm1Last = v;
  }
  return pm1Raw;
}

void readRaw(bool raw[kKeys], uint32_t now) {
  const bool front = M5.BtnA.isPressed();
  const bool side = M5.BtnB.isPressed();
  const bool swap = settings.keysSwapped();
  raw[int(Key::Select)] = swap ? side : front;
  raw[int(Key::Next)] = swap ? front : side;
  raw[int(Key::Prev)] = readPwr(now);
}

#else  // эмулятор: опрашиваем клавиатуру SDL

void readRaw(bool raw[kKeys], uint32_t) {
  const Uint8* ks = SDL_GetKeyboardState(nullptr);
  raw[int(Key::Select)] = ks[SDL_SCANCODE_RETURN] || ks[SDL_SCANCODE_SPACE];
  raw[int(Key::Next)] = ks[SDL_SCANCODE_RIGHT] || ks[SDL_SCANCODE_DOWN];
  raw[int(Key::Prev)] = ks[SDL_SCANCODE_LEFT] || ks[SDL_SCANCODE_UP] ||
                        ks[SDL_SCANCODE_ESCAPE] || ks[SDL_SCANCODE_BACKSPACE];
}

#endif

}  // namespace

void begin() {
#if defined(ARDUINO)
  pm1Button = M5.getBoard() == m5::board_t::board_M5StickS3;
  if (pm1Button) {
    // Снять с кнопки аппаратные «клик — перезагрузка» и «двойной — выключение».
    // Включение по нажатию, когда плата выключена, остаётся как было.
    M5.In_I2C.bitOn(kPm1Addr, kPm1BtnCfg1, 0x01, kPm1Freq);
    M5.In_I2C.bitOn(kPm1Addr, kPm1BtnCfg2, 0x01, kPm1Freq);
  }
#endif
  flush();
}

void update() {
  M5.update();
  const uint32_t now = lgfx::millis();
  bool raw[kKeys] = {};
  readRaw(raw, now);
  for (int i = 0; i < kKeys; ++i) feed(states[i], raw[i], now);
}

bool clicked(Key k) { return states[int(k)].clickedEv; }
bool longPressed(Key k) { return states[int(k)].longEv; }
bool repeated(Key k) { return states[int(k)].repeatEv; }

bool isDown(Key k) {
  const State& s = states[int(k)];
  return s.down && !s.suppressed;
}

uint32_t heldMs(Key k) { return isDown(k) ? lgfx::millis() - states[int(k)].since : 0; }

bool anyPressed() {
  for (const State& s : states)
    if (s.pressedEv) return true;
  return false;
}

void flush() {
  for (State& s : states) {
    if (s.down) s.suppressed = true;
    s.pressedEv = s.clickedEv = s.longEv = s.repeatEv = false;
  }
}

}  // namespace input
}  // namespace hyper
