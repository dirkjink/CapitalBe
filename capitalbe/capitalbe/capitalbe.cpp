/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * The start of CapitalBe on NewGUI: the drawing backend (Skia), the text
 * system with the bundled and the system's fonts, the translations
 * (locale/<language>/LC_MESSAGES/capitalbe.mo beside the executable), the
 * vector icons and the platform (SDL3, or the one NGUI_PLATFORM names, such
 * as headless for tests). Haiku did all of this in the system.
 */
#include <capitalbe/app.hpp>

#include <libngui/gfx/backend_registry.hpp>
#include <libngui/gfx/icon_utils.hpp>
#include <libngui/gfx/skia_backend.hpp>
#include <libngui/locale/locale_roster.hpp>
#include <libngui/svg/lunasvg_renderer.hpp>
#include <libngui/text/font_source.hpp>
#include <libngui/text/font_text_system.hpp>
#include <libngui/text/text_system.hpp>
#ifdef CAPITALBE_WITH_SDL3
#include <libngui/platform/platform_registry.hpp>
#include <libngui/platform/sdl_platform.hpp>
#endif

#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <span>
#include <string>
#include <string_view>
#include <tuple>

using namespace ngui;

int main(int argc, char** argv) {
  const std::span<char* const> args(argv, static_cast<std::size_t>(argc));
  std::ignore =
      gfx::SkiaBackend::add_to_registry(gfx::BackendRegistry::get_default());

  auto fonts = text::FontTextSystem::create(text::system_font_source());
  if (!fonts.has_value()) {
    std::cerr << fonts.error().message << '\n';
    return 1;
  }
  text::TextSystem::set_default(fonts->get());

  std::ignore = locale::LocaleRoster::get_default().load_catalog("capitalbe");

  const svg::LunaSvgRenderer icons;
  gfx::VectorIconRenderer::set_default(&icons);
  if (!args.empty()) {
    const std::string executable(args.front());
    const std::filesystem::path directory =
        std::filesystem::path(
            std::u8string(executable.begin(), executable.end()))
            .parent_path();
    gfx::IconUtils::set_system_icon_directory(directory / "icons" / "haiku");
  }

#ifdef CAPITALBE_WITH_SDL3
  std::ignore = platform::SdlPlatform::add_to_registry(
      platform::PlatformRegistry::get_default());
#endif

  int result = 1;
  {
    capitalbe_app::App app(argc, argv);
    if (auto used = app.use_platform(std::string_view()); !used.has_value()) {
      std::cerr << used.error().message << '\n';
    } else {
      result = app.run();
    }
  }

  gfx::VectorIconRenderer::set_default(nullptr);
  text::TextSystem::set_default(nullptr);
  return result;
}
