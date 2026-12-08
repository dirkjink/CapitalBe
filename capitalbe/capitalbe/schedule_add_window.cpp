/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  bitigchi (Emir Sari)
 *  dospuntos (Johan Wagenheim)
 *  humdinger (Joachim Seemer)
 *  raefaldhia (Raefaldhi Amartya Junior)
 */
#include <capitalbe/schedule_add_window.hpp>

#include <ngui/AppDefs.h>
#include <ngui/Box.h>
#include <ngui/Button.h>
#include <ngui/Catalog.h>
#include <ngui/Font.h>
#include <ngui/InterfaceDefs.h>
#include <ngui/LayoutBuilder.h>
#include <ngui/MenuBar.h>
#include <ngui/MenuField.h>
#include <ngui/MenuItem.h>
#include <ngui/SeparatorView.h>
#include <ngui/StringView.h>
#include <ngui/TextControl.h>
#include <stdlib.h>

#include <memory>
#include <string>

#include <capitalbe/calendar_button.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/date_box.hpp>
#include <capitalbe/help.hpp>
#include <capitalbe/num_box.hpp>
#include <capitalbe/scheduled_executor.hpp>
#include <capitalbe/scheduled_trans_data.hpp>

using namespace ngui;

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "ScheduleAddWindow"

enum {
  M_SCHEDULED_MONTHLY = 'schm',
  M_SCHEDULED_WEEKLY,
  M_SCHEDULED_QUARTERLY,
  M_SCHEDULED_ANNUALLY,
  M_DATE_CHANGED,
  M_COUNT_CHANGED,
  M_REPEAT_ALWAYS,
  M_REPEAT_LIMITED,
  M_SCHEDULE_TRANSACTION
};

