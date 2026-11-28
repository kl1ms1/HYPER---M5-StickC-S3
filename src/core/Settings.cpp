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
// «Auto» — цвет, который задан в пресете темы.
const char* const kColorNames[] = {"Auto",   "Green", "Amber", "Cyan",   "Red",  "White",
                                   "Magenta", "Purple", "Blue", "Orange", "Pink", "Yellow"};
const uint32_t kColorValues[] = {0,        0x33FF77, 0xFFB000, 0x00E5FF, 0xFF3B30, 0xE6ECF2,
                                 0xFF3BD0, 0xA64DFF, 0x3D7BFF, 0xFF8A1F, 0xFF6FAE, 0xFFE03B};

// Пресеты оформления. Внешний вид Bruce и Flipper повторён своими средствами:
// цвета, раскладка, выделение и шрифт — без чужих картинок и логотипов.
//   name      bg        ink       dim       accent    выделение          рамка  пикс.  центр  линия  лаунчер стол  меню
const gfx::Theme kThemes[] = {
    {"Astra",    0x000000, 0xE6ECF2, 0x707880, 0x33FF77, gfx::SelStyle::Outline, true,  false, false, false, 0, false, 0},
    {"Bruce",    0x000000, 0xFFFFFF, 0x8C8C8C, 0xA64DFF, gfx::SelStyle::Fill,    true,  false, true,  false, 0, false, 0},
    {"Flipper",  0xFF8A1F, 0x000000, 0x6B3A0E, 0x000000, gfx::SelStyle::Fill,    false, true,  false, true, 2, true , 1},
    {"Terminal", 0x000000, 0xB8FFC8, 0x3A7A48, 0x33FF77, gfx::SelStyle::Fill,    false, true,  false, true, 7, false, 1},
    {"Paper",    0xF2EFE6, 0x1A1A1A, 0x7A7468, 0x1A1A1A, gfx::SelStyle::Outline, true,  false, true,  false, 0, false, 0},
    {"Neon",     0x0A0014, 0xF0E6FF, 0x7A6A99, 0xFF2BD6, gfx::SelStyle::Outline, true,  false, true,  false, 10, false, 0},
    {"Ocean",    0x001018, 0xD8F3FF, 0x5A7F8C, 0x00C8FF, gfx::SelStyle::Fill,    true,  false, false, true, 1, false, 0},
};
constexpr int kThemeCount = sizeof(kThemes) / sizeof(*kThemes);
const char* const kThemeNames[kThemeCount] = {"Astra", "Bruce", "Flipper", "Terminal",
                                              "Paper", "Neon",  "Ocean"};
const char* const kBootSoundNames[] = {"Off", "Chime", "Retro", "Beep", "Custom"};
const char* const kClickNames[] = {"Off", "Soft", "Retro", "Custom"};
const char* const kVolumeNames[] = {"25%", "50%", "75%", "100%"};
const uint8_t kVolumeValues[] = {48, 96, 160, 230};
const char* const kTransitionNames[] = {"Auto", "Off", "Pixel", "Wipe"};

const char* const kBootNames[] = {"Full", "Short", "Off"};
const char* const kBrightNames[] = {"25%", "50%", "75%", "100%"};
const uint8_t kBrightValues[] = {64, 110, 170, 255};
const char* const kSleepNames[] = {"30s", "1m", "3m", "Off"};
const uint32_t kSleepMs[] = {30000, 60000, 180000, 0};
const char* const kRotateNames[] = {"Normal", "Flip"};
const char* const kLauncherNames[] = {"Auto", "Icons", "Rows",    "List", "Wii",  "DSi",
                                      "PS4",  "Vertical", "C64", "Compact", "MNTM", "CoverFlow"};
const char* const kFontNames[] = {"Auto", "Sans", "Serif", "Mono", "Round", "DejaVu", "Pixel"};
const char* const kDesktopNames[] = {"Auto", "On", "Off"};
const char* const kMascotNames[] = {"Dolphin", "Cat"};
const char* const kAnimSpeedNames[] = {"Slow", "Normal", "Fast"};
const char* const kDeskClockNames[] = {"Off", "Time", "Time+Date"};
const char* const kBootLogoNames[] = {"Console", "Logo",    "Matrix", "Radar",
                                      "Glitch",  "Minimal", "Random"};
const char* const kKeysNames[] = {"Front OK", "Side OK"};

