/*
 * Copyright 2023 Nexus6 <nexus6.haiku@icloud.com>
 * All rights reserved. Distributed under the terms of the MIT license.
 * Parts are taken from the IconMenuItem class from Haiku (Tracker) under the
 * Open Tracker Licence
 * Copyright (c) 1991-2000, Be Incorporated. All rights reserved.
 */
#pragma once

#include <capitalbe/port_support.hpp>

#include <ngui/Bitmap.h>
#include <ngui/MenuItem.h>

#include <memory>

namespace capitalbe_app {

// NewGUI port: Haiku's icon_size, the size of an icon at the plain font of 12
// pixels, which NewGUI lacks.
constexpr int32 mini_icon_size = 16;   // B_MINI_ICON
constexpr int32 large_icon_size = 32;  // B_LARGE_ICON

// Haiku's BControlLook::ComposeIconSize(): \a size scaled with the plain font,
// in pixels.
float compose_icon_size(int32 size);

// NewGUI port: the constructors from a BNodeInfo and from an archive are gone
// (NewGUI has neither), so is the invoke timeout (Haiku's SetTimeout()).
class IconMenuItem : public ngui::BMenuItem {
 public:
  IconMenuItem(const char* label, std::unique_ptr<ngui::BMessage> message,
               const ngui::BBitmap* icon, int32 which = mini_icon_size);
  IconMenuItem(const char* label, std::unique_ptr<ngui::BMessage> message,
               const char* icon_type, int32 which = mini_icon_size);
  IconMenuItem(std::unique_ptr<ngui::BMenu> /*submenu*/,
               std::unique_ptr<ngui::BMessage> /*message*/,
               const char* icon_type, int32 which = mini_icon_size);
  IconMenuItem(std::unique_ptr<ngui::BMenu> /*menu*/,
               std::unique_ptr<ngui::BMessage> /*message*/,
               const ngui::BBitmap* icon, int32 which = mini_icon_size);
  ~IconMenuItem() override;

  void GetContentSize(float* width, float* height) override;
  void DrawContent(ngui::DrawContext& context) override;
  void SetMarked(bool mark) override;

 private:
  virtual void set_icon(const ngui::BBitmap* icon);
  void set_icon_from_type(const char* icon_type);

  std::unique_ptr<ngui::BBitmap> device_icon_;
  float height_delta_;
  int32 which_;

  typedef BMenuItem Inherited;
};

}  // namespace capitalbe_app
