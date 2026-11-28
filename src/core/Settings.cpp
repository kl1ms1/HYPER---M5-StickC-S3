#include "Settings.h"

#if defined(ARDUINO)
#include <Preferences.h>
#endif

#ifndef HYPER_ROTATION
#define HYPER_ROTATION 1  // задаётся в platformio.ini, секция [hyper]
#endif

namespace hyper {
namespace {

// Подписи по-английски, как и названия приложений: встроенные шрифты M5GFX
// содержат только латиницу.
// Один цвет на весь интерфейс, как в Bruce: остальное — белый и серый на
// чёрном. Оттенки терминальные, а не пастельные.
const char* const kColorNames[] = {"Green", "Amber", "Cyan", "Red", "White", "Magenta"};
const uint32_t kColorValues[] = {0x33FF77, 0xFFB000, 0x00E5FF, 0xFF3B30, 0xE6ECF2, 0xFF3BD0};

const char* const kBootNames[] = {"Full", "Short", "Off"};
const char* const kBrightNames[] = {"25%", "50%", "75%", "100%"};
const uint8_t kBrightValues[] = {64, 110, 170, 255};
const char* const kSleepNames[] = {"30s", "1m", "3m", "Off"};
const uint32_t kSleepMs[] = {30000, 60000, 180000, 0};
const char* const kRotateNames[] = {"Normal", "Flip"};
const char* const kLauncherNames[] = {"Icons", "List", "Carousel"};
const char* const kBootLogoNames[] = {"Console", "Logo", "Matrix", "Radar", "Random"};
const char* const kKeysNames[] = {"Front OK", "Side OK"};

const OptionDef kDefs[kOptCount] = {
    {"Launcher", kLauncherNames, uint8_t(sizeof(kLauncherNames) / sizeof(*kLauncherNames))},
    {"Color", kColorNames, uint8_t(sizeof(kColorNames) / sizeof(*kColorNames))},
    {"Boot anim", kBootNames, uint8_t(sizeof(kBootNames) / sizeof(*kBootNames))},
    {"Brightness", kBrightNames, uint8_t(sizeof(kBrightNames) / sizeof(*kBrightNames))},
    {"Sleep", kSleepNames, uint8_t(sizeof(kSleepNames) / sizeof(*kSleepNames))},
    {"Rotate", kRotateNames, uint8_t(sizeof(kRotateNames) / sizeof(*kRotateNames))},
    {"Boot logo", kBootLogoNames, uint8_t(sizeof(kBootLogoNames) / sizeof(*kBootLogoNames))},
    {"Buttons", kKeysNames, uint8_t(sizeof(kKeysNames) / sizeof(*kKeysNames))},
};
static_assert(sizeof(kBootLogoNames) / sizeof(*kBootLogoNames) == int(BootStyle::Count),
              "Boot logo names must match BootStyle");

constexpr const char* kNvsNamespace = "astra";
constexpr const char* kNvsKey = "opts";

}  // namespace

Settings settings;

const Opt kMenuOrder[kOptCount] = {Opt::Launcher, Opt::Color,  Opt::BootLogo, Opt::Boot,
                                   Opt::Brightness, Opt::Sleep, Opt::Rotate,   Opt::Keys};

const OptionDef& optionDef(Opt o) { return kDefs[int(o)]; }

void Settings::begin() {
#if defined(ARDUINO)
  Preferences p;
  if (p.begin(kNvsNamespace, true)) {
    // Прошивка постарше могла сохранить меньше пунктов: берём сколько есть,
    // остальные остаются по умолчанию.
    uint8_t stored[kOptCount];
    const size_t len = p.getBytesLength(kNvsKey);
    if (len > 0 && len <= sizeof(stored) && p.getBytes(kNvsKey, stored, len) == len) {
      for (size_t i = 0; i < len; ++i)
        if (stored[i] < kDefs[i].count) v_[i] = stored[i];
    }
    p.end();
  }
#endif
}

void Settings::save() {
#if defined(ARDUINO)
  Preferences p;
  if (p.begin(kNvsNamespace, false)) {
    p.putBytes(kNvsKey, v_, sizeof(v_));
    p.end();
  }
#endif
}

void Settings::cycle(Opt o) {
  const int i = int(o);
  v_[i] = uint8_t((v_[i] + 1) % kDefs[i].count);
  save();
}

const char* Settings::choiceName(Opt o) const { return kDefs[int(o)].choices[get(o)]; }

gfx::Rgb Settings::accent() const { return gfx::rgb(kColorValues[get(Opt::Color)]); }

uint8_t Settings::brightness() const { return kBrightValues[get(Opt::Brightness)]; }

uint32_t Settings::sleepAfterMs() const { return kSleepMs[get(Opt::Sleep)]; }

uint32_t Settings::dimAfterMs() const {
  const uint32_t s = sleepAfterMs();
  return s ? s / 3 : 0;  // приглушаем экран на трети пути до сна
}

uint8_t Settings::rotation() const {
  return uint8_t((HYPER_ROTATION + 2 * get(Opt::Rotate)) % 4);
}

float Settings::bootSpeed() const {
  switch (get(Opt::Boot)) {
    case 0: return 1.f;
    case 1: return 2.f;
    default: return 0.f;  // выключена
  }
}

}  // namespace hyper
