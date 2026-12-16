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

#include <libngui/gfx/bitmap.hpp>
#include <libngui/gfx/canvas.hpp>
#include <libngui/gfx/icon_utils.hpp>
#include <libngui/gfx/point.hpp>
#include <libngui/look/control_look.hpp>
#include <libngui/message.hpp>
#include <libngui/mime_type.hpp>
#include <libngui/text/font.hpp>
#include <libngui/widgets/menu.hpp>
#include <libngui/widgets/menu_field.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <tuple>
#include <utility>

using namespace ngui;

namespace capitalbe_app {

float compose_icon_size(std::int32_t size) {
  const float scale = std::max(1.0F, text::Font::plain().size() / 12.0F);
  return ceilf(static_cast<float>(size) * scale);
}

// #include "IconCache.h"

IconMenuItem::IconMenuItem(const char* label, std::unique_ptr<Message> message,
                           const gfx::Bitmap* icon, std::int32_t which)
    : widgets::MenuItem(label != nullptr ? label : "", std::move(message)),
      device_icon_(nullptr),
      height_delta_(0),
      which_(which) {
  set_icon(icon);
}

IconMenuItem::IconMenuItem(const char* label, std::unique_ptr<Message> message,
                           const char* icon_type, std::int32_t which)
    : widgets::MenuItem(label != nullptr ? label : "", std::move(message)),
      device_icon_(nullptr),
      height_delta_(0),
      which_(which) {
  set_icon_from_type(icon_type);
}

IconMenuItem::IconMenuItem(std::unique_ptr<widgets::Menu> submenu,
                           std::unique_ptr<Message> message,
                           const char* icon_type, std::int32_t which)
    : widgets::MenuItem(std::move(submenu), std::move(message)),
      device_icon_(nullptr),
      height_delta_(0),
      which_(which) {
  set_icon_from_type(icon_type);
}

IconMenuItem::IconMenuItem(std::unique_ptr<widgets::Menu> menu,
                           std::unique_ptr<Message> message,
                           const gfx::Bitmap* icon, std::int32_t which)
    : widgets::MenuItem(std::move(menu), std::move(message)),
      device_icon_(nullptr),
      height_delta_(0),
      which_(which) {
  set_icon(icon);
}

void IconMenuItem::get_content_size(float* width, float* height) {
  Inherited::get_content_size(width, height);

  float icon_height = compose_icon_size(which_);
  if (device_icon_ != nullptr) {
    icon_height = device_icon_->bounds().height();
  }

  height_delta_ = icon_height - *height;
  *height = std::max(*height, icon_height);

  *width += 20;
}

void IconMenuItem::draw_content(look::DrawContext& context) {
  // NewGUI port: the label is moved by translating the canvas (Haiku moved
  // the menu's pen)
  gfx::Point draw_point{0, 0};
  if (device_icon_ != nullptr) {
    draw_point.x += device_icon_->bounds().width() + 4.0F;
  }

  if (height_delta_ > 0) {
    draw_point.y += ceilf(height_delta_ / 2);
  }

  context.canvas.save();
  context.canvas.translate(draw_point.x, draw_point.y);
  Inherited::draw_content(context);
  context.canvas.restore();

  gfx::Point where(content_location());
  const float delta_height = height_delta_ < 0 ? -height_delta_ : 0;
  where.y += ceilf(delta_height / 2);

  if (device_icon_ != nullptr) {
    // Haiku: a disabled item's icon with the constant alpha 64
    const float alpha = is_enabled() ? 1.0F : 64 / 255.0F;
    const gfx::Rect bounds = device_icon_->bounds();
    context.canvas.draw_image(device_icon_->image(), bounds,
                              gfx::Rect::from_size(where, bounds.size()),
                              alpha);
  }
}

void IconMenuItem::set_marked(bool mark) {
  Inherited::set_marked(mark);

  if (!mark) {
    return;
  }

  // we are marking the item

  widgets::Menu* parent = menu();
  if (parent == nullptr) {
    return;
  }

  // we have a parent menu

  widgets::Menu* top_menu = parent;
  while ((top_menu = top_menu->supermenu()) != nullptr) {
    parent = top_menu;
  }

  // went up the hierarchy to found the topmost menu

  if (parent == nullptr || parent->parent() == nullptr) {
    return;
  }

  // our topmost menu has a parent

  if (dynamic_cast<widgets::MenuField*>(parent->parent()) == nullptr) {
    return;
  }

  // our topmost menu's parent is a MenuField

  widgets::MenuItem* top_level_item = parent->item_at(0);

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
  parent->invalidate();
}

void IconMenuItem::set_icon(const gfx::Bitmap* icon) {
  if (icon != nullptr) {
    const float size = compose_icon_size(which_);
    device_icon_ = std::make_unique<gfx::Bitmap>(gfx::Rect{0, 0, size, size},
                                                 icon->color_space());
    std::ignore = device_icon_->import_bits(
        *icon, gfx::Point{0, 0}, gfx::Point{0, 0}, icon->bounds().size());
  } else {
    device_icon_.reset();
  }
}

void IconMenuItem::set_icon_from_type(const char* icon_type) {
  // Haiku: BMimeType::GetIcon() of the type, else of its supertype
  const float size = compose_icon_size(which_);
  device_icon_ = std::make_unique<gfx::Bitmap>(gfx::Rect{0, 0, size, size},
                                               gfx::ColorSpace::rgba32);
  if (icon_type == nullptr ||
      !gfx::IconUtils::get_type_icon(MimeType(icon_type), device_icon_.get())
           .has_value()) {
    device_icon_.reset();
  }
}

}  // namespace capitalbe_app
