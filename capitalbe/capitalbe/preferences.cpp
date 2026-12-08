/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  dospuntos (Johan Wagenheim)
 *  humdinger (Joachim Seemer)
 */
#include <capitalbe/preferences.hpp>

#include <cstdlib>
#include <fstream>
#include <iterator>
#include <vector>

using namespace ngui;

BLocker prefsLock;
BMessage gPreferences;
std::filesystem::path gSettingsPath;
gfx::Color gNegativeColor;

std::filesystem::path UserSettingsDirectory() {
#if defined(_WIN32)
  if (const char* appData = std::getenv("APPDATA");
      appData != nullptr && *appData != '\0') {
    return std::filesystem::path(appData);
  }
#elif defined(__APPLE__)
  if (const char* home = std::getenv("HOME");
      home != nullptr && *home != '\0') {
    return std::filesystem::path(home) / "Library" / "Application Support";
  }
#else
  if (const char* config = std::getenv("XDG_CONFIG_HOME");
      config != nullptr && *config != '\0') {
    return std::filesystem::path(config);
  }
  if (const char* home = std::getenv("HOME");
      home != nullptr && *home != '\0') {
    return std::filesystem::path(home) / ".config";
  }
#endif
  return std::filesystem::current_path();
}

status_t SavePreferences() {
  prefsLock.Lock();
  const std::filesystem::path path = gSettingsPath / "CapitalBeSettings";

  auto flat = gPreferences.Flatten();
  if (!flat.has_value()) {
    prefsLock.Unlock();
    return B_ERROR;
  }

  std::ofstream file(path, std::ios::binary | std::ios::trunc);
  if (!file) {
    prefsLock.Unlock();
    return B_ERROR;
  }
  file.write(reinterpret_cast<const char*>(flat->data()),
             static_cast<std::streamsize>(flat->size()));
  const status_t status = file ? B_OK : B_ERROR;
  prefsLock.Unlock();
  return status;
}

status_t LoadPreferences() {
  prefsLock.Lock();
  const std::filesystem::path path = gSettingsPath / "CapitalBeSettings";

  std::ifstream file(path, std::ios::binary);
  if (!file) {
    prefsLock.Unlock();
    return B_ERROR;
  }
  const std::vector<char> bytes((std::istreambuf_iterator<char>(file)),
                                std::istreambuf_iterator<char>());

  BMessage msg;
  status_t status = B_ERROR;
  if (msg.Unflatten(std::as_bytes(std::span(bytes.data(), bytes.size())))
          .has_value()) {
    gPreferences = msg;
    status = B_OK;
  }
  prefsLock.Unlock();
  return status;
}

float GetMutedTint(const gfx::Color& color, const CapitalBeMuted& type) {
  switch (type) {
    case CB_MUTED_TEXT: {
      return IsDark(color) ? kDarken2Tint : kLighten1Tint;
    }
    case CB_MUTED_BG: {
      return IsDark(color) ? kLighten2Tint : kDarken1Tint;
    }
    case CB_ALT_ROW: {
      return IsDark(color) ? 0.94f : 1.05f;
    }
    default:
      return kNoTint;
  }
}

gfx::Color ui_color(BColorWhich which) { return Palette::Current().Get(which); }

bool IsDark(const gfx::Color& color) {
  // Haiku's rgb_color::Brightness() on 8-bit components
  const float brightness =
      (color.r * 255.0f * 41 + color.g * 255.0f * 187 + color.b * 255.0f * 28) /
      256.0f;
  return brightness <= 127.0f;
}

gfx::Color FailureColor() {
  // Haiku's default B_FAILURE_COLOR, light and dark alike
  return gfx::Color::FromRgba8(255, 65, 54);
}
