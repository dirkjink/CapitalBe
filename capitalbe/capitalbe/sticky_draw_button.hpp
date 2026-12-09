/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <capitalbe/port_support.hpp>

#include <ngui/Bitmap.h>
#include <ngui/Button.h>
#include <ngui/View.h>

#include <memory>

namespace capitalbe_app {

class StickyDrawButton : public ngui::BButton {
 public:
  StickyDrawButton(ngui::gfx::Rect frame, const char* name,
                   std::unique_ptr<ngui::BBitmap> up,
                   std::unique_ptr<ngui::BBitmap> down,
                   std::unique_ptr<ngui::BMessage> msg,
                   const ngui::BResizingMode& resize,
                   const ngui::BViewFlags& flags);
  ~StickyDrawButton() override;

  void Draw(ngui::DrawContext& context) override;

  void set_bitmaps(std::unique_ptr<ngui::BBitmap> up,
                   std::unique_ptr<ngui::BBitmap> down);
  void ResizeToPreferred() override;
  void set_disabled(std::unique_ptr<ngui::BBitmap> disabledup,
                    std::unique_ptr<ngui::BBitmap> disableddown);
  void MouseUp(ngui::gfx::Point pt) override;

  //  void    MessageReceived(BMessage *msg);

  [[nodiscard]] int32 get_state() const { return (button_state_ != 0) ? 1 : 0; }
  void set_state(int32 value);

 private:
  std::unique_ptr<ngui::BBitmap> up_, down_, disabled_up_, disabled_down_;

  // true if in state two
  int32 button_state_;
};

}  // namespace capitalbe_app
