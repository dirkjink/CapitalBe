/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#include <capitalbe/sticky_draw_button.hpp>

#include <ngui/Control.h>
#include <ngui/ControlLook.h>
#include <ngui/Palette.h>
#include <ngui/gfx/Canvas.h>

using namespace ngui;

namespace {

// Haiku's DrawBitmap(bitmap, BPoint(0, 0))
void DrawBitmap(DrawContext& context, const BBitmap& bitmap) {
  context.canvas.DrawImage(bitmap.Image(), bitmap.Bounds(), bitmap.Bounds());
}

}  // namespace

StickyDrawButton::StickyDrawButton(gfx::Rect frame, const char* name,
                                   std::unique_ptr<BBitmap> up,
                                   std::unique_ptr<BBitmap> down,
                                   std::unique_ptr<BMessage> msg,
                                   const BResizingMode& resize,
                                   const BViewFlags& flags)
    : BButton(frame, name != NULL ? name : "", "", std::move(msg), resize,
              flags),
      fUp(std::move(up)),
      fDown(std::move(down)),
      fDisabledUp(nullptr),
      fDisabledDown(nullptr),
      fButtonState(kControlOff) {}

StickyDrawButton::~StickyDrawButton() {}

void StickyDrawButton::ResizeToPreferred() {
  if (fUp) {
    ResizeTo(fUp->Bounds().Width(), fUp->Bounds().Height());
  } else if (fDown) {
    ResizeTo(fDown->Bounds().Width(), fDown->Bounds().Height());
  } else if (fDisabledUp) {
    ResizeTo(fDisabledUp->Bounds().Width(), fDisabledUp->Bounds().Height());
  } else if (fDisabledDown) {
    ResizeTo(fDisabledDown->Bounds().Width(), fDisabledDown->Bounds().Height());
  }
}

void StickyDrawButton::SetBitmaps(std::unique_ptr<BBitmap> up,
                                  std::unique_ptr<BBitmap> down) {
  fUp = std::move(up);
  fDown = std::move(down);
}

void StickyDrawButton::SetDisabled(std::unique_ptr<BBitmap> disabledup,
                                   std::unique_ptr<BBitmap> disableddown) {
  fDisabledUp = std::move(disabledup);
  fDisabledDown = std::move(disableddown);
}

void StickyDrawButton::MouseUp(gfx::Point pt) {
  BButton::MouseUp(pt);
  fButtonState = (fButtonState == kControlOn) ? kControlOff : kControlOn;
  Invalidate();
}

void StickyDrawButton::SetState(int32 value) {
  if (fButtonState != value) {
    if (value == kControlOn) {
      fButtonState = kControlOff;
    } else {
      fButtonState = kControlOn;
    }
    Invalidate();
  }
}

void StickyDrawButton::Draw(DrawContext& context) {
  // NewGUI port: Haiku's high color, black by default
  const gfx::Paint frame{.color =
                             context.palette.Get(BColorWhich::ControlText)};

  // if down
  if (fButtonState == kControlOn) {
    if (!IsEnabled()) {
      if (fDisabledDown) {
        DrawBitmap(context, *fDisabledDown);
      } else {
        context.canvas.StrokeRect(Bounds(), frame);
      }
      return;
    } else {
      if (fDown) {
        DrawBitmap(context, *fDown);
      } else {
        context.canvas.StrokeRect(Bounds(), frame);
      }
      return;
    }
  } else if (!IsEnabled()) {
    if (fDisabledUp) {
      DrawBitmap(context, *fDisabledUp);
    } else {
      context.canvas.StrokeRect(Bounds(), frame);
    }
    return;
  } else {
    if (fUp) {
      DrawBitmap(context, *fUp);
    } else {
      context.canvas.StrokeRect(Bounds(), frame);
    }
  }
}
