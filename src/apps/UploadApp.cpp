#include "UploadApp.h"

#include <stdio.h>
#include <string.h>

#include "../core/Settings.h"
#include "../core/Sound.h"

#if defined(ARDUINO)
#include <LittleFS.h>
#include <WebServer.h>
#include <WiFi.h>
#endif

namespace hyper {
namespace {

using gfx::kInk;
using gfx::kInkDim;

const lgfx::IFont* const kFont = gfx::kUiFont;
const lgfx::IFont* const kBoldFont = gfx::kUiBoldFont;

char status_[40] = "waiting for upload";

#if defined(ARDUINO)

constexpr size_t kMaxUpload = 300 * 1024;

WebServer* server_ = nullptr;
File upload_;
size_t uploaded_ = 0;
bool tooBig_ = false;

const char* slotPath(const String& slot) {
  return slot == "click" ? sound::kClickFile : sound::kBootFile;
}

String page() {
  String h;
  h.reserve(2200);
  h += F("<!doctype html><html><head><meta charset=utf-8>"
         "<meta name=viewport content='width=device-width,initial-scale=1'>"
         "<title>Astra OS sounds</title><style>"
         "body{font-family:sans-serif;background:#111;color:#eee;max-width:520px;margin:auto;"
         "padding:16px}h1{font-size:22px}.c{background:#1c1c1c;border-radius:10px;padding:14px;"
         "margin:12px 0}button{padding:8px 14px;border-radius:8px;border:0;background:#3f7;"
         "font-weight:bold}a{color:#f66}small{color:#999}</style></head><body>"
         "<h1>Astra OS &mdash; custom sounds</h1>"
         "<p><small>WAV PCM, 8 or 16 bit, mono or stereo, up to 300 KB. Short clips work "
         "best: a click should be well under a second.</small></p>");
  const char* names[] = {"boot", "click"};
  const char* titles[] = {"Boot sound", "Key click"};
  for (int i = 0; i < 2; ++i) {
    const size_t n = sound::fileSize(slotPath(names[i]));
    h += F("<div class=c><b>");
    h += titles[i];
    h += F("</b><br><small>");
    if (n) {
      h += String(n / 1024) + F(" KB loaded &middot; <a href='/delete?slot=");
      h += names[i];
      h += F("'>delete</a>");
    } else {
      h += F("empty");
    }
    h += F("</small><form method=POST enctype=multipart/form-data action='/upload?slot=");
    h += names[i];
    h += F("'><p><input type=file name=f accept='.wav,audio/wav'></p>"
           "<button>Upload</button></form></div>");
  }
  h += F("<p><small>Then on the stick: Settings &rarr; Boot sound / Key clicks &rarr; "
         "Custom.</small></p></body></html>");
  return h;
}

void redirectHome() {
  server_->sendHeader("Location", "/");
  server_->send(303, "text/plain", "");
}

void handleUploadChunk() {
  HTTPUpload& up = server_->upload();
  const char* path = slotPath(server_->arg("slot"));
  if (up.status == UPLOAD_FILE_START) {
    uploaded_ = 0;
    tooBig_ = false;
    if (strcmp(path, sound::kClickFile) == 0) sound::forgetCustom();
    upload_ = LittleFS.open(path, "w");
  } else if (up.status == UPLOAD_FILE_WRITE) {
    uploaded_ += up.currentSize;
    if (uploaded_ > kMaxUpload) tooBig_ = true;
    if (upload_ && !tooBig_) upload_.write(up.buf, up.currentSize);
  } else if (up.status == UPLOAD_FILE_END || up.status == UPLOAD_FILE_ABORTED) {
    if (upload_) upload_.close();
    if (tooBig_ || up.status == UPLOAD_FILE_ABORTED) {
      LittleFS.remove(path);
      snprintf(status_, sizeof(status_), "%s: too big", path + 1);
    } else {
      snprintf(status_, sizeof(status_), "got %s %u KB", path + 1, unsigned(uploaded_ / 1024));
    }
  }
}

#endif

}  // namespace

void UploadApp::onEnter() {
  dirty_ = true;
  snprintf(status_, sizeof(status_), "waiting for upload");
#if defined(ARDUINO)
  if (!sound::fsReady()) {
    snprintf(status_, sizeof(status_), "storage error");
    return;
  }
  WiFi.mode(WIFI_AP);
  up_ = WiFi.softAP(kSsid, kPass);
  server_ = new WebServer(80);
  server_->on("/", HTTP_GET, [] { server_->send(200, "text/html", page()); });
  server_->on("/upload", HTTP_POST, [] { redirectHome(); }, handleUploadChunk);
  server_->on("/delete", HTTP_GET, [] {
    const char* path = slotPath(server_->arg("slot"));
    sound::removeFile(path);
    snprintf(status_, sizeof(status_), "deleted %s", path + 1);
    redirectHome();
  });
  server_->onNotFound([] { redirectHome(); });
  server_->begin();
#else
  up_ = true;
  snprintf(status_, sizeof(status_), "emulator: no Wi-Fi");
#endif
}

void UploadApp::onBack() {
#if defined(ARDUINO)
  if (server_) {
    server_->stop();
    delete server_;
    server_ = nullptr;
  }
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
#endif
  up_ = false;
  requestExit();
}

bool UploadApp::render(M5Canvas& g) {
#if defined(ARDUINO)
  if (server_) server_->handleClient();
#endif
  const uint32_t now = lgfx::millis();
  if (!dirty_ && now - lastDraw_ < 500) return false;  // счётчик гостей и статус
  dirty_ = false;
  lastDraw_ = now;

  gfx::Surface s = gfx::surfaceOf(g);
  if (!s) return false;
  gfx::clearScreen(s);
  const gfx::Rgb accent = settings.accent();

  char badge[16] = "";
#if defined(ARDUINO)
  snprintf(badge, sizeof(badge), "%d online", int(WiFi.softAPgetStationNum()));
#endif
  gfx::header(g, s, "Sound upload", badge, accent);

  constexpr float x = 12.f, z = 0.54f;
  char line[40];
  snprintf(line, sizeof(line), "Wi-Fi: %s", kSsid);
  gfx::textAA(g, line, x, 36.f, kFont, z, kInk, gfx::Align::Left);
  snprintf(line, sizeof(line), "Pass:  %s", kPass);
  gfx::textAA(g, line, x, 56.f, kFont, z, kInk, gfx::Align::Left);
  gfx::textAA(g, "Open:  192.168.4.1", x, 76.f, kFont, z, kInk, gfx::Align::Left);
  gfx::textAA(g, "then upload WAV files", x, 97.f, kFont, 0.48f, kInkDim, gfx::Align::Left);
  gfx::textAA(g, up_ ? status_ : "Wi-Fi failed", s.w * 0.5f, 121.f, kBoldFont, 0.5f, accent);
  return true;
}

}  // namespace hyper