ScheduleAddWindow::ScheduleAddWindow(const gfx::Rect& frame,
                                     const TransactionData& data)
    : BWindow(frame, B_TRANSLATE("Schedule transaction"), BWindowLook::Titled,
              BWindowFeel::ModalApp,
              BWindowFlag::NotZoomable | BWindowFlag::AutoUpdateSizeLimits),
      fTransData(data) {
  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE; there is no B_NOT_MINIMIZABLE
  AddShortcut(keys::kEscape, BModifier::NoCommand,
              std::make_unique<BMessage>(kQuitRequested));
  AddShortcut('W', BModifier::Command,
              std::make_unique<BMessage>(kQuitRequested));

  const BFont plainFont = BFont::Plain();

  // NewGUI port: the text controls show only their text views; the layout
  // item of each takes the control (TakeView())
  auto textItem = [](std::unique_ptr<BTextControl> control) {
    auto item = control->CreateTextViewLayoutItem();
    (void)item->TakeView(std::move(control));
    return item;
  };

  // Payee
  auto payeeLabel = std::make_unique<BStringView>(
      "payeelabel", B_TRANSLATE_CONTEXT("Payee", "CommonTerms"));
  payeeLabel->SetExplicitMaxSize(gfx::Size{kSizeUnlimited, kSizeUnset});
  payeeLabel->SetExplicitMinSize(
      gfx::Size{plainFont.StringWidth("anAveragelyLongPayee"), kSizeUnset});
  auto payee =
      std::make_unique<BTextControl>("payee", "", data.Payee(), nullptr);
  payee->SetEnabled(false);

  // Amount
  auto amountLabel = std::make_unique<BStringView>(
      "amountlabel", B_TRANSLATE_CONTEXT("Amount", "CommonTerms"));
  amountLabel->SetExplicitSize(
      gfx::Size{plainFont.StringWidth("$10,000,000,000.00"), kSizeUnset});
  std::string temp;
  gCurrentLocale.CurrencyToString(data.Amount().AbsoluteValue(), temp);
  auto amount = std::make_unique<BTextControl>("amount", "", temp, nullptr);
  amount->SetEnabled(false);

  // Category
  auto categoryLabel = std::make_unique<BStringView>(
      "categorylabel", B_TRANSLATE_CONTEXT("Category", "CommonTerms"));
  categoryLabel->SetExplicitSize(
      gfx::Size{plainFont.StringWidth("aLongCategoryName"), kSizeUnset});
  std::string label;
  if (data.CountCategories() > 1) {
    label += B_TRANSLATE_ALL("Split", "CommonTerms",
                             "The noun 'split', as in 'a split-category'");
  } else {
    label += data.NameAt(0);
  }

  auto category =
      std::make_unique<BTextControl>("category", "", label, nullptr);
  category->SetEnabled(false);

  // Memo
  auto memoLabel = std::make_unique<BStringView>(
      "memolabel", B_TRANSLATE_CONTEXT("Memo", "CommonTerms"));
  memoLabel->SetExplicitMaxSize(gfx::Size{kSizeUnlimited, kSizeUnset});
  memoLabel->SetExplicitMinSize(
      gfx::Size{plainFont.StringWidth("$10,000,000,000.00"), kSizeUnset});
  auto memo = std::make_unique<BTextControl>("memo", "", data.Memo(), nullptr);
  memo->SetEnabled(false);

  auto intervalMenu = std::make_unique<BMenu>("Frequency");
  fIntervalMenu = intervalMenu.get();
  fIntervalMenu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Weekly"), std::make_unique<BMessage>(M_SCHEDULED_WEEKLY)));
  fIntervalMenu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Monthly"), std::make_unique<BMessage>(M_SCHEDULED_MONTHLY)));
  fIntervalMenu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Quarterly"),
      std::make_unique<BMessage>(M_SCHEDULED_QUARTERLY)));
  fIntervalMenu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Annually"),
      std::make_unique<BMessage>(M_SCHEDULED_ANNUALLY)));
  fIntervalMenu->ItemAt(1)->SetMarked(true);
  fIntervalMenu->SetLabelFromMarked(true);

  auto intervalfield = std::make_unique<BMenuField>(
      "intervalfield", B_TRANSLATE("Frequency:"), std::move(intervalMenu));

  auto startLabel = std::make_unique<BStringView>(
      "startlabel", B_TRANSLATE("Starting date:"));
  startLabel->SetExplicitMinSize(gfx::Size{
      plainFont.StringWidth(B_TRANSLATE("Starting date:")) + 10, kSizeUnset});
  auto startDate = std::make_unique<DateBox>(
      "startdate", nullptr, "", std::make_unique<BMessage>(M_DATE_CHANGED));
  fStartDate = startDate.get();
  fStartDate->UseTabFiltering(false);
  gDefaultLocale.DateToString(data.Date(), temp);
  fStartDate->SetText(temp);
  fStartDate->SetDate(data.Date());

  auto calendarButton = std::make_unique<CalendarButton>(fStartDate);

  auto repeatAlways = std::make_unique<BRadioButton>(
      "inftimes", B_TRANSLATE("Indefinitely"),
      std::make_unique<BMessage>(M_REPEAT_ALWAYS));
  fRepeatAlways = repeatAlways.get();
  fRepeatAlways->SetValue(kControlOn);

  auto repeatLimited = std::make_unique<BRadioButton>(
      "limitedtimes", " ", std::make_unique<BMessage>(M_REPEAT_LIMITED));
  fRepeatLimited = repeatLimited.get();

  auto repeatCount =
      std::make_unique<NumBox>("repeatcount", nullptr, "999",
                               std::make_unique<BMessage>(M_COUNT_CHANGED));
  fRepeatCount = repeatCount.get();
  fRepeatCount->UseTabFiltering(false);
  fRepeatCount->SetEnabled(false);
  temp = " ";
  temp += B_TRANSLATE("times");
  auto timesLabel = std::make_unique<BStringView>("timeslabel", temp);
  timesLabel->SetExplicitMaxSize(gfx::Size{kSizeUnlimited, kSizeUnset});
  auto repeatLabel =
      std::make_unique<BStringView>("repeatlabel", B_TRANSLATE("Repeat:"));
  repeatLabel->SetExplicitMaxSize(gfx::Size{kSizeUnlimited, kSizeUnset});
  auto dummy = std::make_unique<BStringView>(
      "dummy", "");  // used to align "Repeat" label
  dummy->SetExplicitMaxSize(gfx::Size{kSizeUnlimited, kSizeUnset});

  auto okButton = std::make_unique<BButton>(
      "okbutton", B_TRANSLATE("OK"),
      std::make_unique<BMessage>(M_SCHEDULE_TRANSACTION));
  okButton->MakeDefault(true);

  auto cancelButton =
      std::make_unique<BButton>("cancelbutton", B_TRANSLATE("Cancel"),
                                std::make_unique<BMessage>(kQuitRequested));

  auto helpButton = std::make_unique<HelpButton>("menus.html", "#schedule");

  auto calendarStartWidget =
      std::make_unique<BView>("calendarstartwidget", BViewFlag::WillDraw);
  BLayoutBuilder::Group<>(calendarStartWidget.get(), BOrientation::Horizontal,
                          -2)
      .Add(textItem(std::move(startDate)))
      .Add(std::move(calendarButton));

  BLayoutBuilder::Group<>(this, BOrientation::Vertical, 0)
      .SetInsets(kUseWindowSpacing)
      .AddGrid(1.0f, 0.0f)
      .Add(std::move(payeeLabel), 0, 0)
      .Add(textItem(std::move(payee)), 0, 1)
      .Add(std::move(amountLabel), 1, 0)
      .Add(textItem(std::move(amount)), 1, 1)
      .End()
      .AddGrid(1.0f, 0.0f)
      .Add(std::move(categoryLabel), 0, 0)
      .Add(textItem(std::move(category)), 0, 1)
      .Add(std::move(memoLabel), 1, 0)
      .Add(textItem(std::move(memo)), 1, 1)
      .End()
      .AddStrut(kUseDefaultSpacing)
      .Add(std::make_unique<BSeparatorView>(BOrientation::Horizontal,
                                            BBorderStyle::Plain))
      .AddStrut(kUseDefaultSpacing)
      .AddGrid(1.0f, kUseDefaultSpacing)
      .SetColumnWeight(1, 2.0f)
      .AddMenuField(std::move(intervalfield), 0, 0)
      .Add(std::move(startLabel), 0, 1)
      .Add(std::move(calendarStartWidget), 1, 1)
      .Add(std::move(repeatLabel), 0, 2)
      .Add(std::move(dummy), 0, 3)
      .AddGroup(BOrientation::Vertical, 1.0f, 1, 2, 1, 2)
      .Add(std::move(repeatAlways))
      .AddGroup(BOrientation::Horizontal, 0)
      .Add(std::move(repeatLimited))
      .Add(std::move(repeatCount))
      .Add(std::move(timesLabel))
      .End()
      .End()
      .AddGlue(4, 0, 4)
      .End()
      .AddStrut(kUseBigSpacing)
      .AddGroup(BOrientation::Horizontal, kUseDefaultSpacing)
      .AddGlue(0)
      .Add(std::move(helpButton))
      .AddGlue(1)
      .Add(std::move(cancelButton))
      .Add(std::move(okButton))
      .End();

  CenterIn(Frame());
}

