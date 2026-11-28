#pragma once
//
// UploadApp — закинуть свои звуки по Wi-Fi.
//
// Стик поднимает свою точку доступа «Astra-OS» (пароль astra1234) и
// веб-страницу на http://192.168.4.1. На экране по шагам написано, куда
// подключиться и что открыть. На странице два слота — звук включения и
// щелчок кнопки: выбрать WAV, загрузить, при желании удалить. Файлы ложатся в
// LittleFS как /boot.wav и /click.wav; включаются в Settings -> Boot sound /
// Key clicks -> Custom.
//
// Точка доступа живёт, пока открыт этот экран.
//
#include "../ui/AppScreen.h"

namespace hyper {

class UploadApp : public AppScreen {
 public:
  void onEnter() override;
  void onReveal() override { dirty_ = true; }
  void onBack() override;
  void onPrev() override { onBack(); }
  bool render(M5Canvas& g) override;

  static constexpr const char* kSsid = "Astra-OS";
  static constexpr const char* kPass = "astra1234";

 private:
  uint32_t lastDraw_ = 0;
  bool     dirty_ = true;
  bool     up_ = false;
};

}  // namespace hyper
