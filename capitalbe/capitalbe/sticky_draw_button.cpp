/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#include <capitalbe/sticky_draw_button.hpp>

#include <libngui/gfx/canvas.hpp>
#include <libngui/gfx/paint.hpp>
#include <libngui/gfx/point.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/look/control_look.hpp>
#include <libngui/look/palette.hpp>
#include <libngui/message.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/control.hpp>

#include <cstdint>
#include <memory>
#include <utility>

using namespace ngui;

namespace capitalbe_app {

namespace {

// Haiku's DrawBitmap(bitmap, BPoint(0, 0))
void draw_bitmap(look::DrawContext& context, const gfx::Bitmap& bitmap) {
  context.canvas.draw_image(bitmap.image(), bitmap.bounds(), bitmap.bounds());
}

}  // namespace

StickyDrawButton::StickyDrawButton(gfx::Rect frame, const char* name,
                                   std::unique_ptr<gfx::Bitmap> up,
                                   std::unique_ptr<gfx::Bitmap> down,
                                   std::unique_ptr<Message> msg,
                                   const ResizingMode& resize,
                                   const ViewFlags& flags)
    : widgets::Button(frame, name != nullptr ? name : "", "", std::move(msg),
                      resize, flags),
      up_(std::move(up)),
      down_(std::move(down)),
      disabled_up_(nullptr),
      disabled_down_(nullptr),
      button_state_(widgets::control_off) {}

void StickyDrawButton::resize_to_preferred() {
  if (up_) {
    resize_to(up_->bounds().width(), up_->bounds().height());
  } else if (down_) {
    resize_to(down_->bounds().width(), down_->bounds().height());
  } else if (disabled_up_) {
    resize_to(disabled_up_->bounds().width(), disabled_up_->bounds().height());
  } else if (disabled_down_) {
    resize_to(disabled_down_->bounds().width(),
              disabled_down_->bounds().height());
  }
}

void StickyDrawButton::set_bitmaps(std::unique_ptr<gfx::Bitmap> up,
                                   std::unique_ptr<gfx::Bitmap> down) {
  up_ = std::move(up);
  down_ = std::move(down);
}

void StickyDrawButton::set_disabled(std::unique_ptr<gfx::Bitmap> disabledup,
                                    std::unique_ptr<gfx::Bitmap> disableddown) {
  disabled_up_ = std::move(disabledup);
  disabled_down_ = std::move(disableddown);
}

void StickyDrawButton::mouse_up(gfx::Point pt) {
  widgets::Button::mouse_up(pt);
  button_state_ = (button_state_ == widgets::control_on) ? widgets::control_off
                                                         : widgets::control_on;
  invalidate();
}

void StickyDrawButton::set_state(std::int32_t value) {
  if (button_state_ != value) {
    if (value == widgets::control_on) {
      button_state_ = widgets::control_off;
    } else {
      button_state_ = widgets::control_on;
    }
    invalidate();
  }
}

void StickyDrawButton::draw(look::DrawContext& context) {
  // NewGUI port: Haiku's high color, black by default
  const gfx::Paint frame{
      .color = context.palette.get(look::ColorRole::control_text)};

  // if down
  if (button_state_ == widgets::control_on) {
    if (!is_enabled()) {
      if (disabled_down_) {
        draw_bitmap(context, *disabled_down_);
      } else {
        context.canvas.stroke_rect(bounds(), frame);
      }
      return;
    }
    if (down_) {
      draw_bitmap(context, *down_);
    } else {
      context.canvas.stroke_rect(bounds(), frame);
    }
    return;
  }
  if (!is_enabled()) {
    if (disabled_up_) {
      draw_bitmap(context, *disabled_up_);
    } else {
      context.canvas.stroke_rect(bounds(), frame);
    }
    return;
  }
  if (up_) {
    draw_bitmap(context, *up_);
  } else {
    context.canvas.stroke_rect(bounds(), frame);
  }
}

}  // namespace capitalbe_app
