/*
 * Copyight 2017 Akshay Agarwal, agarwal.akshay.akshay8@gmail.com
 * Copyright 2008 Karsten Heimrich, host.haiku@gmx.de. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#include <capitalbe/calendar_menu_window.hpp>

#include <capitalbe/calendar_view.hpp>

#include <libngui/app_defs.hpp>
#include <libngui/gfx/canvas.hpp>
#include <libngui/gfx/color.hpp>
#include <libngui/gfx/point.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/gfx/size.hpp>
#include <libngui/handler.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/layout/grid_layout.hpp>
#include <libngui/layout/layout_builder.hpp>
#include <libngui/look/control_look.hpp>
#include <libngui/look/palette.hpp>
#include <libngui/message.hpp>
#include <libngui/text/font.hpp>
#include <libngui/text/text_system.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/window.hpp>

#include <cstdint>
#include <ctime>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

using namespace ngui;

namespace capitalbe_app {

//  #pragma mark - FlatButton

class FlatButton : public widgets::Button {
 public:
  FlatButton(const std::string& label, std::uint32_t what)
      : widgets::Button(label, std::make_unique<Message>(what)) {}

  void draw(look::DrawContext& context) override;
};

void FlatButton::draw(look::DrawContext& context) {
  const gfx::Rect update_rect = bounds();
  const gfx::Color background =
      context.palette.get(look::ColorRole::panel_background);
  const gfx::Color high_color =
      context.palette.get(look::ColorRole::control_text);

  context.canvas.fill_rect(update_rect, gfx::Paint{.color = background});

  text::FontHeight fh{};
  get_font_height(&fh);

  const std::string& text = label();
  const float text_width = string_width(text);
  const float x = (update_rect.x1 - text_width) / 2.0F;
  const float label_y =
      update_rect.y0 +
      ((update_rect.height() - fh.ascent - fh.descent) / 2.0F) + fh.ascent;

  look().draw_label(context, text, background, {}, gfx::Point{x, label_y},
                    &high_color);

  if (is_focus()) {
    context.canvas.stroke_rect(
        update_rect, gfx::Paint{.color = context.palette.get(
                                    look::ColorRole::keyboard_navigation)});
  }
}

//  #pragma mark - CalendarMenuWindow

CalendarMenuWindow::CalendarMenuWindow(Handler* handler, gfx::Point where)
    : Window(gfx::Rect{0.0, 0.0, 101.0, 131.0}, "", WindowLook::bordered,
             WindowFeel::floating_all,
             WindowFlag::auto_update_size_limits | WindowFlag::not_zoomable),

      handler_(handler),
      invocation_message_(nullptr) {
  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE
  add_shortcut(keys::escape, Modifier::no_command,
               std::make_unique<Message>(msg_quit_requested));
  add_shortcut('W', Modifier::command,
               std::make_unique<Message>(msg_quit_requested));

  auto year_label = std::make_unique<widgets::Label>("year", "");
  year_label_ = year_label.get();
  auto month_label = std::make_unique<widgets::Label>("month", "");
  month_label_ = month_label.get();

  auto calendar_view = std::make_unique<CalendarView>("calendar");
  calendar_view_ = calendar_view.get();
  calendar_view_->set_invocation_message(
      std::make_unique<Message>(invokation_message));

  float width = 0.0F;
  float height = 0.0F;
  month_label_->get_preferred_size(&width, &height);

  layout::GridLayout* grid_layout = nullptr;
  layout::builder::Group<>(this, layout::Orientation::vertical, 5.0)
      .set_insets(5.0, 5.0, 5.0, 5.0)
      .add_grid(5.0, 5.0)
      .get_layout(&grid_layout)
      .add(setup_button("-", month_down_message, height), 0, 0)
      .add(std::move(month_label), 1, 0)
      .add(setup_button("+", month_up_message, height), 2, 0)
      .add_glue(3, 0)
      .add(setup_button("-", year_down_message, height), 4, 0)
      .add(std::move(year_label), 5, 0)
      .add(setup_button("+", year_up_message, height), 6, 0)
      .set_insets(5.0, 0.0, 5.0, 0.0)
      .end()
      .add(std::move(calendar_view));
  grid_layout->set_min_column_width(
      1, text::Font::plain().string_width("September"));

  // Moves the bottom left corner of the window to "where"
  const gfx::Size size = get_layout()->preferred_size();
  where.y -= size.h;
  move_to(where);
}

CalendarMenuWindow::~CalendarMenuWindow() { set_invocation_message(nullptr); }

void CalendarMenuWindow::show() {
  calendar_view_->make_focus(true);
  Window::show();
}

void CalendarMenuWindow::window_activated(bool active) {
  // NewGUI port: there is no mouse_mode(); the window closes when it loses
  // the focus, once it had it (Haiku's handling of focus follows mouse)
  if (active) {
    suppress_first_close_ = false;
    return;
  }

  if (!suppress_first_close_) {
    std::ignore = post_message(msg_quit_requested);
  }
}

void CalendarMenuWindow::message_received(Message* message) {
  switch (message->what) {
    case invokation_message: {
      const std::int32_t day = message->get_int32("day", 1);
      const std::int32_t month = message->get_int32("month", 1);
      const std::int32_t year = message->get_int32("year", 1970);
      update_date(year, month, day);

      if (invocation_message_ != nullptr) {
        Message invocation(*invocation_message_);
        std::ignore = invocation.add_int32("day", day);
        std::ignore = invocation.add_int32("month", month);
        std::ignore = invocation.add_int32("year", year);
        std::ignore = handler_.send_message(invocation);
      }

      // NewGUI port: Haiku waited here 0.2 s, so that the MouseUp did
      // not reach the window underneath (Haiku ticket 19861).

      std::ignore = post_message(msg_quit_requested);
      break;
    }

    case month_down_message:
    case month_up_message: {
      std::int32_t year = calendar_view_->year();
      std::int32_t month = calendar_view_->month() +
                           (month_down_message == message->what ? -1 : 1);
      if (month < 1) {
        month = 12;
        year--;
      } else if (month > 12) {
        month = 1;
        year++;
      }
      calendar_view_->set_year(year);
      calendar_view_->set_month(month);
      update_date(calendar_view_->year(), calendar_view_->month(),
                  calendar_view_->day());
      break;
    }

    case year_down_message:
    case year_up_message: {
      calendar_view_->set_year(calendar_view_->year() +
                               (year_down_message == message->what ? -1 : 1));
      update_date(calendar_view_->year(), calendar_view_->month(),
                  calendar_view_->day());
      break;
    }

    default:
      Window::message_received(message);
      break;
  }
}

void CalendarMenuWindow::set_invocation_message(
    std::unique_ptr<Message> message) {
  invocation_message_ = std::move(message);
}

void CalendarMenuWindow::set_date(time_t date) {
  calendar_view_->set_date(date);
  update_date(calendar_view_->year(), calendar_view_->month(),
              calendar_view_->day());
}

void CalendarMenuWindow::update_date(std::int32_t year, std::int32_t month,
                                     std::int32_t day) {
  if (!calendar_view_->set_date(year, month, day)) {
    return;
  }

  year_label_->set_text(std::to_string(year));
  month_label_->set_text(CalendarView::month_name(month));
}

std::unique_ptr<widgets::Button> CalendarMenuWindow::setup_button(
    const char* label, std::uint32_t what, float height) {
  auto button = std::make_unique<FlatButton>(label, what);
  button->set_explicit_min_size(gfx::Size{height, height});

  return button;
}

}  // namespace capitalbe_app
