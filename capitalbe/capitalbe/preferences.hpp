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

#include <libngui/gfx/color.hpp>
#include <libngui/locker.hpp>
#include <libngui/look/palette.hpp>
#include <libngui/message.hpp>

#include <filesystem>

namespace capitalbe_app {

// The program's preferences, guarded by prefs_lock(), and where they are
// kept. Function-local statics instead of globals (I.2): each is made on
// first use.
ngui::Locker& prefs_lock();
ngui::Message& preferences();
std::filesystem::path& settings_path();
// The color of negative amounts.
ngui::gfx::Color& negative_color();

Status save_preferences();
Status load_preferences();

// The directory for CapitalBe's settings and data (Haiku's
// B_USER_SETTINGS_DIRECTORY): XDG_CONFIG_HOME or ~/.config under Linux,
// %APPDATA% under Windows, ~/Library/Application Support under macOS.
std::filesystem::path user_settings_directory();

enum class CapitalBeMuted : std::uint8_t { text, background, alt_row };

float get_muted_tint(const ngui::gfx::Color& color, const CapitalBeMuted& type);

// Haiku's ui_color() and rgb_color::IsDark() for NewGUI's colors.
ngui::gfx::Color ui_color(ngui::look::ColorRole which);
bool is_dark(const ngui::gfx::Color& color);
// Haiku's ui_color(B_FAILURE_COLOR): the palette's failure color, which
// differs between the light and the dark palette.
ngui::gfx::Color failure_color();

}  // namespace capitalbe_app
