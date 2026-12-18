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

#include <libngui/app_defs.hpp>
#include <libngui/gfx/canvas.hpp>
#include <libngui/gfx/color.hpp>
#include <libngui/gfx/point.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/gfx/size.hpp>
#include <libngui/look/control_look.hpp>
#include <libngui/look/palette.hpp>
#include <libngui/looper.hpp>
#include <libngui/message.hpp>
#include <libngui/text/font.hpp>
#include <libngui/text/text_system.hpp>
#include <libngui/window.hpp>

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
    : widgets::Button("calenderbutton", "",
                      std::make_unique<Message>(m_show_calender)),
      date_box_(datebox) {
  float width = 0.0F;
  float height = 0.0F;
  date_box_->get_preferred_size(&width, &height);
  const gfx::Size size{height - 2, height};
  set_explicit_size(size);

  update_icon();
}

void CalendarButton::attached_to_window() {
  widgets::Button::attached_to_window();
  std::ignore = set_target(this);
}

void CalendarButton::message_received(Message* msg) {
  switch (msg->what) {
    case m_show_calender: {
      show_pop_up_calendar();
      break;
    }
    case m_set_date: {
      const std::int32_t day = msg->get_int32("day", 1);
      const std::int32_t month = msg->get_int32("month", 1);
      const std::int32_t year = msg->get_int32("year", 1970);
      std::string date;

      struct tm thedate = {};
      thedate.tm_year = year - 1900;
      thedate.tm_mon = month - 1;
      thedate.tm_mday = day;
      thedate.tm_isdst = -1;
      Locale::date_to_string(mktime(&thedate), date);

      date_box_->set_text(date);
      std::ignore = date_box_->invoke();
      date_box_->validate();

      update_icon();
      break;
    }
    default: {
      widgets::Button::message_received(msg);
    }
  }
}

void CalendarButton::draw(look::DrawContext& context) {
  widgets::Button::draw(context);

  const text::FontHeight fh = font_height();
  const float font_height = floorf(fh.ascent + fh.descent + fh.leading);
  // Haiku's BRect(0, 0, fontHeight - 2, fontHeight), centered on the button
  const gfx::Rect button = bounds();
  const gfx::Size size{font_height - 1, font_height + 1};
  const gfx::Rect rect = gfx::Rect::from_size(
      gfx::Point{floorf(button.x0 + ((button.width() - size.w) / 2)),
                 floorf(button.y0 + ((button.height() - size.h) / 2))},
      size);
  draw_icon(context, rect);
}

void CalendarButton::draw_icon(look::DrawContext& context, gfx::Rect rect) {
  // NewGUI port: drawn over the button instead of into a bitmap
  const gfx::Color background =
      context.palette.get(look::ColorRole::panel_background);
  const gfx::Color high = context.palette.get(look::ColorRole::control_text);
  gfx::Canvas& canvas = context.canvas;

  canvas.fill_rect(rect, gfx::Paint{.color = background});
  canvas.stroke_rect(rect, gfx::Paint{.color = high, .stroke_width = 1.0});

  gfx::Rect top = rect;
  top.y1 = top.y0 + ceilf(rect.height() / 3);
  canvas.fill_rect(top, gfx::Paint{.color = high});

  text::Font font(text::Font::plain());
  font.set_size(font.size() * 0.7F);
  look::DrawContext day_context{.canvas = context.canvas,
                                .caps = context.caps,
                                .palette = context.palette,
                                .text = context.text,
                                .scale = context.scale,
                                .font = &font};

  const float date_width = font.string_width(day_);
  look().draw_label(
      day_context, day_, background, {},
      gfx::Point{rect.x0 + ceilf((rect.width() / 2) - (date_width / 2)),
                 rect.y0 + ceilf(rect.height() - 1 - (rect.height() / 8))},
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

  invalidate();
}

void CalendarButton::show_pop_up_calendar() {
  if (calendar_window_.is_valid()) {
    Message activate(msg_set_property);
    std::ignore = activate.add_specifier("Active");
    std::ignore = activate.add_bool("data", true);

    if (calendar_window_.send_message(activate).has_value()) {
      return;
    }
  }

  const time_t date = date_box_->get_date();
  auto invocation_message = std::make_unique<Message>(m_set_date);

  // Get the center of the button
  const gfx::Rect button_rect(bounds());
  gfx::Point where = button_rect.left_top();
  where.x += button_rect.width() / 2;
  where.y += button_rect.height() / 2;
  where = convert_to_screen(where);

  auto window = std::make_unique<CalendarMenuWindow>(this, where);
  window->set_date(date);
  window->set_invocation_message(std::move(invocation_message));
  window->show();
  window->move_on_screen(MoveOnScreenFlag::move_if_partially_offscreen);
  // NewGUI: the window runs on its own thread
  if (auto messenger = Looper::run(std::move(window)); messenger.has_value()) {
    calendar_window_ = *messenger;
  }
}

}  // namespace capitalbe_app
