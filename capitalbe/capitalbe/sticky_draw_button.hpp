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

class StickyDrawButton : public ngui::BButton {
 public:
  StickyDrawButton(ngui::gfx::Rect frame, const char* name,
                   std::unique_ptr<ngui::BBitmap> up,
                   std::unique_ptr<ngui::BBitmap> down,
                   std::unique_ptr<ngui::BMessage> msg,
                   const ngui::BResizingMode& resize,
                   const ngui::BViewFlags& flags);
  ~StickyDrawButton();

  void Draw(ngui::DrawContext& context) override;

  void SetBitmaps(std::unique_ptr<ngui::BBitmap> up,
                  std::unique_ptr<ngui::BBitmap> down);
  void ResizeToPreferred() override;
  void SetDisabled(std::unique_ptr<ngui::BBitmap> disabledup,
                   std::unique_ptr<ngui::BBitmap> disableddown);
  void MouseUp(ngui::gfx::Point pt) override;

  //  void    MessageReceived(BMessage *msg);

  int32 GetState() { return fButtonState ? 1 : 0; }
  void SetState(int32 value);

 private:
  std::unique_ptr<ngui::BBitmap> fUp, fDown, fDisabledUp, fDisabledDown;

  // true if in state two
  int32 fButtonState;
};
