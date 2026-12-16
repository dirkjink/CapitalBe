/*
 * Copyright 2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  humdinger (Joachim Seemer)
 */
#include <capitalbe/help.hpp>
#include <capitalbe/icon_menu_item.hpp>
#include <capitalbe/port_support.hpp>

#include <libngui/gfx/bitmap.hpp>
#include <libngui/gfx/icon_utils.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/gfx/size.hpp>
#include <libngui/layout/layout_utils.hpp>
#include <libngui/locale/locale_roster.hpp>
#include <libngui/message.hpp>
#include <libngui/widgets/button.hpp>

#include <cstdint>
#include <filesystem>
#include <format>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>

#if defined(_WIN32)
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

using namespace ngui;

namespace capitalbe_app {

namespace {

// NewGUI port: the help icon of CapitalBe's resources ("help-icon", HVIF),
// redrawn as SVG: a blue ball with a white question mark.
constexpr std::string_view help_icon =
    R"svg(<svg xmlns="http://www.w3.org/2000/svg"
    width="16" height="16" viewBox="0 0 16 16">
<defs>
<radialGradient id="ball" cx="0.38" cy="0.3" r="0.75">
<stop offset="0" stop-color="#8ec2ff"/>
<stop offset="0.55" stop-color="#2f79e8"/>
<stop offset="1" stop-color="#1546a8"/>
</radialGradient>
</defs>
<circle cx="8" cy="8" r="7.3" fill="url(#ball)" stroke="#0e3278"
    stroke-width="0.8"/>
<path d="M5.7 6.2a2.3 2.3 0 1 1 3.4 2.05c-0.75 0.42-1.1 0.85-1.1 1.75"
    fill="none" stroke="#fff" stroke-width="1.7" stroke-linecap="round"/>
<circle cx="8" cy="12.3" r="1.05" fill="#fff"/>
</svg>
)svg";

// NewGUI port: the directory of the running executable (NewGUI tells it only
// through an Application, AppInfo::executable); empty if unknown.
std::filesystem::path executable_directory() {
  std::error_code error;
#if defined(_WIN32)
  std::vector<wchar_t> buffer(MAX_PATH);
  for (;;) {
    DWORD length = GetModuleFileNameW(NULL, buffer.data(),
                                      static_cast<DWORD>(buffer.size()));
    if (length == 0) {
      return {};
    }
    if (length < buffer.size()) {
      return std::filesystem::path(std::wstring(buffer.data(), length))
          .parent_path();
    }
    buffer.resize(buffer.size() * 2);
  }
#elif defined(__APPLE__)
  uint32_t size = 0;
  std::ignore = _NSGetExecutablePath(nullptr, &size);
  std::vector<char> buffer(size + 1);
  if (_NSGetExecutablePath(buffer.data(), &size) != 0) {
    return {};
  }
  return std::filesystem::canonical(buffer.data(), error).parent_path();
#else
  std::filesystem::path const path =
      std::filesystem::read_symlink("/proc/self/exe", error);
  if (error) {
    return {};
  }
  return path.parent_path();
#endif
}

// A file: URL of \a path, which is made absolute; bytes other than letters,
// digits and "-._~/:" are percent-encoded.
std::string file_url(const std::filesystem::path& path) {
  std::error_code error;
  std::filesystem::path absolute = std::filesystem::absolute(path, error);
  if (error) {
    absolute = path;
  }
  const std::u8string generic = absolute.generic_u8string();

  std::string url = "file://";
  if (generic.empty() || generic[0] != u8'/') {
    url += '/';
  }
  for (const char8_t c : generic) {
    const auto byte = static_cast<unsigned char>(c);
    if ((byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') ||
        (byte >= '0' && byte <= '9') || byte == '-' || byte == '.' ||
        byte == '_' || byte == '~' || byte == '/' || byte == ':') {
      url += static_cast<char>(byte);
    } else {
      url += std::format("%{:02X}", byte);
    }
  }
  return url;
}

}  // namespace

namespace {

bool get_local_help_file(std::filesystem::path& ref, const char* helpfilename,
                         const std::string& language = "en") {
  // NewGUI port: Haiku looked in its documentation directory
  // (B_FIND_PATH_DOCUMENTATION_DIRECTORY, "packages/capitalbe/"); here the
  // documentation lies beside the executable.
  std::error_code error;
  const std::filesystem::path exe_directory = executable_directory();
  if (!exe_directory.empty()) {
    const std::filesystem::path path =
        exe_directory / "documentation" / language / helpfilename;
    if (std::filesystem::exists(path, error)) {
      ref = path;
      return true;
    }
  }

  // nothing beside the executable, try a local file
  const std::filesystem::path help_file =
      std::filesystem::path("documentation") / language / helpfilename;
  ref = help_file;

  return std::filesystem::exists(help_file, error);
}

std::filesystem::path get_help_file(const char* helpfilename) {
  std::filesystem::path ref;
  // NewGUI's preferred languages follow each "de_DE" with "de" already
  for (const std::string& language :
       locale::LocaleRoster::get_default()->preferred_languages()) {
    // in case of the current locale is a subset like "es_419", remove the
    // "_419"
    if (get_local_help_file(ref, helpfilename, language) ||
        get_local_help_file(ref, helpfilename,
                            language.substr(0, language.find('_')))) {
      return ref;
    }
  }
  get_local_help_file(ref, helpfilename);

  return ref;
}

}  // namespace

void open_documentation(const char* helpfilename,
                        const char* anchor = nullptr) {
  const std::filesystem::path path = get_help_file(helpfilename);
  std::string url = file_url(path);
  if (anchor != nullptr) {
    url += anchor;
  }

  std::ignore = open_url(url);
}

std::unique_ptr<gfx::Bitmap> get_help_icon() {
  const float size = compose_icon_size(mini_icon_size);
  auto icon = std::make_unique<gfx::Bitmap>(gfx::Rect{0, 0, size, size},
                                            gfx::ColorSpace::rgba32);
  const std::span<const std::uint8_t> data(
      // The icon's bytes, embedded as a string.
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      reinterpret_cast<const std::uint8_t*>(help_icon.data()),
      help_icon.size());
  if (!gfx::IconUtils::get_vector_icon(data, icon.get()).has_value()) {
    return nullptr;
  }
  return icon;
}

HelpButton::HelpButton(const char* helpfilename, const char* anchor = nullptr)
    : widgets::Button(helpfilename, "", std::make_unique<Message>(m_help)),
      helpfile_(helpfilename),
      anchor_(anchor != nullptr ? anchor : "") {
  std::unique_ptr<gfx::Bitmap> icon = get_help_icon();
  float icon_width = compose_icon_size(mini_icon_size);
  if (icon != nullptr) {
    std::ignore = set_icon(icon.get());
    icon_width = icon->bounds().width();
  } else {
    // NewGUI port: without a vector icon renderer, a "?"
    set_label("?");
  }
  const float width = icon_width + layout::LayoutUtils::compose_spacing(8);
  set_explicit_size(gfx::Size{width, width});
}

void HelpButton::attached_to_window() {
  set_target(this);
  widgets::Button::attached_to_window();
}

void HelpButton::message_received(Message* msg) {
  if (msg->what == m_help) {
    open_documentation(helpfile_.c_str(),
                       anchor_.empty() ? nullptr : anchor_.c_str());
  } else {
    widgets::Button::message_received(msg);
  }
}

}  // namespace capitalbe_app
