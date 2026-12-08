/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *	darkwyrm (Jon Yoder)
 *	dospuntos (Johan Wagenheim)
 *	humdinger (Joachim Seemer)
 */
#ifndef PREFERENCES_H_
#define PREFERENCES_H_

#include <capitalbe/PortSupport.hpp>

#include <ngui/Locker.h>
#include <ngui/Message.h>
#include <ngui/Palette.h>
#include <ngui/gfx/Color.h>

#include <filesystem>

extern ngui::BLocker prefsLock;
extern ngui::BMessage gPreferences;
extern std::filesystem::path gSettingsPath;
extern ngui::gfx::Color gNegativeColor;

status_t SavePreferences();
status_t LoadPreferences();

// The directory for CapitalBe's settings and data (Haiku's
// B_USER_SETTINGS_DIRECTORY): XDG_CONFIG_HOME or ~/.config under Linux,
// %APPDATA% under Windows, ~/Library/Application Support under macOS.
std::filesystem::path UserSettingsDirectory();

// clang-format off
typedef enum {
	CB_MUTED_TEXT = 0,
	CB_MUTED_BG,
	CB_ALT_ROW
} CapitalBeMuted;
// clang-format on

float GetMutedTint(const ngui::gfx::Color& color, const CapitalBeMuted& type);

// Haiku's ui_color() and rgb_color::IsDark() for NewGUI's colors.
ngui::gfx::Color ui_color(ngui::BColorWhich which);
bool IsDark(const ngui::gfx::Color& color);
// Haiku's B_FAILURE_COLOR, which NewGUI's palette lacks.
ngui::gfx::Color FailureColor();

#endif	// PREFERENCES_H_
