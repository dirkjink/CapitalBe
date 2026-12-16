/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <libngui/Message.hpp>

#include <cstdint>

namespace capitalbe_app {

inline constexpr std::uint32_t m_previous_field = ngui::FourCharCode("mpvf");
inline constexpr std::uint32_t m_next_field = ngui::FourCharCode("mnxf");

// Asks the application to quit without asking again (App, Locale).
inline constexpr std::uint32_t m_quit_now = ngui::FourCharCode("qnow");

}  // namespace capitalbe_app
