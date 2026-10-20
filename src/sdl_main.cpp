// Точка входа эмулятора на ПК (PlatformIO env "emulator", SDL2).
// На устройстве этот файл пустой: там setup()/loop() вызывает Arduino.
#if !defined(ARDUINO)

#include <M5Unified.h>

void setup();
void loop();

static int user_func(bool* running) {
  setup();
  do {
    loop();
  } while (*running);
  return 0;
}

int main(int, char**) { return lgfx::Panel_sdl::main(user_func); }

#endif