void ScheduleAddWindow::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case M_REPEAT_ALWAYS: {
      fRepeatCount->SetEnabled(false);
      break;
    }
    case M_REPEAT_LIMITED: {
      fRepeatCount->SetEnabled(true);
      break;
    }
    case M_COUNT_CHANGED: {
      if (fRepeatLimited->Value() == kControlOn) {
        if (fRepeatCount->Text().empty()) {
          fRepeatCount->SetText("1");
        }

        if (atoi(std::string(fRepeatCount->Text()).c_str()) < 1) {
          fRepeatCount->SetText("1");
        }
      }
      break;
    }
    case M_SCHEDULE_TRANSACTION: {
      ScheduledTransData stdata(fTransData);

      BMenuItem* intervalitem = fIntervalMenu->FindMarked();
      if (!intervalitem) {
        ShowBug("NULL menu item in ScheduleAddWindow");
        break;
      }

      switch (fIntervalMenu->IndexOf(intervalitem)) {
        case 0: {
          stdata.SetInterval(SCHEDULED_WEEKLY);
          break;
        }
        case 1: {
          stdata.SetInterval(SCHEDULED_MONTHLY);
          break;
        }
        case 2: {
          stdata.SetInterval(SCHEDULED_QUARTERLY);
          break;
        }
        case 3: {
          stdata.SetInterval(SCHEDULED_ANNUALLY);
          break;
        }
        default: {
          ShowBug("Bad Interval index in ScheduleAddWindow");
          break;
        }
      }

      if (fRepeatCount->IsEnabled()) {
        stdata.SetCount(atoi(std::string(fRepeatCount->Text()).c_str()));
      }

      time_t tempdate;
      std::string datestr(fStartDate->Text());
      if (CountChars(datestr) < 3 ||
          gDefaultLocale.StringToDate(datestr.c_str(), tempdate) != B_OK) {
        ShowAlert(B_TRANSLATE_CONTEXT(
                      "CapitalBe didn't understand the date you entered",
                      "TextInput"),
                  B_TRANSLATE_CONTEXT("CapitalBe understands lots of different "
                                      "ways of entering dates. "
                                      "Apparently, this wasn't one of them. "
                                      "You'll need to change how you "
                                      "entered this date. Sorry.",
                                      "TextInput"));
        break;
      }

      stdata.SetDate(tempdate);

      // TODO: Show error message if transfer counterpart can't be found
      if (fTransData.Type().TypeCode() == TRANS_XFER) {
        stdata.SetDestination(gDatabase.GetTransferDestination(
            stdata.GetID(), stdata.GetAccount()->GetID()));
      }

      gDatabase.AddScheduledTransaction(stdata);

      HandleScheduledTransactions();

      (void)PostMessage(kQuitRequested);
      break;
    }
    default:
      BWindow::MessageReceived(msg);
  }
}
