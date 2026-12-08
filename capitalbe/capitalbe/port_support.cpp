/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 */
#include <capitalbe/port_support.hpp>

#include <chrono>
#include <cstdlib>
#if defined(_WIN32)
// windows.h first: shellapi.h needs its types
#include <windows.h>

#include <shellapi.h>
#else
#include <spawn.h>
#include <sys/wait.h>
extern char** environ;
#endif
#include <cstdarg>
#include <vector>

bigtime_t real_time_clock_usecs() {
  return std::chrono::duration_cast<std::chrono::microseconds>(
             std::chrono::system_clock::now().time_since_epoch())
      .count();
}

status_t OpenUrl(const std::string& url) {
#if defined(_WIN32)
  const auto result = reinterpret_cast<INT_PTR>(ShellExecuteA(
      nullptr, "open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
  return result > 32 ? B_OK : B_ERROR;
#else
#if defined(__APPLE__)
  const char* opener = "open";
#else
  const char* opener = "xdg-open";
#endif
  // posix_spawnp() without a shell: the URL is one argument, never parsed
  std::string program(opener);
  std::string argument(url);
  char* argv[] = {program.data(), argument.data(), nullptr};
  pid_t pid = 0;
  if (posix_spawnp(&pid, opener, nullptr, nullptr, argv, environ) != 0) {
    return B_ERROR;
  }
  // xdg-open returns quickly; reap it so no zombie is left
  int status = 0;
  (void)waitpid(pid, &status, 0);
  return B_OK;
#endif
}

void ReplaceAll(std::string& string, std::string_view from,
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

void RemoveAll(std::string& string, std::string_view what) {
  ReplaceAll(string, what, std::string_view());
}

void RemoveFirst(std::string& string, std::string_view what) {
  if (what.empty()) {
    return;
  }
  if (const auto position = string.find(what); position != std::string::npos) {
    string.erase(position, what.size());
  }
}

std::string ToLower(std::string_view string) {
  std::string result(string);
  std::transform(
      result.begin(), result.end(), result.begin(),
      [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return result;
}

std::string ToUpper(std::string_view string) {
  std::string result(string);
  std::transform(
      result.begin(), result.end(), result.begin(),
      [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
  return result;
}

int ICompare(std::string_view a, std::string_view b) {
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

bool IStartsWith(std::string_view string, std::string_view prefix) {
  return string.size() >= prefix.size() &&
         ICompare(string.substr(0, prefix.size()), prefix) == 0;
}

std::string Trim(std::string_view string) {
  const auto isSpace = [](char c) {
    return std::isspace(static_cast<unsigned char>(c)) != 0;
  };
  while (!string.empty() && isSpace(string.front())) {
    string.remove_prefix(1);
  }
  while (!string.empty() && isSpace(string.back())) {
    string.remove_suffix(1);
  }
  return std::string(string);
}

int32 CountChars(std::string_view string) {
  int32 count = 0;
  for (const char c : string) {
    if ((static_cast<unsigned char>(c) & 0xc0) != 0x80) {
      count++;
    }
  }
  return count;
}

std::string Format(const char* format, ...) {
  va_list args;
  va_start(args, format);
  va_list copy;
  va_copy(copy, args);
  const int length = std::vsnprintf(nullptr, 0, format, copy);
  va_end(copy);
  std::string result;
  if (length > 0) {
    std::vector<char> buffer(static_cast<std::size_t>(length) + 1);
    std::vsnprintf(buffer.data(), buffer.size(), format, args);
    result.assign(buffer.data(), static_cast<std::size_t>(length));
  }
  va_end(args);
  return result;
}
