/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 */
#include <capitalbe/port_support.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <tuple>

#if defined(_WIN32)
// windows.h first: shellapi.h needs its types
#include <windows.h>

#include <shellapi.h>
#else
#include <spawn.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace capitalbe_app {

std::int64_t real_time_clock_usecs() {
  return std::chrono::duration_cast<std::chrono::microseconds>(
             std::chrono::system_clock::now().time_since_epoch())
      .count();
}

Status open_url(const std::string& url) {
#if defined(_WIN32)
  // ShellExecute() returns an error code in its HINSTANCE (Win32).
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  const auto result = reinterpret_cast<INT_PTR>(ShellExecuteA(
      nullptr, "open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
  return result > 32 ? Status::ok : Status::error;
#else
#if defined(__APPLE__)
  const char* opener = "open";
#else
  const char* opener = "xdg-open";
#endif
  // posix_spawnp() without a shell: the URL is one argument, never parsed
  std::string program(opener);
  std::string argument(url);
  std::array<char*, 3> argv{program.data(), argument.data(), nullptr};
  pid_t pid = 0;
  if (posix_spawnp(&pid, opener, nullptr, nullptr, argv.data(), environ) != 0) {
    return Status::error;
  }
  // xdg-open returns quickly; reap it so no zombie is left
  int status = 0;
  std::ignore = waitpid(pid, &status, 0);
  return Status::ok;
#endif
}

void replace_all(std::string& string, std::string_view from,
                 std::string_view to) {
  if (from.empty()) {
    return;
  }
  std::string::size_type position = 0;
  while ((position = string.find(from, position)) != std::string::npos) {
    string.replace(position, from.size(), to);
    position += to.size();
  }
}

void remove_all(std::string& string, std::string_view what) {
  replace_all(string, what, std::string_view());
}

void remove_first(std::string& string, std::string_view what) {
  if (what.empty()) {
    return;
  }
  if (const auto position = string.find(what); position != std::string::npos) {
    string.erase(position, what.size());
  }
}

std::string to_lower(std::string_view string) {
  std::string result(string);
  std::ranges::transform(result, result.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  return result;
}

std::string to_upper(std::string_view string) {
  std::string result(string);
  std::ranges::transform(result, result.begin(), [](unsigned char c) {
    return static_cast<char>(std::toupper(c));
  });
  return result;
}

int i_compare(std::string_view a, std::string_view b) {
  const std::size_t length = std::min(a.size(), b.size());
  for (std::size_t i = 0; i < length; i++) {
    const int ca = std::tolower(static_cast<unsigned char>(a[i]));
    const int cb = std::tolower(static_cast<unsigned char>(b[i]));
    if (ca != cb) {
      return ca - cb;
    }
  }
  if (a.size() == b.size()) {
    return 0;
  }
  return a.size() < b.size() ? -1 : 1;
}

bool i_starts_with(std::string_view string, std::string_view prefix) {
  return string.size() >= prefix.size() &&
         i_compare(string.substr(0, prefix.size()), prefix) == 0;
}

std::string trim(std::string_view string) {
  const auto is_space = [](char c) {
    return std::isspace(static_cast<unsigned char>(c)) != 0;
  };
  while (!string.empty() && is_space(string.front())) {
    string.remove_prefix(1);
  }
  while (!string.empty() && is_space(string.back())) {
    string.remove_suffix(1);
  }
  return std::string(string);
}

std::int32_t count_chars(std::string_view string) {
  std::int32_t count = 0;
  for (const char c : string) {
    if ((static_cast<unsigned char>(c) & 0xc0) != 0x80) {
      count++;
    }
  }
  return count;
}

std::string replace_first(std::string string, std::string_view placeholder,
                          std::string_view value) {
  const std::size_t at = string.find(placeholder);
  if (at != std::string::npos) {
    string.replace(at, placeholder.size(), value);
  }
  return string;
}

}  // namespace capitalbe_app
