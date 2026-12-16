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

#include <capitalbe/calendar_button.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/date_box.hpp>
#include <capitalbe/help.hpp>
#include <capitalbe/num_box.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/scheduled_executor.hpp>
#include <capitalbe/scheduled_trans_data.hpp>
#include <capitalbe/transaction.hpp>

#include <libngui/AppDefs.hpp>
#include <libngui/Button.hpp>
#include <libngui/Catalog.hpp>
#include <libngui/Control.hpp>
#include <libngui/Font.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/LayoutUtils.hpp>
#include <libngui/MenuField.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/RadioButton.hpp>
#include <libngui/SeparatorView.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Rect.hpp>
#include <libngui/gfx/Size.hpp>

#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

using namespace ngui;

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "ScheduleAddWindow"

namespace capitalbe_app {

constexpr std::uint32_t m_scheduled_monthly = ngui::FourCharCode("schm");
constexpr std::uint32_t m_scheduled_weekly = m_scheduled_monthly + 1;
constexpr std::uint32_t m_scheduled_quarterly = m_scheduled_weekly + 1;
constexpr std::uint32_t m_scheduled_annually = m_scheduled_quarterly + 1;
constexpr std::uint32_t m_date_changed = m_scheduled_annually + 1;
constexpr std::uint32_t m_count_changed = m_date_changed + 1;
constexpr std::uint32_t m_repeat_always = m_count_changed + 1;
constexpr std::uint32_t m_repeat_limited = m_repeat_always + 1;
constexpr std::uint32_t m_schedule_transaction = m_repeat_limited + 1;

ScheduleAddWindow::ScheduleAddWindow(const gfx::Rect& frame,
                                     const TransactionData& data)
    : BWindow(frame, B_TRANSLATE("Schedule transaction"), BWindowLook::Titled,
              BWindowFeel::ModalApp,
              BWindowFlag::NotZoomable | BWindowFlag::AutoUpdateSizeLimits),
      trans_data_(data) {
  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE; there is no B_NOT_MINIMIZABLE
  AddShortcut(keys::kEscape, BModifier::NoCommand,
              std::make_unique<BMessage>(kQuitRequested));
  AddShortcut('W', BModifier::Command,
              std::make_unique<BMessage>(kQuitRequested));

  const BFont plain_font = BFont::Plain();

  // NewGUI port: the text controls show only their text views; the layout
  // item of each takes the control (TakeView())
  auto text_item = [](std::unique_ptr<BTextControl> control) {
    auto item = control->CreateTextViewLayoutItem();
    std::ignore = item->TakeView(std::move(control));
    return item;
  };

  // Payee
  auto payee_label = std::make_unique<BStringView>(
      "payeelabel", B_TRANSLATE_CONTEXT("Payee", "CommonTerms"));
  payee_label->SetExplicitMaxSize(
      gfx::Size{.w = kSizeUnlimited, .h = kSizeUnset});
  payee_label->SetExplicitMinSize(gfx::Size{
      .w = plain_font.StringWidth("anAveragelyLongPayee"), .h = kSizeUnset});
  auto payee =
      std::make_unique<BTextControl>("payee", "", data.payee(), nullptr);
  payee->SetEnabled(false);

  // Amount
  auto amount_label = std::make_unique<BStringView>(
      "amountlabel", B_TRANSLATE_CONTEXT("Amount", "CommonTerms"));
  amount_label->SetExplicitSize(gfx::Size{
      .w = plain_font.StringWidth("$10,000,000,000.00"), .h = kSizeUnset});
  std::string temp;
  current_locale().currency_to_string(data.amount().absolute_value(), temp);
  auto amount = std::make_unique<BTextControl>("amount", "", temp, nullptr);
  amount->SetEnabled(false);

  // Category
  auto category_label = std::make_unique<BStringView>(
      "categorylabel", B_TRANSLATE_CONTEXT("Category", "CommonTerms"));
  category_label->SetExplicitSize(gfx::Size{
      .w = plain_font.StringWidth("aLongCategoryName"), .h = kSizeUnset});
  std::string label;
  if (data.count_categories() > 1) {
    label += B_TRANSLATE_ALL("Split", "CommonTerms",
                             "The noun 'split', as in 'a split-category'");
  } else {
    label += data.name_at(0);
  }

  auto category =
      std::make_unique<BTextControl>("category", "", label, nullptr);
  category->SetEnabled(false);

  // Memo
  auto memo_label = std::make_unique<BStringView>(
      "memolabel", B_TRANSLATE_CONTEXT("Memo", "CommonTerms"));
  memo_label->SetExplicitMaxSize(
      gfx::Size{.w = kSizeUnlimited, .h = kSizeUnset});
  memo_label->SetExplicitMinSize(gfx::Size{
      .w = plain_font.StringWidth("$10,000,000,000.00"), .h = kSizeUnset});
  auto memo = std::make_unique<BTextControl>("memo", "", data.memo(), nullptr);
  memo->SetEnabled(false);

  auto interval_menu = std::make_unique<BMenu>("Frequency");
  interval_menu_ = interval_menu.get();
  interval_menu_->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Weekly"), std::make_unique<BMessage>(m_scheduled_weekly)));
  interval_menu_->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Monthly"), std::make_unique<BMessage>(m_scheduled_monthly)));
  interval_menu_->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Quarterly"),
      std::make_unique<BMessage>(m_scheduled_quarterly)));
  interval_menu_->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Annually"),
      std::make_unique<BMessage>(m_scheduled_annually)));
  interval_menu_->ItemAt(1)->SetMarked(true);
  interval_menu_->SetLabelFromMarked(true);

  auto intervalfield = std::make_unique<BMenuField>(
      "intervalfield", B_TRANSLATE("Frequency:"), std::move(interval_menu));

  auto start_label = std::make_unique<BStringView>(
      "startlabel", B_TRANSLATE("Starting date:"));
  start_label->SetExplicitMinSize(
      gfx::Size{.w = plain_font.StringWidth(B_TRANSLATE("Starting date:")) + 10,
                .h = kSizeUnset});
  auto start_date = std::make_unique<DateBox>(
      "startdate", nullptr, "", std::make_unique<BMessage>(m_date_changed));
  start_date_ = start_date.get();
  start_date_->use_tab_filtering(false);
  Locale::date_to_string(data.date(), temp);
  start_date_->SetText(temp);
  start_date_->set_date(data.date());

  auto calendar_button = std::make_unique<CalendarButton>(start_date_);

  auto repeat_always = std::make_unique<BRadioButton>(
      "inftimes", B_TRANSLATE("Indefinitely"),
      std::make_unique<BMessage>(m_repeat_always));
  repeat_always_ = repeat_always.get();
  repeat_always_->SetValue(kControlOn);

  auto repeat_limited = std::make_unique<BRadioButton>(
      "limitedtimes", " ", std::make_unique<BMessage>(m_repeat_limited));
  repeat_limited_ = repeat_limited.get();

  auto repeat_count =
      std::make_unique<NumBox>("repeatcount", nullptr, "999",
                               std::make_unique<BMessage>(m_count_changed));
  repeat_count_ = repeat_count.get();
  repeat_count_->use_tab_filtering(false);
  repeat_count_->SetEnabled(false);
  temp = " ";
  temp += B_TRANSLATE("times");
  auto times_label = std::make_unique<BStringView>("timeslabel", temp);
  times_label->SetExplicitMaxSize(
      gfx::Size{.w = kSizeUnlimited, .h = kSizeUnset});
  auto repeat_label =
      std::make_unique<BStringView>("repeatlabel", B_TRANSLATE("Repeat:"));
  repeat_label->SetExplicitMaxSize(
      gfx::Size{.w = kSizeUnlimited, .h = kSizeUnset});
  auto dummy = std::make_unique<BStringView>(
      "dummy", "");  // used to align "Repeat" label
  dummy->SetExplicitMaxSize(gfx::Size{.w = kSizeUnlimited, .h = kSizeUnset});

  auto ok_button = std::make_unique<BButton>(
      "okbutton", B_TRANSLATE("OK"),
      std::make_unique<BMessage>(m_schedule_transaction));
  ok_button->MakeDefault(true);

  auto cancel_button =
      std::make_unique<BButton>("cancelbutton", B_TRANSLATE("Cancel"),
                                std::make_unique<BMessage>(kQuitRequested));

  auto help_button = std::make_unique<HelpButton>("menus.html", "#schedule");

  auto calendar_start_widget =
      std::make_unique<BView>("calendarstartwidget", BViewFlag::WillDraw);
  BLayoutBuilder::Group<>(calendar_start_widget.get(), BOrientation::Horizontal,
                          -2)
      .Add(text_item(std::move(start_date)))
      .Add(std::move(calendar_button));

  BLayoutBuilder::Group<>(this, BOrientation::Vertical, 0)
      .SetInsets(kUseWindowSpacing)
      .AddGrid(1.0F, 0.0F)
      .Add(std::move(payee_label), 0, 0)
      .Add(text_item(std::move(payee)), 0, 1)
      .Add(std::move(amount_label), 1, 0)
      .Add(text_item(std::move(amount)), 1, 1)
      .End()
      .AddGrid(1.0F, 0.0F)
      .Add(std::move(category_label), 0, 0)
      .Add(text_item(std::move(category)), 0, 1)
      .Add(std::move(memo_label), 1, 0)
      .Add(text_item(std::move(memo)), 1, 1)
      .End()
      .AddStrut(kUseDefaultSpacing)
      .Add(std::make_unique<BSeparatorView>(BOrientation::Horizontal,
                                            BBorderStyle::Plain))
      .AddStrut(kUseDefaultSpacing)
      .AddGrid(1.0F, kUseDefaultSpacing)
      .SetColumnWeight(1, 2.0F)
      .AddMenuField(std::move(intervalfield), 0, 0)
      .Add(std::move(start_label), 0, 1)
      .Add(std::move(calendar_start_widget), 1, 1)
      .Add(std::move(repeat_label), 0, 2)
      .Add(std::move(dummy), 0, 3)
      .AddGroup(BOrientation::Vertical, 1.0F, 1, 2, 1, 2)
      .Add(std::move(repeat_always))
      .AddGroup(BOrientation::Horizontal, 0)
      .Add(std::move(repeat_limited))
      .Add(std::move(repeat_count))
      .Add(std::move(times_label))
      .End()
      .End()
      .AddGlue(4, 0, 4)
      .End()
      .AddStrut(kUseBigSpacing)
      .AddGroup(BOrientation::Horizontal, kUseDefaultSpacing)
      .AddGlue(0)
      .Add(std::move(help_button))
      .AddGlue(1)
      .Add(std::move(cancel_button))
      .Add(std::move(ok_button))
      .End();

  CenterIn(Frame());
}

