/*
 * Copyright 2023 Nexus6 <nexus6.haiku@icloud.com>
 * All rights reserved. Distributed under the terms of the MIT license.
 * Parts are taken from the IconMenuItem class from Haiku (Tracker) under the
 * Open Tracker Licence
 * Copyright (c) 1991-2000, Be Incorporated. All rights reserved.
 */
#pragma once

#include <capitalbe/port_support.hpp>

#include <libngui/gfx/bitmap.hpp>
#include <libngui/widgets/menu_item.hpp>

#include <memory>

namespace capitalbe_app {

// NewGUI port: Haiku's icon_size, the size of an icon at the plain font of 12
// pixels, which NewGUI lacks.
constexpr std::int32_t mini_icon_size = 16;   // B_MINI_ICON
constexpr std::int32_t large_icon_size = 32;  // B_LARGE_ICON

// Haiku's BControlLook::ComposeIconSize(): \a size scaled with the plain font,
// in pixels.
float compose_icon_size(std::int32_t size);

// NewGUI port: the constructors from a BNodeInfo and from an archive are gone
// (NewGUI has neither), so is the invoke timeout (Haiku's SetTimeout()).
class IconMenuItem : public ngui::widgets::MenuItem {
 public:
  IconMenuItem(const char* label, std::unique_ptr<ngui::Message> message,
               const ngui::gfx::Bitmap* icon,
               std::int32_t which = mini_icon_size);
  IconMenuItem(const char* label, std::unique_ptr<ngui::Message> message,
               const char* icon_type, std::int32_t which = mini_icon_size);
  IconMenuItem(std::unique_ptr<ngui::widgets::Menu> /*submenu*/,
               std::unique_ptr<ngui::Message> /*message*/,
               const char* icon_type, std::int32_t which = mini_icon_size);
  IconMenuItem(std::unique_ptr<ngui::widgets::Menu> /*menu*/,
               std::unique_ptr<ngui::Message> /*message*/,
               const ngui::gfx::Bitmap* icon,
               std::int32_t which = mini_icon_size);

  void get_content_size(float* width, float* height) override;
  void draw_content(ngui::look::DrawContext& context) override;
  void set_marked(bool mark) override;

 private:
  void set_icon(const ngui::gfx::Bitmap* icon);
  void set_icon_from_type(const char* icon_type);

  std::unique_ptr<ngui::gfx::Bitmap> device_icon_;
  float height_delta_;
  std::int32_t which_;

  using Inherited = ngui::widgets::MenuItem;
};

}  // namespace capitalbe_app
