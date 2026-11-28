#pragma once
//
// Sound — динамик Astra OS: звук включения, щелчки кнопок и свои WAV-файлы.
//
// Встроенные звуки синтезируются на лету (синус или «8-бит» квадрат с
// затуханием), поэтому места во флеше не занимают. Свои звуки лежат в
// LittleFS: /boot.wav и /click.wav — их закидывают по Wi-Fi через
// System -> Sound upload (apps/UploadApp).
//
// Формат своих файлов: WAV PCM, 8 или 16 бит, моно или стерео, до ~200 КБ.
//
// Микрофон и динамик на StickS3 делят один аудиокодек, поэтому диктофон
// перед записью зовёт releaseSpeaker(), а после — restoreSpeaker().
//
// В эмуляторе на ПК звука нет: функции просто ничего не делают.
//
#include <stddef.h>
#include <stdint.h>

#include "Settings.h"

namespace hyper {
namespace sound {

constexpr const char* kBootFile = "/boot.wav";
constexpr const char* kClickFile = "/click.wav";

void begin();                 // динамик, громкость, файловая система
void applyVolume();           // громкость из настроек
void tick();                  // раз за кадр: освободить память отыгравших звуков

void boot();                  // звук включения по настройке
void playBoot(BootSound s);   // конкретный вариант (предпросмотр в настройках)
void click();                 // щелчок кнопки по настройке
void playClick(ClickSound s);

bool fsReady();               // LittleFS смонтирована
bool hasFile(const char* path);
size_t fileSize(const char* path);   // 0 — файла нет
bool removeFile(const char* path);
void forgetCustom();          // свой щелчок заменили — перечитать при следующем

void releaseSpeaker();        // отдать кодек микрофону
void restoreSpeaker();        // забрать обратно

}  // namespace sound
}  // namespace hyper
