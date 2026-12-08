/*
 * Copyright 2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  humdinger (Joachim Seemer)
 */
#include <capitalbe/calendar_button.hpp>
#include <capitalbe/calendar_menu_window.hpp>
#include <capitalbe/database.hpp>

#include <ngui/AppDefs.h>
#include <ngui/ControlLook.h>
#include <ngui/Font.h>
#include <ngui/Message.h>
#include <ngui/Palette.h>
#include <ngui/gfx/Canvas.h>

#include <cmath>

using namespace ngui;

enum { M_SHOW_CALENDER, M_SET_DATE };

CalendarButton::CalendarButton(DateBox* datebox)
    : BButton("calenderbutton", "",
              std::make_unique<BMessage>(M_SHOW_CALENDER)),
      fDateBox(datebox) {
  float width, height;
  fDateBox->GetPreferredSize(&width, &height);
  gfx::Size size{height - 2, height};
  SetExplicitSize(size);

  _UpdateIcon();
}

void CalendarButton::AttachedToWindow() {
  BButton::AttachedToWindow();
  SetTarget(this);
}

void CalendarButton::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case M_SHOW_CALENDER: {
      _ShowPopUpCalendar();
      break;
    }
    case M_SET_DATE: {
      int32 day = msg->GetInt32("day", 1);
      int32 month = msg->GetInt32("month", 1);
      int32 year = msg->GetInt32("year", 1970);
      std::string date;

      struct tm thedate = {};
      thedate.tm_year = year - 1900;
      thedate.tm_mon = month - 1;
      thedate.tm_mday = day;
      thedate.tm_isdst = -1;
      gDefaultLocale.DateToString(mktime(&thedate), date);

      fDateBox->SetText(date);
      (void)fDateBox->Invoke();
      fDateBox->Validate();

      _UpdateIcon();
      break;
    }
    default: {
      BButton::MessageReceived(msg);
    }
  }
}

void CalendarButton::Draw(DrawContext& context) {
  BButton::Draw(context);

  FontHeight fh;
  GetFontHeight(&fh);
  float fontHeight = floorf(fh.ascent + fh.descent + fh.leading);
  // Haiku's BRect(0, 0, fontHeight - 2, fontHeight), centered on the button
  gfx::Rect bounds = Bounds();
  gfx::Size size{fontHeight - 1, fontHeight + 1};
  gfx::Rect rect = gfx::Rect::FromSize(
      gfx::Point{floorf(bounds.x0 + (bounds.Width() - size.w) / 2),
                 floorf(bounds.y0 + (bounds.Height() - size.h) / 2)},
      size);
  _DrawIcon(context, rect);
}

void CalendarButton::_DrawIcon(DrawContext& context, gfx::Rect rect) {
  // NewGUI port: drawn over the button instead of into a bitmap
  const gfx::Color background =
      context.palette.Get(BColorWhich::PanelBackground);
  const gfx::Color high = context.palette.Get(BColorWhich::ControlText);
  gfx::Canvas& canvas = context.canvas;

  canvas.FillRect(rect, gfx::Paint{.color = background});
  canvas.StrokeRect(rect, gfx::Paint{.color = high, .strokeWidth = 1.0});

  gfx::Rect top = rect;
  top.y1 = top.y0 + ceilf(rect.Height() / 3);
  canvas.FillRect(top, gfx::Paint{.color = high});

  BFont font(BFont::Plain());
  font.SetSize(font.Size() * 0.7f);
  DrawContext dayContext{context.canvas, context.caps,  context.palette,
                         context.text,   context.scale, &font};

  float dateWidth = font.StringWidth(fDay);
  Look().DrawLabel(
      dayContext, fDay, background, {},
      gfx::Point{rect.x0 + ceilf((rect.Width() / 2) - dateWidth / 2),
                 rect.y0 + ceilf(rect.Height() - 1 - rect.Height() / 8)},
      &high);
}

void CalendarButton::_UpdateIcon() {
  time_t now = time(NULL);
  struct tm date = {};
#if defined(_WIN32)
  localtime_s(&date, &now);
#else
  localtime_r(&now, &date);
#endif
  fDay = std::to_string(date.tm_mday);

  Invalidate();
}

void CalendarButton::_ShowPopUpCalendar() {
  if (fCalendarWindow.IsValid()) {
    BMessage activate(kSetProperty);
    (void)activate.AddSpecifier("Active");
    (void)activate.AddBool("data", true);

    if (fCalendarWindow.SendMessage(activate).has_value()) {
      return;
    }
  }

  time_t date = fDateBox->GetDate();
  auto invocationMessage = std::make_unique<BMessage>(M_SET_DATE);

  // Get the center of the BButton
  gfx::Rect buttonRect(Bounds());
  gfx::Point where = buttonRect.LeftTop();
  where.x += buttonRect.Width() / 2;
  where.y += buttonRect.Height() / 2;
  where = ConvertToScreen(where);

  auto window = std::make_unique<CalendarMenuWindow>(this, where);
  window->SetDate(date);
  window->SetInvocationMessage(std::move(invocationMessage));
  window->Show();
  window->MoveOnScreen(BMoveOnScreenFlag::MoveIfPartiallyOffscreen);
  // NewGUI: the window runs on its own thread
  if (auto messenger = BLooper::Run(std::move(window)); messenger.has_value()) {
    fCalendarWindow = *messenger;
  }
}