const OptionDef kDefs[kOptCount] = {
    {"Main menu", kLauncherNames, uint8_t(sizeof(kLauncherNames) / sizeof(*kLauncherNames))},
    {"Color", kColorNames, uint8_t(sizeof(kColorNames) / sizeof(*kColorNames))},
    {"Boot anim", kBootNames, uint8_t(sizeof(kBootNames) / sizeof(*kBootNames))},
    {"Brightness", kBrightNames, uint8_t(sizeof(kBrightNames) / sizeof(*kBrightNames))},
    {"Sleep", kSleepNames, uint8_t(sizeof(kSleepNames) / sizeof(*kSleepNames))},
    {"Rotate", kRotateNames, uint8_t(sizeof(kRotateNames) / sizeof(*kRotateNames))},
    {"Boot logo", kBootLogoNames, uint8_t(sizeof(kBootLogoNames) / sizeof(*kBootLogoNames))},
    {"Buttons", kKeysNames, uint8_t(sizeof(kKeysNames) / sizeof(*kKeysNames))},
    {"Theme", kThemeNames, uint8_t(kThemeCount)},
    {"Boot sound", kBootSoundNames, uint8_t(sizeof(kBootSoundNames) / sizeof(*kBootSoundNames))},
    {"Key clicks", kClickNames, uint8_t(sizeof(kClickNames) / sizeof(*kClickNames))},
    {"Volume", kVolumeNames, uint8_t(sizeof(kVolumeNames) / sizeof(*kVolumeNames))},
    {"Transition", kTransitionNames, uint8_t(sizeof(kTransitionNames) / sizeof(*kTransitionNames))},
    {"Font", kFontNames, uint8_t(sizeof(kFontNames) / sizeof(*kFontNames))},
    {"Desktop", kDesktopNames, uint8_t(sizeof(kDesktopNames) / sizeof(*kDesktopNames))},
    {"Mascot", kMascotNames, uint8_t(sizeof(kMascotNames) / sizeof(*kMascotNames))},
    {"Anim speed", kAnimSpeedNames, uint8_t(sizeof(kAnimSpeedNames) / sizeof(*kAnimSpeedNames))},
    {"Desk clock", kDeskClockNames, uint8_t(sizeof(kDeskClockNames) / sizeof(*kDeskClockNames))},
};
static_assert(sizeof(kBootSoundNames) / sizeof(*kBootSoundNames) == int(BootSound::Count), "");
static_assert(sizeof(kClickNames) / sizeof(*kClickNames) == int(ClickSound::Count), "");
static_assert(sizeof(kBootLogoNames) / sizeof(*kBootLogoNames) == int(BootStyle::Count),
              "Boot logo names must match BootStyle");

constexpr const char* kNvsNamespace = "astra";
constexpr const char* kNvsKey = "opts";

}  // namespace

Settings settings;

const Opt kMenuOrder[kOptCount] = {
    Opt::Theme,     Opt::Color,  Opt::Font,       Opt::Transition, Opt::Launcher,
    Opt::Desktop,   Opt::Mascot, Opt::AnimSpeed,  Opt::DeskClock,  Opt::BootLogo,
    Opt::Boot,      Opt::BootSound, Opt::Clicks,  Opt::Volume,     Opt::Brightness,
    Opt::Sleep,     Opt::Rotate, Opt::Keys};

int themeCount() { return kThemeCount; }
const gfx::Theme& themePreset(int i) { return kThemes[i % kThemeCount]; }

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
  applyTheme();
  applyFont();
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
  if (o == Opt::Theme || o == Opt::Color) applyTheme();
  if (o == Opt::Font) applyFont();
}

void Settings::applyTheme() const { gfx::setTheme(kThemes[get(Opt::Theme)], accent()); }

Settings::Style Settings::launcherStyle() const {
  const uint8_t v = get(Opt::Launcher);
  return Style(v ? v - 1 : kThemes[get(Opt::Theme)].launcher);
}

bool Settings::desktop() const {
  const uint8_t v = get(Opt::Desktop);
  return v == 0 ? kThemes[get(Opt::Theme)].desktop : v == 1;
}

float Settings::animSpeed() const {
  static const float k[] = {0.5f, 1.f, 2.f};
  return k[get(Opt::AnimSpeed)];
}

void Settings::applyFont() const {
  switch (get(Opt::Font)) {
    case 1: gfx::setUiFonts(&fonts::FreeSans12pt7b, &fonts::FreeSansBold12pt7b, false); break;
    case 2: gfx::setUiFonts(&fonts::FreeSerif12pt7b, &fonts::FreeSerifBold12pt7b, false); break;
    case 3: gfx::setUiFonts(&fonts::FreeMono12pt7b, &fonts::FreeMonoBold12pt7b, false); break;
    case 4: gfx::setUiFonts(&fonts::Orbitron_Light_24, &fonts::Orbitron_Light_24, false); break;
    case 5: gfx::setUiFonts(&fonts::DejaVu24, &fonts::DejaVu24, false); break;
    case 6: gfx::setUiFonts(nullptr, nullptr, true); break;
    default: gfx::setUiFonts(nullptr, nullptr, false); break;  // как в теме
  }
}

uint8_t Settings::volume() const { return kVolumeValues[get(Opt::Volume)]; }

gfx::Transition Settings::transition() const {
  switch (get(Opt::Transition)) {
    case 1: return gfx::Transition::None;
    case 2: return gfx::Transition::Pixel;
    case 3: return gfx::Transition::Wipe;
    default:  // Auto: у пиксельных тем — квадратики, как на Flipper
      return kThemes[get(Opt::Theme)].pixelFont ? gfx::Transition::Pixel : gfx::Transition::None;
  }
}

const char* Settings::choiceName(Opt o) const { return kDefs[int(o)].choices[get(o)]; }

gfx::Rgb Settings::accent() const {
  const uint8_t c = get(Opt::Color);
  return gfx::rgb(c ? kColorValues[c] : kThemes[get(Opt::Theme)].accent);
}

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
