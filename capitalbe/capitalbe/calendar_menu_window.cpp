/*
 * Copyight 2017 Akshay Agarwal, agarwal.akshay.akshay8@gmail.com
 * Copyright 2008 Karsten Heimrich, host.haiku@gmx.de. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#include <capitalbe/calendar_menu_window.hpp>

#include <capitalbe/calendar_view.hpp>
#include <capitalbe/port_support.hpp>

#include <libngui/AppDefs.hpp>
#include <libngui/Button.hpp>
#include <libngui/ControlLook.hpp>
#include <libngui/Font.hpp>
#include <libngui/GridLayout.hpp>
#include <libngui/Handler.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/Message.hpp>
#include <libngui/Palette.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextSystem.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Canvas.hpp>
#include <libngui/gfx/Color.hpp>
#include <libngui/gfx/Point.hpp>
#include <libngui/gfx/Rect.hpp>
#include <libngui/gfx/Size.hpp>

#include <ctime>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

using namespace ngui;

namespace capitalbe_app {

//  #pragma mark - FlatButton

class FlatButton : public BButton {
 public:
  FlatButton(const std::string& label, uint32 what)
      : BButton(label, std::make_unique<BMessage>(what)) {}

  void Draw(DrawContext& context) override;
};

void FlatButton::Draw(DrawContext& context) {
  const gfx::Rect update_rect = Bounds();
  const gfx::Color background =
      context.palette.Get(BColorWhich::PanelBackground);
  const gfx::Color high_color = context.palette.Get(BColorWhich::ControlText);

  context.canvas.FillRect(update_rect, gfx::Paint{.color = background});

  FontHeight fh{};
  GetFontHeight(&fh);

  const std::string& label = Label();
  const float string_width = StringWidth(label);
  const float x = (update_rect.x1 - string_width) / 2.0F;
  const float label_y =
      update_rect.y0 +
      ((update_rect.Height() - fh.ascent - fh.descent) / 2.0F) + fh.ascent;

  Look().DrawLabel(context, label, background, {},
                   gfx::Point{.x = x, .y = label_y}, &high_color);

  if (IsFocus()) {
    context.canvas.StrokeRect(update_rect,
                              gfx::Paint{.color = context.palette.Get(
                                             BColorWhich::KeyboardNavigation)});
  }
}

//  #pragma mark - CalendarMenuWindow

CalendarMenuWindow::CalendarMenuWindow(BHandler* handler, gfx::Point where)
    : BWindow(gfx::Rect{.x0 = 0.0, .y0 = 0.0, .x1 = 101.0, .y1 = 131.0}, "",
              BWindowLook::Bordered, BWindowFeel::FloatingAll,
              BWindowFlag::AutoUpdateSizeLimits | BWindowFlag::NotZoomable),

      handler_(handler),
      invocation_message_(nullptr) {
  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE
  AddShortcut(keys::kEscape, BModifier::NoCommand,
              std::make_unique<BMessage>(kQuitRequested));
  AddShortcut('W', BModifier::Command,
              std::make_unique<BMessage>(kQuitRequested));

  auto year_label = std::make_unique<BStringView>("year", "");
  year_label_ = year_label.get();
  auto month_label = std::make_unique<BStringView>("month", "");
  month_label_ = month_label.get();

  auto calendar_view = std::make_unique<CalendarView>("calendar");
  calendar_view_ = calendar_view.get();
  calendar_view_->set_invocation_message(
      std::make_unique<BMessage>(invokation_message));

  float width = 0.0F;
  float height = 0.0F;
  month_label_->GetPreferredSize(&width, &height);

  BGridLayout* grid_layout = nullptr;
  BLayoutBuilder::Group<>(this, BOrientation::Vertical, 5.0)
      .SetInsets(5.0, 5.0, 5.0, 5.0)
      .AddGrid(5.0, 5.0)
      .GetLayout(&grid_layout)
      .Add(setup_button("-", month_down_message, height), 0, 0)
      .Add(std::move(month_label), 1, 0)
      .Add(setup_button("+", month_up_message, height), 2, 0)
      .AddGlue(3, 0)
      .Add(setup_button("-", year_down_message, height), 4, 0)
      .Add(std::move(year_label), 5, 0)
      .Add(setup_button("+", year_up_message, height), 6, 0)
      .SetInsets(5.0, 0.0, 5.0, 0.0)
      .End()
      .Add(std::move(calendar_view));
  grid_layout->SetMinColumnWidth(1, BFont::Plain().StringWidth("September"));

  // Moves the bottom left corner of the window to "where"
  const gfx::Size size = GetLayout()->PreferredSize();
  where.y -= size.h;
  MoveTo(where);
}

CalendarMenuWindow::~CalendarMenuWindow() { set_invocation_message(nullptr); }

void CalendarMenuWindow::Show() {
  calendar_view_->MakeFocus(true);
  BWindow::Show();
}

void CalendarMenuWindow::WindowActivated(bool active) {
  // NewGUI port: there is no mouse_mode(); the window closes when it loses
  // the focus, once it had it (Haiku's handling of focus follows mouse)
  if (active) {
    suppress_first_close_ = false;
    return;
  }

  if (!suppress_first_close_) {
    std::ignore = PostMessage(kQuitRequested);
  }
}

void CalendarMenuWindow::MessageReceived(BMessage* message) {
  switch (message->what) {
    case invokation_message: {
      const int32 day = message->GetInt32("day", 1);
      const int32 month = message->GetInt32("month", 1);
      const int32 year = message->GetInt32("year", 1970);
      update_date(year, month, day);

      if (invocation_message_ != nullptr) {
        BMessage invocation(*invocation_message_);
        std::ignore = invocation.AddInt32("day", day);
        std::ignore = invocation.AddInt32("month", month);
        std::ignore = invocation.AddInt32("year", year);
        std::ignore = handler_.SendMessage(invocation);
      }

      // NewGUI port: Haiku waited here 0.2 s, so that the MouseUp did
      // not reach the window underneath (Haiku ticket 19861).

      std::ignore = PostMessage(kQuitRequested);
      break;
    }

    case month_down_message:
    case month_up_message: {
      int32 year = calendar_view_->year();
      int32 month = calendar_view_->month() +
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
      BWindow::MessageReceived(message);
      break;
  }
}

void CalendarMenuWindow::set_invocation_message(
    std::unique_ptr<BMessage> message) {
  invocation_message_ = std::move(message);
}

void CalendarMenuWindow::set_date(time_t date) {
  calendar_view_->set_date(date);
  update_date(calendar_view_->year(), calendar_view_->month(),
              calendar_view_->day());
}

void CalendarMenuWindow::update_date(int32 year, int32 month, int32 day) {
  if (!calendar_view_->set_date(year, month, day)) {
    return;
  }

  year_label_->SetText(std::to_string(year));
  month_label_->SetText(CalendarView::month_name(month));
}

std::unique_ptr<BButton> CalendarMenuWindow::setup_button(const char* label,
                                                          uint32 what,
                                                          float height) {
  auto button = std::make_unique<FlatButton>(label, what);
  button->SetExplicitMinSize(gfx::Size{.w = height, .h = height});

  return button;
}

}  // namespace capitalbe_app
