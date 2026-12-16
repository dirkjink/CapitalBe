/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <capitalbe/port_support.hpp>

#include <libngui/gfx/bitmap.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/button.hpp>

#include <memory>

namespace capitalbe_app {

class StickyDrawButton : public ngui::widgets::Button {
 public:
  StickyDrawButton(ngui::gfx::Rect frame, const char* name,
                   std::unique_ptr<ngui::gfx::Bitmap> up,
                   std::unique_ptr<ngui::gfx::Bitmap> down,
                   std::unique_ptr<ngui::Message> msg,
                   const ngui::ResizingMode& resize,
                   const ngui::ViewFlags& flags);

  void draw(ngui::look::DrawContext& context) override;

  void set_bitmaps(std::unique_ptr<ngui::gfx::Bitmap> up,
                   std::unique_ptr<ngui::gfx::Bitmap> down);
  void resize_to_preferred() override;
  void set_disabled(std::unique_ptr<ngui::gfx::Bitmap> disabledup,
                    std::unique_ptr<ngui::gfx::Bitmap> disableddown);
  void mouse_up(ngui::gfx::Point pt) override;

  //  void    MessageReceived(BMessage *msg);

  [[nodiscard]] std::int32_t get_state() const {
    return (button_state_ != 0) ? 1 : 0;
  }
  void set_state(std::int32_t value);

 private:
  std::unique_ptr<ngui::gfx::Bitmap> up_, down_, disabled_up_, disabled_down_;

  // true if in state two
  std::int32_t button_state_;
};

}  // namespace capitalbe_app