void ScheduleAddWindow::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case m_repeat_always: {
      repeat_count_->SetEnabled(false);
      break;
    }
    case m_repeat_limited: {
      repeat_count_->SetEnabled(true);
      break;
    }
    case m_count_changed: {
      if (repeat_limited_->Value() == kControlOn) {
        if (repeat_count_->Text().empty()) {
          repeat_count_->SetText("1");
        }

        if (atoi(std::string(repeat_count_->Text()).c_str()) < 1) {
          repeat_count_->SetText("1");
        }
      }
      break;
    }
    case m_schedule_transaction: {
      ScheduledTransData stdata(trans_data_);

      BMenuItem* intervalitem = interval_menu_->FindMarked();
      if (intervalitem == nullptr) {
        show_bug("NULL menu item in ScheduleAddWindow");
        break;
      }

      switch (interval_menu_->IndexOf(intervalitem)) {
        case 0: {
          stdata.set_interval(TransactionInterval::weekly);
          break;
        }
        case 1: {
          stdata.set_interval(TransactionInterval::monthly);
          break;
        }
        case 2: {
          stdata.set_interval(TransactionInterval::quarterly);
          break;
        }
        case 3: {
          stdata.set_interval(TransactionInterval::annually);
          break;
        }
        default: {
          show_bug("Bad Interval index in ScheduleAddWindow");
          break;
        }
      }

      if (repeat_count_->IsEnabled()) {
        stdata.set_count(atoi(std::string(repeat_count_->Text()).c_str()));
      }

      time_t tempdate = 0;
      const std::string datestr(start_date_->Text());
      if (count_chars(datestr) < 3 ||
          Locale::string_to_date(datestr.c_str(), tempdate) != Status::ok) {
        show_alert(
            B_TRANSLATE_CONTEXT(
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

      stdata.set_date(tempdate);

      // TODO(after-port): show an error when the counterpart of a transfer
      // cannot be found
      if (trans_data_.type().type_code() == TransactionTypeCode::xfer) {
        stdata.set_destination(database().get_transfer_destination(
            stdata.get_id(), stdata.get_account()->get_id()));
      }

      database().add_scheduled_transaction(stdata);

      handle_scheduled_transactions();

      std::ignore = PostMessage(kQuitRequested);
      break;
    }
    default:
      BWindow::MessageReceived(msg);
  }
}

}  // namespace capitalbe_app
