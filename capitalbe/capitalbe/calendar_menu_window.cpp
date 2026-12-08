/*
 * Copyight 2017 Akshay Agarwal, agarwal.akshay.akshay8@gmail.com
 * Copyright 2008 Karsten Heimrich, host.haiku@gmx.de. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#include <capitalbe/calendar_menu_window.hpp>
#include <capitalbe/calendar_view.hpp>

#include <ngui/AppDefs.h>
#include <ngui/Button.h>
#include <ngui/ControlLook.h>
#include <ngui/Font.h>
#include <ngui/GridLayout.h>
#include <ngui/InterfaceDefs.h>
#include <ngui/LayoutBuilder.h>
#include <ngui/Message.h>
#include <ngui/Palette.h>
#include <ngui/StringView.h>
#include <ngui/gfx/Canvas.h>

#include <string>

using namespace ngui;

//  #pragma mark - FlatButton

class FlatButton : public BButton {
 public:
  FlatButton(const std::string& label, uint32 what)
      : BButton(label, std::make_unique<BMessage>(what)) {}
  virtual ~FlatButton() {}

  virtual void Draw(DrawContext& context) override;
};

void FlatButton::Draw(DrawContext& context) {
  gfx::Rect updateRect = Bounds();
  const gfx::Color background =
      context.palette.Get(BColorWhich::PanelBackground);
  const gfx::Color highColor = context.palette.Get(BColorWhich::ControlText);

  context.canvas.FillRect(updateRect, gfx::Paint{.color = background});

  FontHeight fh;
  GetFontHeight(&fh);

  const std::string& label = Label();
  const float stringWidth = StringWidth(label);
  const float x = (updateRect.x1 - stringWidth) / 2.0f;
  const float labelY = updateRect.y0 +
                       ((updateRect.Height() - fh.ascent - fh.descent) / 2.0f) +
                       fh.ascent;

  Look().DrawLabel(context, label, background, {}, gfx::Point{x, labelY},
                   &highColor);

  if (IsFocus()) {
    context.canvas.StrokeRect(updateRect,
                              gfx::Paint{.color = context.palette.Get(
                                             BColorWhich::KeyboardNavigation)});
  }
}

//  #pragma mark - CalendarMenuWindow

CalendarMenuWindow::CalendarMenuWindow(BHandler* handler, gfx::Point where)
    : BWindow(gfx::Rect{0.0, 0.0, 101.0, 131.0}, "", BWindowLook::Bordered,
              BWindowFeel::FloatingAll,
              BWindowFlag::AutoUpdateSizeLimits | BWindowFlag::NotZoomable),
      fYearLabel(NULL),
      fMonthLabel(NULL),
      fCalendarView(NULL),
      fHandler(handler),
      fInvocationMessage(nullptr),
      fSuppressFirstClose(true) {
  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE
  AddShortcut(keys::kEscape, BModifier::NoCommand,
              std::make_unique<BMessage>(kQuitRequested));
  AddShortcut('W', BModifier::Command,
              std::make_unique<BMessage>(kQuitRequested));

  auto yearLabel = std::make_unique<BStringView>("year", "");
  fYearLabel = yearLabel.get();
  auto monthLabel = std::make_unique<BStringView>("month", "");
  fMonthLabel = monthLabel.get();

  auto calendarView = std::make_unique<CalendarView>("calendar");
  fCalendarView = calendarView.get();
  fCalendarView->SetInvocationMessage(
      std::make_unique<BMessage>(kInvokationMessage));

  float width, height;
  fMonthLabel->GetPreferredSize(&width, &height);

  BGridLayout* gridLayout;
  BLayoutBuilder::Group<>(this, BOrientation::Vertical, 5.0)
      .SetInsets(5.0, 5.0, 5.0, 5.0)
      .AddGrid(5.0, 5.0)
      .GetLayout(&gridLayout)
      .Add(_SetupButton("-", kMonthDownMessage, height), 0, 0)
      .Add(std::move(monthLabel), 1, 0)
      .Add(_SetupButton("+", kMonthUpMessage, height), 2, 0)
      .AddGlue(3, 0)
      .Add(_SetupButton("-", kYearDownMessage, height), 4, 0)
      .Add(std::move(yearLabel), 5, 0)
      .Add(_SetupButton("+", kYearUpMessage, height), 6, 0)
      .SetInsets(5.0, 0.0, 5.0, 0.0)
      .End()
      .Add(std::move(calendarView));
  gridLayout->SetMinColumnWidth(1, BFont::Plain().StringWidth("September"));

  // Moves the bottom left corner of the window to "where"
  gfx::Size size = GetLayout()->PreferredSize();
  where.y -= size.h;
  MoveTo(where);
}

CalendarMenuWindow::~CalendarMenuWindow() { SetInvocationMessage(nullptr); }

void CalendarMenuWindow::Show() {
  fCalendarView->MakeFocus(true);
  BWindow::Show();
}

void CalendarMenuWindow::WindowActivated(bool active) {
  // NewGUI port: there is no mouse_mode(); the window closes when it loses
  // the focus, once it had it (Haiku's handling of focus follows mouse)
  if (active) {
    fSuppressFirstClose = false;
    return;
  }

  if (!fSuppressFirstClose) {
    (void)PostMessage(kQuitRequested);
  }
}

void CalendarMenuWindow::MessageReceived(BMessage* message) {
  switch (message->what) {
    case kInvokationMessage: {
      int32 day = message->GetInt32("day", 1);
      int32 month = message->GetInt32("month", 1);
      int32 year = message->GetInt32("year", 1970);
      _UpdateDate(year, month, day);

      if (fInvocationMessage != nullptr) {
        BMessage invocation(*fInvocationMessage);
        (void)invocation.AddInt32("day", day);
        (void)invocation.AddInt32("month", month);
        (void)invocation.AddInt32("year", year);
        (void)fHandler.SendMessage(invocation);
      }

      // NewGUI port: Haiku waited here 0.2 s, so that the MouseUp did
      // not reach the window underneath (Haiku ticket 19861).

      (void)PostMessage(kQuitRequested);
      break;
    }

    case kMonthDownMessage:
    case kMonthUpMessage: {
      int32 year = fCalendarView->Year();
      int32 month = fCalendarView->Month() +
                    (kMonthDownMessage == message->what ? -1 : 1);
      if (month < 1) {
        month = 12;
        year--;
      } else if (month > 12) {
        month = 1;
        year++;
      }
      fCalendarView->SetYear(year);
      fCalendarView->SetMonth(month);
      _UpdateDate(fCalendarView->Year(), fCalendarView->Month(),
                  fCalendarView->Day());
      break;
    }

    case kYearDownMessage:
    case kYearUpMessage: {
      fCalendarView->SetYear(fCalendarView->Year() +
                             (kYearDownMessage == message->what ? -1 : 1));
      _UpdateDate(fCalendarView->Year(), fCalendarView->Month(),
                  fCalendarView->Day());
      break;
    }

    default:
      BWindow::MessageReceived(message);
      break;
  }
}

void CalendarMenuWindow::SetInvocationMessage(
    std::unique_ptr<BMessage> message) {
  fInvocationMessage = std::move(message);
}

void CalendarMenuWindow::SetDate(time_t date) {
  fCalendarView->SetDate(date);
  _UpdateDate(fCalendarView->Year(), fCalendarView->Month(),
              fCalendarView->Day());
}

void CalendarMenuWindow::_UpdateDate(int32 year, int32 month, int32 day) {
  if (!fCalendarView->SetDate(year, month, day)) {
    return;
  }

  fYearLabel->SetText(std::to_string(year));
  fMonthLabel->SetText(CalendarView::MonthName(month));
}

std::unique_ptr<BButton> CalendarMenuWindow::_SetupButton(const char* label,
                                                          uint32 what,
                                                          float height) {
  auto button = std::make_unique<FlatButton>(label, what);
  button->SetExplicitMinSize(gfx::Size{height, height});

  return button;
}
