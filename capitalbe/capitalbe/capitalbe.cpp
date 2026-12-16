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

#include <libngui/IconUtils.hpp>
#include <libngui/LocaleRoster.hpp>
#include <libngui/TextSystem.hpp>
#include <libngui/gfx/BackendRegistry.hpp>
#include <libngui/gfx/SkiaBackend.hpp>
#include <libngui/svg/LunaSvgRenderer.hpp>
#include <libngui/text/FontSource.hpp>
#include <libngui/text/FontTextSystem.hpp>
#ifdef CAPITALBE_WITH_SDL3
#include <libngui/platform/SdlPlatform.hpp>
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
  gfx::SkiaBackend::Register(gfx::BackendRegistry::Default());

  auto fonts = text::FontTextSystem::Create(text::SystemFontSource());
  if (!fonts.has_value()) {
    std::cerr << fonts.error().message << '\n';
    return 1;
  }
  TextSystem::SetDefault(fonts->get());

  std::ignore = BLocaleRoster::Default()->LoadCatalog("capitalbe");

  const svg::LunaSvgRenderer icons;
  VectorIconRenderer::SetDefault(&icons);
  if (!args.empty()) {
    const std::string executable(args.front());
    const std::filesystem::path directory =
        std::filesystem::path(
            std::u8string(executable.begin(), executable.end()))
            .parent_path();
    BIconUtils::SetSystemIconDirectory(directory / "icons" / "haiku");
  }

#ifdef CAPITALBE_WITH_SDL3
  std::ignore =
      platform::SdlPlatform::Register(platform::PlatformRegistry::Default());
#endif

  int result = 1;
  {
    capitalbe_app::App app(argc, argv);
    if (auto used = app.UsePlatform(std::string_view()); !used.has_value()) {
      std::cerr << used.error().message << '\n';
    } else {
      result = app.Run();
    }
  }

  VectorIconRenderer::SetDefault(nullptr);
  TextSystem::SetDefault(nullptr);
  return result;
}
