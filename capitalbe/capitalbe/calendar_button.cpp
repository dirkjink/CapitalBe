/*
 * Copyright 2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  humdinger (Joachim Seemer)
 */
#include <capitalbe/calendar_button.hpp>

#include <capitalbe/calendar_menu_window.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/date_box.hpp>
#include <capitalbe/port_support.hpp>

#include <libngui/AppDefs.hpp>
#include <libngui/ControlLook.hpp>
#include <libngui/Font.hpp>
#include <libngui/Looper.hpp>
#include <libngui/Message.hpp>
#include <libngui/Palette.hpp>
#include <libngui/TextSystem.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Canvas.hpp>
#include <libngui/gfx/Color.hpp>
#include <libngui/gfx/Point.hpp>
#include <libngui/gfx/Rect.hpp>
#include <libngui/gfx/Size.hpp>

#include <cmath>
#include <cstdint>
#include <ctime>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

using namespace ngui;

namespace capitalbe_app {

constexpr std::uint32_t m_show_calender = 0;
constexpr std::uint32_t m_set_date = m_show_calender + 1;

CalendarButton::CalendarButton(DateBox* datebox)
    : BButton("calenderbutton", "",
              std::make_unique<BMessage>(m_show_calender)),
      date_box_(datebox) {
  float width = 0.0F;
  float height = 0.0F;
  date_box_->GetPreferredSize(&width, &height);
  const gfx::Size size{.w = height - 2, .h = height};
  SetExplicitSize(size);

  update_icon();
}

void CalendarButton::AttachedToWindow() {
  BButton::AttachedToWindow();
  SetTarget(this);
}

void CalendarButton::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case m_show_calender: {
      show_pop_up_calendar();
      break;
    }
    case m_set_date: {
      const int32 day = msg->GetInt32("day", 1);
      const int32 month = msg->GetInt32("month", 1);
      const int32 year = msg->GetInt32("year", 1970);
      std::string date;

      struct tm thedate = {};
      thedate.tm_year = year - 1900;
      thedate.tm_mon = month - 1;
      thedate.tm_mday = day;
      thedate.tm_isdst = -1;
      Locale::date_to_string(mktime(&thedate), date);

      date_box_->SetText(date);
      std::ignore = date_box_->Invoke();
      date_box_->validate();

      update_icon();
      break;
    }
    default: {
      BButton::MessageReceived(msg);
    }
  }
}

void CalendarButton::Draw(DrawContext& context) {
  BButton::Draw(context);

  FontHeight fh{};
  GetFontHeight(&fh);
  const float font_height = floorf(fh.ascent + fh.descent + fh.leading);
  // Haiku's BRect(0, 0, fontHeight - 2, fontHeight), centered on the button
  const gfx::Rect bounds = Bounds();
  const gfx::Size size{.w = font_height - 1, .h = font_height + 1};
  const gfx::Rect rect = gfx::Rect::FromSize(
      gfx::Point{.x = floorf(bounds.x0 + ((bounds.Width() - size.w) / 2)),
                 .y = floorf(bounds.y0 + ((bounds.Height() - size.h) / 2))},
      size);
  draw_icon(context, rect);
}

void CalendarButton::draw_icon(DrawContext& context, gfx::Rect rect) {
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
  font.SetSize(font.Size() * 0.7F);
  DrawContext day_context{.canvas = context.canvas,
                          .caps = context.caps,
                          .palette = context.palette,
                          .text = context.text,
                          .scale = context.scale,
                          .font = &font};

  const float date_width = font.StringWidth(day_);
  Look().DrawLabel(
      day_context, day_, background, {},
      gfx::Point{.x = rect.x0 + ceilf((rect.Width() / 2) - (date_width / 2)),
                 .y = rect.y0 + ceilf(rect.Height() - 1 - (rect.Height() / 8))},
      &high);
}

void CalendarButton::update_icon() {
  const time_t now = time(nullptr);
  struct tm date = {};
#if defined(_WIN32)
  localtime_s(&date, &now);
#else
  localtime_r(&now, &date);
#endif
  day_ = std::to_string(date.tm_mday);

  Invalidate();
}

void CalendarButton::show_pop_up_calendar() {
  if (calendar_window_.IsValid()) {
    BMessage activate(kSetProperty);
    std::ignore = activate.AddSpecifier("Active");
    std::ignore = activate.AddBool("data", true);

    if (calendar_window_.SendMessage(activate).has_value()) {
      return;
    }
  }

  const time_t date = date_box_->get_date();
  auto invocation_message = std::make_unique<BMessage>(m_set_date);

  // Get the center of the BButton
  const gfx::Rect button_rect(Bounds());
  gfx::Point where = button_rect.LeftTop();
  where.x += button_rect.Width() / 2;
  where.y += button_rect.Height() / 2;
  where = ConvertToScreen(where);

  auto window = std::make_unique<CalendarMenuWindow>(this, where);
  window->set_date(date);
  window->set_invocation_message(std::move(invocation_message));
  window->Show();
  window->MoveOnScreen(BMoveOnScreenFlag::MoveIfPartiallyOffscreen);
  // NewGUI: the window runs on its own thread
  if (auto messenger = BLooper::Run(std::move(window)); messenger.has_value()) {
    calendar_window_ = *messenger;
  }
}

}  // namespace capitalbe_app
