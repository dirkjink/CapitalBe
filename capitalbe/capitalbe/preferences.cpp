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

#include <capitalbe/port_support.hpp>

#include <libngui/Locker.hpp>
#include <libngui/Message.hpp>
#include <libngui/Palette.hpp>
#include <libngui/gfx/Color.hpp>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <span>
#include <vector>

using namespace ngui;

namespace capitalbe_app {

BLocker& prefs_lock() {
  static BLocker lock;
  return lock;
}

BMessage& preferences() {
  static BMessage message;
  return message;
}

std::filesystem::path& settings_path() {
  static std::filesystem::path path;
  return path;
}

gfx::Color& negative_color() {
  static gfx::Color color;
  return color;
}

std::filesystem::path user_settings_directory() {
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
    return {config};
  }
  if (const char* home = std::getenv("HOME");
      home != nullptr && *home != '\0') {
    return std::filesystem::path(home) / ".config";
  }
#endif
  return std::filesystem::current_path();
}

Status save_preferences() {
  prefs_lock().Lock();
  const std::filesystem::path path = settings_path() / "CapitalBeSettings";

  auto flat = preferences().Flatten();
  if (!flat.has_value()) {
    prefs_lock().Unlock();
    return Status::error;
  }

  std::ofstream file(path, std::ios::binary | std::ios::trunc);
  if (!file) {
    prefs_lock().Unlock();
    return Status::error;
  }
  // std::ostream writes bytes as char.
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  file.write(reinterpret_cast<const char*>(flat->data()),
             static_cast<std::streamsize>(flat->size()));
  const Status status = file ? Status::ok : Status::error;
  prefs_lock().Unlock();
  return status;
}

Status load_preferences() {
  prefs_lock().Lock();
  const std::filesystem::path path = settings_path() / "CapitalBeSettings";

  std::ifstream file(path, std::ios::binary);
  if (!file) {
    prefs_lock().Unlock();
    return Status::error;
  }
  const std::vector<char> bytes((std::istreambuf_iterator<char>(file)),
                                std::istreambuf_iterator<char>());

  BMessage msg;
  Status status = Status::error;
  if (msg.Unflatten(std::as_bytes(std::span(bytes.data(), bytes.size())))
          .has_value()) {
    preferences() = msg;
    status = Status::ok;
  }
  prefs_lock().Unlock();
  return status;
}

float get_muted_tint(const gfx::Color& color, const CapitalBeMuted& type) {
  switch (type) {
    case CapitalBeMuted::text: {
      return is_dark(color) ? kDarken2Tint : kLighten1Tint;
    }
    case CapitalBeMuted::background: {
      return is_dark(color) ? kLighten2Tint : kDarken1Tint;
    }
    case CapitalBeMuted::alt_row: {
      return is_dark(color) ? 0.94F : 1.05F;
    }
    default:
      return kNoTint;
  }
}

gfx::Color ui_color(BColorWhich which) { return Palette::Current().Get(which); }

bool is_dark(const gfx::Color& color) {
  // Haiku's rgb_color::Brightness() on 8-bit components
  const float brightness =
      (color.r * 255.0F * 41 + color.g * 255.0F * 187 + color.b * 255.0F * 28) /
      256.0F;
  return brightness <= 127.0F;
}

gfx::Color failure_color() {
  // Haiku's default B_FAILURE_COLOR, light and dark alike
  return gfx::Color::FromRgba8(255, 65, 54);
}

}  // namespace capitalbe_app
