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

#include <ngui/IconUtils.h>
#include <ngui/LayoutUtils.h>
#include <ngui/LocaleRoster.h>
#include <ngui/Message.h>

#include <filesystem>
#include <span>
#include <string_view>
#include <system_error>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

using namespace ngui;

namespace {

// NewGUI port: the help icon of CapitalBe's resources ("help-icon", HVIF),
// redrawn as SVG: a blue ball with a white question mark.
constexpr std::string_view kHelpIcon =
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
// through a BApplication, BAppInfo::executable); empty if unknown.
std::filesystem::path ExecutableDirectory() {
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
  (void)_NSGetExecutablePath(nullptr, &size);
  std::vector<char> buffer(size + 1);
  if (_NSGetExecutablePath(buffer.data(), &size) != 0) {
    return {};
  }
  return std::filesystem::canonical(buffer.data(), error).parent_path();
#else
  std::filesystem::path path =
      std::filesystem::read_symlink("/proc/self/exe", error);
  if (error) {
    return {};
  }
  return path.parent_path();
#endif
}

// A file: URL of \a path, which is made absolute; bytes other than letters,
// digits and "-._~/:" are percent-encoded.
std::string FileUrl(const std::filesystem::path& path) {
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
  for (char8_t c : generic) {
    const unsigned char byte = static_cast<unsigned char>(c);
    if ((byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') ||
        (byte >= '0' && byte <= '9') || byte == '-' || byte == '.' ||
        byte == '_' || byte == '~' || byte == '/' || byte == ':') {
      url += static_cast<char>(byte);
    } else {
      url += Format("%%%02X", byte);
    }
  }
  return url;
}

}  // namespace

static bool getLocalHelpFile(std::filesystem::path& ref,
                             const char* helpfilename,
                             const std::string& language = "en") {
  // NewGUI port: Haiku looked in its documentation directory
  // (B_FIND_PATH_DOCUMENTATION_DIRECTORY, "packages/capitalbe/"); here the
  // documentation lies beside the executable.
  std::error_code error;
  const std::filesystem::path executableDirectory = ExecutableDirectory();
  if (!executableDirectory.empty()) {
    std::filesystem::path path =
        executableDirectory / "documentation" / language / helpfilename;
    if (std::filesystem::exists(path, error)) {
      ref = path;
      return true;
    }
  }

  // nothing beside the executable, try a local file
  std::filesystem::path helpFile =
      std::filesystem::path("documentation") / language / helpfilename;
  ref = helpFile;

  return std::filesystem::exists(helpFile, error);
}

std::filesystem::path getHelpFile(const char* helpfilename) {
  std::filesystem::path ref;
  // NewGUI's preferred languages follow each "de_DE" with "de" already
  for (const std::string& language :
       BLocaleRoster::Default()->PreferredLanguages()) {
    // in case of the current locale is a subset like "es_419", remove the
    // "_419"
    if (getLocalHelpFile(ref, helpfilename, language) ||
        getLocalHelpFile(ref, helpfilename,
                         language.substr(0, language.find('_')))) {
      return ref;
    }
  }
  getLocalHelpFile(ref, helpfilename);

  return ref;
}

void openDocumentation(const char* helpfilename, const char* anchor = NULL) {
  std::filesystem::path path = getHelpFile(helpfilename);
  std::string url = FileUrl(path);
  if (anchor != NULL) {
    url += anchor;
  }

  (void)OpenUrl(url);
}

std::unique_ptr<BBitmap> getHelpIcon() {
  const float size = ComposeIconSize(kMiniIconSize);
  auto icon = std::make_unique<BBitmap>(gfx::Rect{0, 0, size, size},
                                        BColorSpace::RGBA32);
  const std::span<const std::uint8_t> data(
      reinterpret_cast<const std::uint8_t*>(kHelpIcon.data()),
      kHelpIcon.size());
  if (!BIconUtils::GetVectorIcon(data, icon.get()).has_value()) {
    return nullptr;
  }
  return icon;
}

HelpButton::HelpButton(const char* helpfilename, const char* anchor = NULL)
    : BButton(helpfilename, "", std::make_unique<BMessage>(M_HELP)),
      fHelpfile(helpfilename),
      fAnchor(anchor != NULL ? anchor : "") {
  std::unique_ptr<BBitmap> icon = getHelpIcon();
  float iconWidth = ComposeIconSize(kMiniIconSize);
  if (icon != nullptr) {
    (void)SetIcon(icon.get());
    iconWidth = icon->Bounds().Width();
  } else {
    // NewGUI port: without a vector icon renderer, a "?"
    SetLabel("?");
  }
  float width = iconWidth + BLayoutUtils::ComposeSpacing(8);
  SetExplicitSize(gfx::Size{width, width});
}

HelpButton::~HelpButton() {}

void HelpButton::AttachedToWindow() {
  SetTarget(this);
  BButton::AttachedToWindow();
}

void HelpButton::MessageReceived(BMessage* msg) {
  if (msg->what == M_HELP) {
    openDocumentation(fHelpfile.c_str(),
                      fAnchor.empty() ? NULL : fAnchor.c_str());
  } else {
    BButton::MessageReceived(msg);
  }
}
