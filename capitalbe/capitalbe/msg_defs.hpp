/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <libngui/message.hpp>

#include <cstdint>

namespace capitalbe_app {

inline constexpr std::uint32_t m_previous_field = ngui::four_char_code("mpvf");
inline constexpr std::uint32_t m_next_field = ngui::four_char_code("mnxf");

// Asks the application to quit without asking again (App, Locale).
inline constexpr std::uint32_t m_quit_now = ngui::four_char_code("qnow");

}  // namespace capitalbe_app
