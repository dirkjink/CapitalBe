/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  dospuntos (Johan Wagenheim)
 *  humdinger (Joachim Seemer)
 */
#pragma once

#include <capitalbe/port_support.hpp>

#include <ngui/Locker.h>
#include <ngui/Message.h>
#include <ngui/Palette.h>
#include <ngui/gfx/Color.h>

#include <filesystem>

namespace capitalbe_app {

extern ngui::BLocker prefs_lock;
extern ngui::BMessage preferences;
extern std::filesystem::path settings_path;
extern ngui::gfx::Color negative_color;

Status save_preferences();
Status load_preferences();

// The directory for CapitalBe's settings and data (Haiku's
// B_USER_SETTINGS_DIRECTORY): XDG_CONFIG_HOME or ~/.config under Linux,
// %APPDATA% under Windows, ~/Library/Application Support under macOS.
std::filesystem::path user_settings_directory();

typedef enum { cb_muted_text = 0, cb_muted_bg, cb_alt_row } CapitalBeMuted;

float get_muted_tint(const ngui::gfx::Color& color, const CapitalBeMuted& type);

// Haiku's ui_color() and rgb_color::IsDark() for NewGUI's colors.
ngui::gfx::Color ui_color(ngui::BColorWhich which);
bool is_dark(const ngui::gfx::Color& color);
// Haiku's B_FAILURE_COLOR, which NewGUI's palette lacks.
ngui::gfx::Color failure_color();

}  // namespace capitalbe_app
