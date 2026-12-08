/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * The few Haiku support definitions the NewGUI port of CapitalBe keeps, so the
 * ported code stays close to the original, and string helpers that stand in for
 * BString's methods on std::string.
 */
#ifndef PORTSUPPORT_H
#define PORTSUPPORT_H

#include <ngui/SupportDefs.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>

using ngui::int16;
using ngui::int32;
using ngui::int64;
using ngui::int8;
using ngui::uint16;
using ngui::uint32;
using ngui::uint64;
using ngui::uint8;

// Haiku's status codes, as far as CapitalBe uses them.
using status_t = int32;
using bigtime_t = int64;

constexpr status_t B_OK = 0;
constexpr status_t B_ERROR = -1;
constexpr status_t B_BAD_VALUE = -2;
constexpr status_t B_NO_INIT = -3;
constexpr status_t B_NAME_IN_USE = -4;

// Haiku's UTF-8 ellipsis for menu labels (NewGUI has no B_UTF8_ELLIPSIS).
#define B_UTF8_ELLIPSIS "\xE2\x80\xA6"

// Microseconds since the epoch (Haiku's real_time_clock_usecs()).
bigtime_t real_time_clock_usecs();

// Opens \a url (http:, https:, file:) or a file with the system's preferred
// application (Haiku's BUrl::OpenWithPreferredApplication(), BRoster::Launch()
// for documents): xdg-open, open or ShellExecute. B_ERROR if it cannot start.
status_t OpenUrl(const std::string& url);

// BString's methods that CapitalBe uses, for std::string.
void ReplaceAll(std::string& string, std::string_view from, std::string_view to);
void RemoveAll(std::string& string, std::string_view what);
void RemoveFirst(std::string& string, std::string_view what);
std::string ToLower(std::string_view string);
std::string ToUpper(std::string_view string);
// strcasecmp() for std::string_view: < 0, 0, > 0
int ICompare(std::string_view a, std::string_view b);
// strncasecmp(a, b, b.size()) == 0
bool IStartsWith(std::string_view string, std::string_view prefix);
std::string Trim(std::string_view string);
// The number of UTF-8 characters (BString::CountChars()).
int32 CountChars(std::string_view string);
// sprintf into a std::string (BString::SetToFormat()).
std::string Format(const char* format, ...)
#if defined(__GNUC__)
	__attribute__((format(printf, 1, 2)))
#endif
	;

#endif	// PORTSUPPORT_H
