#pragma once
//
// Gfx — примитивы рисования со сглаживанием поверх 16-битного холста M5Canvas.
//
// Встроенные drawRoundRect/fillCircle рисуют «лесенкой», а setTextSize(2)
// растягивает мелкий шрифт в квадратные блоки — отсюда пиксельный вид.
// Здесь всё считается в float и кладётся в буфер с покрытием пикселя (AA),
// а текст рисуется крупным шрифтом и уменьшается со сглаживанием.
//
// Все функции пишут прямо в буфер спрайта, поэтому холст должен быть 16-битным
// (setColorDepth(16) до createSprite).
//
#include <M5Unified.h>

#include <algorithm>
#include <math.h>
#include <stdint.h>

namespace hyper {
namespace gfx {

// ---------------------------------------------------------------------------
// Цвет. RGB565 в буфере спрайта лежит с переставленными байтами.
// ---------------------------------------------------------------------------

struct Rgb {
  int r, g, b;
};

inline Rgb rgb(uint32_t c) { return {int(c >> 16) & 0xFF, int(c >> 8) & 0xFF, int(c) & 0xFF}; }

inline float clamp01(float v) { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline Rgb mix(Rgb a, Rgb b, float t) {
  return {int(lerpf(a.r, b.r, t)), int(lerpf(a.g, b.g, t)), int(lerpf(a.b, b.b, t))};
}

inline uint16_t pack565(int r, int g, int b) {
  r = r < 0 ? 0 : (r > 255 ? 255 : r);
  g = g < 0 ? 0 : (g > 255 ? 255 : g);
  b = b < 0 ? 0 : (b > 255 ? 255 : b);
  return uint16_t(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}
inline uint16_t pack565(Rgb c) { return pack565(c.r, c.g, c.b); }
inline Rgb unpack565(uint16_t c) {
  return {((c >> 8) & 0xF8) | (c >> 13), ((c >> 3) & 0xFC) | ((c >> 9) & 0x03),
          ((c << 3) & 0xF8) | ((c >> 2) & 0x07)};
}

inline uint16_t loadPx(const uint16_t* p) { return __builtin_bswap16(*p); }
inline void storePx(uint16_t* p, uint16_t c) { *p = __builtin_bswap16(c); }

// Обычное наложение «поверх», a в [0..1].
inline void blendPx(uint16_t* p, Rgb c, float a) {
  int ia = int(a * 256.f);
  if (ia <= 0) return;
  if (ia > 256) ia = 256;
  const Rgb d = unpack565(loadPx(p));
  storePx(p, pack565(d.r + (((c.r - d.r) * ia) >> 8), d.g + (((c.g - d.g) * ia) >> 8),
                     d.b + (((c.b - d.b) * ia) >> 8)));
}

// Сложение — для света: бликов, свечения, звёзд.
inline void addPx(uint16_t* p, Rgb c, float a) {
  const int ia = int(a * 256.f);
  if (ia <= 0) return;
  const Rgb d = unpack565(loadPx(p));
  storePx(p, pack565(d.r + ((c.r * ia) >> 8), d.g + ((c.g * ia) >> 8), d.b + ((c.b * ia) >> 8)));
}

// Умножение — для теней.
inline void mulPx(uint16_t* p, float k) {
  const int ik = int(clamp01(k) * 256.f);
  const Rgb d = unpack565(loadPx(p));
  storePx(p, pack565((d.r * ik) >> 8, (d.g * ik) >> 8, (d.b * ik) >> 8));
}

// ---------------------------------------------------------------------------
// Поверхность и прямоугольник отсечения
// ---------------------------------------------------------------------------

struct Surface {
  uint16_t* px = nullptr;
  int w = 0, h = 0;

  explicit operator bool() const { return px != nullptr; }
  uint16_t* row(int y) const { return px + y * w; }
};

// Буфер холста как поверхность. Пустая, если холст не 16-битный.
Surface surfaceOf(M5Canvas& canvas);

struct Box {
  int x0, y0, x1, y1;
};

inline Box clip(Surface s, Box b) {
  return {std::max(b.x0, 0), std::max(b.y0, 0), std::min(b.x1, s.w - 1), std::min(b.y1, s.h - 1)};
}
inline Box boxAround(float cx, float cy, float rx, float ry) {
  return {int(floorf(cx - rx)), int(floorf(cy - ry)), int(ceilf(cx + rx)), int(ceilf(cy + ry))};
}

// ---------------------------------------------------------------------------
// Плавности
// ---------------------------------------------------------------------------

inline float easeOutCubic(float t) { t = 1.f - t; return 1.f - t * t * t; }
inline float easeInCubic(float t) { return t * t * t; }
inline float easeInOutCubic(float t) {
  return t < 0.5f ? 4.f * t * t * t : 1.f - powf(-2.f * t + 2.f, 3.f) * 0.5f;
}
inline float easeOutBack(float t, float s = 1.70158f) {
  t -= 1.f;
  return 1.f + t * t * ((s + 1.f) * t + s);
}
inline float progress(uint32_t t, uint32_t start, uint32_t dur) {
  return t <= start ? 0.f : clamp01(float(t - start) / float(dur));
}

// ---------------------------------------------------------------------------
// Фигуры. cx/cy — центр, half — половина стороны/ширины.
// Везде покрытие пикселя считается по расстоянию до края, поэтому края мягкие.
// ---------------------------------------------------------------------------

// Мягкое эллиптическое свечение (сложением).
void radialGlow(Surface s, float cx, float cy, float rx, float ry, Rgb col, float alpha);

// Прямоугольник по углам (x0,y0)-(x1,y1) включительно; radius 0 — острые углы.
void fillRoundRect(Surface s, float x0, float y0, float x1, float y1, float radius, Rgb col,
                   float alpha = 1.f);
void strokeRoundRect(Surface s, float x0, float y0, float x1, float y1, float radius, float width,
                     Rgb col, float alpha = 1.f);

// Затемнение всего кадра: k = 1 без изменений, k = 0 чёрный.
void darken(Surface s, float k);

// Круг и кольцо. r — радиус до середины контура.
void fillCircle(Surface s, float cx, float cy, float r, Rgb col, float alpha = 1.f);
void strokeCircle(Surface s, float cx, float cy, float r, float width, Rgb col, float alpha = 1.f);

// Отрезок толщиной width со скруглёнными концами.
void line(Surface s, float x0, float y0, float x1, float y1, float width, Rgb col,
          float alpha = 1.f);

// Дуга окружности от угла a0 до a1 (радианы, a1 > a0). Угол 0 — вправо, растёт
// по часовой стрелке, потому что ось y на экране смотрит вниз. Концы скруглены.
void arc(Surface s, float cx, float cy, float r, float width, float a0, float a1, Rgb col,
         float alpha = 1.f);

// Залитый выпуклый четырёхугольник (вершины по кругу) — без шва по диагонали,
// который остаётся, если собирать его из двух треугольников.
void fillQuad(Surface s, const float xs[4], const float ys[4], Rgb col, float alpha = 1.f);

// Залитый треугольник; порядок вершин любой.
void fillTriangle(Surface s, float x0, float y0, float x1, float y1, float x2, float y2, Rgb col,
                  float alpha = 1.f);

// ---------------------------------------------------------------------------
// Текст
// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// Тема: фон, цвет текста, как выделяется строка, рамка, шрифт. Пресеты (Astra,
// Bruce, Flipper…) — в core/Settings; здесь только то, чем рисуют экраны.
// ---------------------------------------------------------------------------

enum class SelStyle : uint8_t {
  Outline,  // тонкий контур цветом темы, текст цветом темы
  Fill,     // строка залита цветом темы, текст цветом фона
};

struct Theme {
  const char* name;
  uint32_t bg, ink, dim;  // фон, текст, второстепенный текст (0xRRGGBB)
  uint32_t accent;        // цвет темы, когда в настройках Color = Auto
  SelStyle sel;
  bool frame;             // рамка по краю экрана
  bool pixelFont;         // пиксельный шрифт без сглаживания
  bool centerTitle;       // название экрана по центру
  bool rule;              // линия под шапкой
  uint8_t launcher;       // вид главного экрана при Launcher = Auto
  bool desktop;           // сначала рабочий стол с персонажем, OK — меню
  uint8_t layout;         // раскладка меню: 0 — Astra, 1 — как во Flipper
};

// Пиксельный переход между экранами: новый кадр проявляется квадратиками
// (Pixel) или полосой слева направо (Wipe).
enum class Transition : uint8_t { None, Pixel, Wipe };

// Шрифт интерфейса (настройка Font): чем заменить kUiFont / kUiBoldFont.
// nullptr — оставить как есть; pixel — моноширинный 6x8 без сглаживания.
void setUiFonts(const lgfx::IFont* regular, const lgfx::IFont* bold, bool pixel);

// Включить тему; accent — итоговый цвет темы (с учётом настройки Color).
void setTheme(const Theme& t, Rgb accent);
const Theme& theme();

extern Rgb kBg;      // фон
extern Rgb kInk;     // обычный текст
extern Rgb kInkDim;  // второстепенный текст

// Цвет текста и значков на выбранной строке.
Rgb selInk(Rgb accent);

// Залить весь холст цветом фона.
void clearScreen(Surface s);

// Полоса подсветки строки: от y0 до y1 во всю ширину.
void highlightRow(Surface s, float w, float y0, float y1, Rgb accent);

// Выбранная строка — контуром или заливкой, как велит тема. Текст на ней
// рисуется цветом selInk().
void selectRow(Surface s, float x0, float y0, float x1, float y1, Rgb accent);

// Тонкая рамка по краю экрана — если тема её рисует.
void frame(Surface s, Rgb accent);

// Горизонтальная разделительная линия.
void divider(Surface s, float w, float y, Rgb col, float alpha = 0.3f);

// Шрифты и размеры интерфейса — одни на все экраны, чтобы они не разъезжались.
// В пиксельной теме вместо них автоматически рисуется моноширинный 6x8,
// увеличенный в целое число раз (см. textAA).
extern const lgfx::IFont* const kUiFont;
extern const lgfx::IFont* const kUiBoldFont;
// Крупно, как в Bruce: на экране 4 строки, их легко читать с руки.
constexpr float kUiZoom = 0.66f;       // строки списков
constexpr float kUiTitleZoom = 0.6f;   // заголовок и статус-бар
constexpr float kUiPad = 8.f;          // отступ от края экрана
constexpr float kUiRowH = 27.f;        // высота строки списка
constexpr float kHeaderH = 23.f;       // ниже шапки начинается содержимое
constexpr int   kUiRows = 4;           // целых строк списка на экране

// Шапка экрана: рамка по краю экрана, название слева цветом темы, справа
// мелкая пометка. Без разделительных линий.
void header(M5Canvas& g, Surface s, const char* title, const char* badge, Rgb accent);

// Подсказка по кнопкам внизу экрана.
void hint(M5Canvas& g, Surface s, const char* text);

enum class Align : uint8_t { Left, Center, Right };

// Размер строки на экране при данном шрифте и масштабе.
float textWidth(const char* text, const lgfx::IFont* font, float zoom);
float textHeight(const lgfx::IFont* font, float zoom);

// Текст со сглаживанием: глифы растеризуются крупно, а на экран попадает доля
// закрашенной площади каждой точки — края выходят гладкими, без ступенек.
// x — левый край, центр или правый край по align; y — середина строки.
void textAA(M5Canvas& dst, const char* text, float x, float y, const lgfx::IFont* font, float zoom,
            Rgb col, Align align = Align::Center, float alpha = 1.f);

// Масштаб, при котором строка впишется в maxW x maxH (не больше maxZoom).
float fitZoom(const char* text, const lgfx::IFont* font, float maxW, float maxH,
              float maxZoom = 1.f);

}  // namespace gfx
}  // namespace hyper
