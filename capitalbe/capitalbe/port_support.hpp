/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * The few Haiku support definitions the NewGUI port of CapitalBe keeps, so the
 * ported code stays close to the original, and string helpers that stand in for
 * BString's methods on std::string.
 */
#pragma once

#include <libngui/SupportDefs.hpp>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>

namespace capitalbe_app {

using ngui::int16;
using ngui::int32;
using ngui::int64;
using ngui::int8;
using ngui::uint16;
using ngui::uint32;
using ngui::uint64;
using ngui::uint8;

// The result of an operation that can fail (Haiku's status_t codes, as far
// as CapitalBe uses them).
enum class Status : std::int8_t { ok, error, bad_value, no_init, name_in_use };

// Microseconds since the epoch (Haiku's real_time_clock_usecs()).
std::int64_t real_time_clock_usecs();

// Opens \a url (http:, https:, file:) or a file with the system's preferred
// application (Haiku's BUrl::OpenWithPreferredApplication(), BRoster::Launch()
// for documents): xdg-open, open or ShellExecute. Status::error if it cannot
// start.
Status open_url(const std::string& url);

// BString's methods that CapitalBe uses, for std::string.
void replace_all(std::string& string, std::string_view from,
                 std::string_view to);
void remove_all(std::string& string, std::string_view what);
void remove_first(std::string& string, std::string_view what);
std::string to_lower(std::string_view string);
std::string to_upper(std::string_view string);
// strcasecmp() for std::string_view: < 0, 0, > 0
int i_compare(std::string_view a, std::string_view b);
// strncasecmp(a, b, b.size()) == 0
bool i_starts_with(std::string_view string, std::string_view prefix);
std::string trim(std::string_view string);
// The number of UTF-8 characters (BString::CountChars()).
int32 count_chars(std::string_view string);
// The string with its first placeholder replaced by value
// (BString::ReplaceFirst()); for translated texts, whose catalog keys keep
// printf's placeholders ("%s", "%d").
[[nodiscard]] std::string replace_first(std::string string,
                                        std::string_view placeholder,
                                        std::string_view value);

}  // namespace capitalbe_app
