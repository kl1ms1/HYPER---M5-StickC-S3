# Astra — прошивка для M5StickC S3

ESP32-S3 · ST7789 135×240 · Arduino + M5Unified (M5GFX / LovyanGFX)

## Boot-анимация

`src/ui/BootAnimation.*` — анимация включения (~3.8 с):

1. В центре вспыхивает искорка, из неё по дуге вылетают буквы **Astra** —
   с вращением, зумом и «пружинящим» перелётом (easeOutBack).
2. По слову пробегает диагональный блик.
3. Вокруг всплывают закруглённые четырёхконечные искорки ✦ (две волны),
   две «главные» у правого верхнего угла остаются и мягко «дышат».
4. Плавное затухание в чёрный. Любая кнопка — пропустить.

Кадр целиком рисуется в off-screen canvas и отправляется одной передачей —
без мерцания. Тайминги привязаны ко времени, а не к FPS.

Что подкрутить (вверху `BootAnimation.cpp`):

| Что | Где |
|---|---|
| Слово, шрифт, масштаб | `kWord`, `kFont`, `kWordZoom` |
| Тайминги фаз | `kIntroDur`, `kLetter*`, `kShine*`, `kFade*` |
| Искорки: позиция, размер, цвет, задержка | массив `kSparkles` |
| Градиент букв | `stops` в `prepareLetters()` |
| Фон / туманность | `buildBackground()` |

```cpp
#include "ui/BootAnimation.h"
astra::BootAnimation::play(M5.Display);  // блокирующий вызов
```

## Сборка

```
pip install platformio
pio run                 # собрать
pio run -t upload       # прошить по USB
pio device monitor      # лог по serial
```
