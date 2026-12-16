/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#include <capitalbe/sticky_draw_button.hpp>

#include <capitalbe/port_support.hpp>

#include <libngui/Button.hpp>
#include <libngui/Control.hpp>
#include <libngui/ControlLook.hpp>
#include <libngui/Message.hpp>
#include <libngui/Palette.hpp>
#include <libngui/View.hpp>
#include <libngui/gfx/Canvas.hpp>
#include <libngui/gfx/Paint.hpp>
#include <libngui/gfx/Point.hpp>
#include <libngui/gfx/Rect.hpp>

#include <memory>
#include <utility>

using namespace ngui;

namespace capitalbe_app {

namespace {

// Haiku's DrawBitmap(bitmap, BPoint(0, 0))
void draw_bitmap(DrawContext& context, const BBitmap& bitmap) {
  context.canvas.DrawImage(bitmap.Image(), bitmap.Bounds(), bitmap.Bounds());
}

}  // namespace

StickyDrawButton::StickyDrawButton(gfx::Rect frame, const char* name,
                                   std::unique_ptr<BBitmap> up,
                                   std::unique_ptr<BBitmap> down,
                                   std::unique_ptr<BMessage> msg,
                                   const BResizingMode& resize,
                                   const BViewFlags& flags)
    : BButton(frame, name != nullptr ? name : "", "", std::move(msg), resize,
              flags),
      up_(std::move(up)),
      down_(std::move(down)),
      disabled_up_(nullptr),
      disabled_down_(nullptr),
      button_state_(kControlOff) {}

void StickyDrawButton::ResizeToPreferred() {
  if (up_) {
    ResizeTo(up_->Bounds().Width(), up_->Bounds().Height());
  } else if (down_) {
    ResizeTo(down_->Bounds().Width(), down_->Bounds().Height());
  } else if (disabled_up_) {
    ResizeTo(disabled_up_->Bounds().Width(), disabled_up_->Bounds().Height());
  } else if (disabled_down_) {
    ResizeTo(disabled_down_->Bounds().Width(),
             disabled_down_->Bounds().Height());
  }
}

void StickyDrawButton::set_bitmaps(std::unique_ptr<BBitmap> up,
                                   std::unique_ptr<BBitmap> down) {
  up_ = std::move(up);
  down_ = std::move(down);
}

void StickyDrawButton::set_disabled(std::unique_ptr<BBitmap> disabledup,
                                    std::unique_ptr<BBitmap> disableddown) {
  disabled_up_ = std::move(disabledup);
  disabled_down_ = std::move(disableddown);
}

void StickyDrawButton::MouseUp(gfx::Point pt) {
  BButton::MouseUp(pt);
  button_state_ = (button_state_ == kControlOn) ? kControlOff : kControlOn;
  Invalidate();
}

void StickyDrawButton::set_state(int32 value) {
  if (button_state_ != value) {
    if (value == kControlOn) {
      button_state_ = kControlOff;
    } else {
      button_state_ = kControlOn;
    }
    Invalidate();
  }
}

void StickyDrawButton::Draw(DrawContext& context) {
  // NewGUI port: Haiku's high color, black by default
  const gfx::Paint frame{.color =
                             context.palette.Get(BColorWhich::ControlText)};

  // if down
  if (button_state_ == kControlOn) {
    if (!IsEnabled()) {
      if (disabled_down_) {
        draw_bitmap(context, *disabled_down_);
      } else {
        context.canvas.StrokeRect(Bounds(), frame);
      }
      return;
    }
    if (down_) {
      draw_bitmap(context, *down_);
    } else {
      context.canvas.StrokeRect(Bounds(), frame);
    }
    return;
  }
  if (!IsEnabled()) {
    if (disabled_up_) {
      draw_bitmap(context, *disabled_up_);
    } else {
      context.canvas.StrokeRect(Bounds(), frame);
    }
    return;
  }
  if (up_) {
    draw_bitmap(context, *up_);
  } else {
    context.canvas.StrokeRect(Bounds(), frame);
  }
}

}  // namespace capitalbe_app
