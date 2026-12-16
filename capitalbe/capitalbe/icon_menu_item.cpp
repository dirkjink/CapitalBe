/*
 * Copyright 2023 Nexus6 <nexus6.haiku@icloud.com>
 * All rights reserved. Distributed under the terms of the MIT license.
 * Parts are taken from the IconMenuItem class from Haiku (Tracker) under the
 * Open Tracker Licence
 * Copyright (c) 1991-2000, Be Incorporated. All rights reserved.
 *
 *  dospuntos (Johan Wagenheim)
 */

#include <capitalbe/icon_menu_item.hpp>

#include <capitalbe/port_support.hpp>

#include <libngui/Bitmap.hpp>
#include <libngui/ControlLook.hpp>
#include <libngui/Font.hpp>
#include <libngui/IconUtils.hpp>
#include <libngui/Menu.hpp>
#include <libngui/MenuField.hpp>
#include <libngui/Message.hpp>
#include <libngui/MimeType.hpp>
#include <libngui/gfx/Canvas.hpp>
#include <libngui/gfx/Point.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <tuple>
#include <utility>

using namespace ngui;

namespace capitalbe_app {

float compose_icon_size(int32 size) {
  const float scale = std::max(1.0F, BFont::Plain().Size() / 12.0F);
  return ceilf(static_cast<float>(size) * scale);
}

// #include "IconCache.h"

IconMenuItem::IconMenuItem(const char* label, std::unique_ptr<BMessage> message,
                           const BBitmap* icon, int32 which)
    : BMenuItem(label != nullptr ? label : "", std::move(message)),
      device_icon_(nullptr),
      height_delta_(0),
      which_(which) {
  set_icon(icon);
}

IconMenuItem::IconMenuItem(const char* label, std::unique_ptr<BMessage> message,
                           const char* icon_type, int32 which)
    : BMenuItem(label != nullptr ? label : "", std::move(message)),
      device_icon_(nullptr),
      height_delta_(0),
      which_(which) {
  set_icon_from_type(icon_type);
}

IconMenuItem::IconMenuItem(std::unique_ptr<BMenu> submenu,
                           std::unique_ptr<BMessage> message,
                           const char* icon_type, int32 which)
    : BMenuItem(std::move(submenu), std::move(message)),
      device_icon_(nullptr),
      height_delta_(0),
      which_(which) {
  set_icon_from_type(icon_type);
}

IconMenuItem::IconMenuItem(std::unique_ptr<BMenu> menu,
                           std::unique_ptr<BMessage> message,
                           const BBitmap* icon, int32 which)
    : BMenuItem(std::move(menu), std::move(message)),
      device_icon_(nullptr),
      height_delta_(0),
      which_(which) {
  set_icon(icon);
}

void IconMenuItem::GetContentSize(float* width, float* height) {
  Inherited::GetContentSize(width, height);

  float icon_height = compose_icon_size(which_);
  if (device_icon_ != nullptr) {
    icon_height = device_icon_->Bounds().Height();
  }

  height_delta_ = icon_height - *height;
  *height = std::max(*height, icon_height);

  *width += 20;
}

void IconMenuItem::DrawContent(DrawContext& context) {
  // NewGUI port: the label is moved by translating the canvas (Haiku moved
  // the menu's pen)
  gfx::Point draw_point{.x = 0, .y = 0};
  if (device_icon_ != nullptr) {
    draw_point.x += device_icon_->Bounds().Width() + 4.0F;
  }

  if (height_delta_ > 0) {
    draw_point.y += ceilf(height_delta_ / 2);
  }

  context.canvas.Save();
  context.canvas.Translate(draw_point.x, draw_point.y);
  Inherited::DrawContent(context);
  context.canvas.Restore();

  gfx::Point where(ContentLocation());
  const float delta_height = height_delta_ < 0 ? -height_delta_ : 0;
  where.y += ceilf(delta_height / 2);

  if (device_icon_ != nullptr) {
    // Haiku: a disabled item's icon with the constant alpha 64
    const float alpha = IsEnabled() ? 1.0F : 64 / 255.0F;
    const gfx::Rect bounds = device_icon_->Bounds();
    context.canvas.DrawImage(device_icon_->Image(), bounds,
                             gfx::Rect::FromSize(where, bounds.Size()), alpha);
  }
}

void IconMenuItem::SetMarked(bool mark) {
  Inherited::SetMarked(mark);

  if (!mark) {
    return;
  }

  // we are marking the item

  BMenu* menu = Menu();
  if (menu == nullptr) {
    return;
  }

  // we have a parent menu

  BMenu* top_menu = menu;
  while ((top_menu = top_menu->Supermenu()) != nullptr) {
    menu = top_menu;
  }

  // went up the hierarchy to found the topmost menu

  if (menu == nullptr || menu->Parent() == nullptr) {
    return;
  }

  // our topmost menu has a parent

  if (dynamic_cast<BMenuField*>(menu->Parent()) == nullptr) {
    return;
  }

  // our topmost menu's parent is a BMenuField

  BMenuItem* top_level_item = menu->ItemAt(0);

  if (top_level_item == nullptr) {
    return;
  }

  // our topmost menu has a menu item

  auto* top_level_icon_menu_item = dynamic_cast<IconMenuItem*>(top_level_item);
  if (top_level_icon_menu_item == nullptr) {
    return;
  }

  // our topmost menu's item is an IconMenuItem

  // update the icon
  top_level_icon_menu_item->set_icon(device_icon_.get());
  menu->Invalidate();
}

void IconMenuItem::set_icon(const BBitmap* icon) {
  if (icon != nullptr) {
    const float size = compose_icon_size(which_);
    device_icon_ = std::make_unique<BBitmap>(
        gfx::Rect{.x0 = 0, .y0 = 0, .x1 = size, .y1 = size},
        icon->ColorSpace());
    std::ignore = device_icon_->ImportBits(*icon, gfx::Point{.x = 0, .y = 0},
                                           gfx::Point{.x = 0, .y = 0},
                                           icon->Bounds().Size());
  } else {
    device_icon_.reset();
  }
}

void IconMenuItem::set_icon_from_type(const char* icon_type) {
  // Haiku: BMimeType::GetIcon() of the type, else of its supertype
  const float size = compose_icon_size(which_);
  device_icon_ = std::make_unique<BBitmap>(
      gfx::Rect{.x0 = 0, .y0 = 0, .x1 = size, .y1 = size}, BColorSpace::RGBA32);
  if (icon_type == nullptr ||
      !BIconUtils::GetTypeIcon(BMimeType(icon_type), device_icon_.get())
           .has_value()) {
    device_icon_.reset();
  }
}

}  // namespace capitalbe_app
