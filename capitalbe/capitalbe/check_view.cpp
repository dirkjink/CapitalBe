/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  bitigchi (Emir Sari)
 *  humdinger (Joachim Seemer)
 *  dospuntos (Johan Wagenheim)
 *  emily
 *  raefaldhia
 */
#include <ngui/Catalog.h>
#include <ngui/DateFormat.h>
#include <ngui/GridLayout.h>
#include <ngui/LayoutBuilder.h>
#include <ngui/Messenger.h>
#include <ngui/TextView.h>
#include <ngui/Window.h>

#include <memory>
#include <string>

#include <cstdlib>

#include <capitalbe/account.hpp>
#include <capitalbe/calendar_button.hpp>
#include <capitalbe/category_box.hpp>
#include <capitalbe/category_button.hpp>
#include <capitalbe/check_view.hpp>
#include <capitalbe/currency_box.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/date_box.hpp>
#include <capitalbe/msg_defs.hpp>
#include <capitalbe/nav_text_box.hpp>
#include <capitalbe/payee_box.hpp>
#include <capitalbe/time_support.hpp>
#include <capitalbe/transaction_data.hpp>

using namespace ngui;

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "CheckView"

namespace capitalbe_app {

constexpr std::uint32_t m_enter_transaction = ngui::FourCharCode("entr");

CheckView::CheckView(const char* name, BViewFlags flags)
    : BView(name, flags | BViewFlag::FrameEvents) {
  auto date_label = std::make_unique<BStringView>(
      "datelabel", B_TRANSLATE_CONTEXT("Date", "CommonTerms"));
  date_label->SetExplicitMaxSize(
      gfx::Size{.w = kSizeUnlimited, .h = kSizeUnset});
  auto date = std::make_unique<DateBox>(
      "dateentry", "", nullptr, std::make_unique<BMessage>(m_date_changed));
  date_ = date.get();

  auto calendar_button = std::make_unique<CalendarButton>(date_);

  auto payee_label = std::make_unique<BStringView>(
      "payeelabel", B_TRANSLATE_CONTEXT("Payee", "CommonTerms"));
  payee_label->SetExplicitMaxSize(
      gfx::Size{.w = kSizeUnlimited, .h = kSizeUnset});
  auto payee = std::make_unique<PayeeBox>(
      "payeeentry", "", nullptr, std::make_unique<BMessage>(m_payee_changed));
  payee_ = payee.get();
  payee_->set_character_limit(63);

  auto amount_label = std::make_unique<BStringView>(
      "amountlabel", B_TRANSLATE_CONTEXT("Amount", "CommonTerms"));
  amount_label->SetExplicitSize(
      gfx::Size{.w = StringWidth("$10,000,000,000.00"), .h = kSizeUnset});
  auto amount = std::make_unique<CurrencyBox>(
      "amountentry", "", "", std::make_unique<BMessage>(m_amount_changed));
  amount_ = amount.get();

  auto category_label = std::make_unique<BStringView>(
      "categorylabel", B_TRANSLATE_CONTEXT("Category", "CommonTerms"));
  category_label->SetExplicitSize(
      gfx::Size{.w = StringWidth("aVeryLongCategoryName"), .h = kSizeUnset});
  auto category = std::make_unique<CategoryBox>(
      "categoryentry", "", nullptr,
      std::make_unique<BMessage>(m_category_changed));
  category_ = category.get();

  auto category_button = std::make_unique<CategoryButton>(category_);

  auto memo_label = std::make_unique<BStringView>(
      "memolabel", B_TRANSLATE_CONTEXT("Memo", "CommonTerms"));
  memo_label->SetExplicitMaxSize(
      gfx::Size{.w = kSizeUnlimited, .h = kSizeUnset});
  auto memo = std::make_unique<NavTextBox>(
      "memoentry", "", nullptr, std::make_unique<BMessage>(m_memo_changed));
  memo_ = memo.get();
  memo_->TextView()->DisallowChar(keys::kEscape);
  memo_->set_character_limit(63);

  auto enter = std::make_unique<BButton>(
      "enterbutton", B_TRANSLATE("Enter"),
      std::make_unique<BMessage>(m_enter_transaction));
  enter_ = enter.get();
  enter_->SetExplicitMaxSize(gfx::Size{.w = kSizeUnset, .h = kSizeUnlimited});

#ifndef ENTER_NAVIGATION
  enter_->MakeDefault(true);
#endif

  //  #ifndef ENTER_NAVIGATION
  //  fEnter->MoveBy(0,-8);
  //  #endif

  database.add_observer(this);

  auto calendar_widget =
      std::make_unique<BView>("calendarwidget", BViewFlag::WillDraw);
  BLayoutBuilder::Group<>(calendar_widget.get(), BOrientation::Horizontal, -2)
      .Add(std::move(date))
      .Add(std::move(calendar_button));

  auto category_widget =
      std::make_unique<BView>("categorywidget", BViewFlag::WillDraw);
  BLayoutBuilder::Group<>(category_widget.get(), BOrientation::Horizontal, -2)
      .Add(std::move(category))
      .Add(std::move(category_button));

  BLayoutBuilder::Group<>(this, BOrientation::Vertical, 0)
      .SetInsets(0)
      .AddGrid(1.0F, 0.0F)
      .SetColumnWeight(2, 2.0F)
      .SetColumnWeight(3, 1.0F)
      .Add(std::move(date_label), 0, 0)
      .Add(std::move(calendar_widget), 0, 1)
      .Add(std::move(payee_label), 1, 0)
      .Add(std::move(payee), 1, 1)
      .Add(std::move(amount_label), 2, 0)
      .Add(std::move(amount), 2, 1)
      .Add(std::move(category_label), 0, 2)
      .Add(std::move(category_widget), 0, 3)
      .Add(std::move(memo_label), 1, 2, 2)
      .Add(std::move(memo), 1, 3, 2)
      .Add(std::move(enter), 3, 1, 1, 3)
      .End();
}

CheckView::~CheckView() {
  database.remove_observer(this);
  for (int32 i = 0; i < database.count_accounts(); i++) {
    Account* account = database.account_at(i);
    account->remove_observer(this);
  }
}

void CheckView::AttachedToWindow() {
  SetViewColor(Parent()->ViewColor());
  set_notify_target(this);

  enter_->SetTarget(this);
}

void CheckView::AllAttached() {
  BView::AllAttached();

  // NewGUI port: here, after the boxes set their own messengers in their
  // AttachedToWindow() (Haiku: in AttachedToWindow())
  date_->get_filter()->set_messenger(std::make_unique<BMessenger>(this));
  payee_->get_filter()->set_messenger(std::make_unique<BMessenger>(this));
  amount_->get_filter()->set_messenger(std::make_unique<BMessenger>(this));
  category_->get_filter()->set_messenger(std::make_unique<BMessenger>(this));
  memo_->get_filter()->set_messenger(std::make_unique<BMessenger>(this));
}

void CheckView::MessageReceived(BMessage* msg) {
  if (dispatch_notification(msg)) {
    return;
  }

  int32 start = 0;
  std::string string;
  switch (msg->what) {
    case m_payee_autocomplete: {
      start = msg->GetInt32("start", 0);
      string = msg->GetString("string", "");
      payee_->SetText(string);
      payee_->TextView()->Select(start, static_cast<int32>(string.length()));
      break;
    }
    case m_category_autocomplete: {
      start = msg->GetInt32("start", 0);
      string = msg->GetString("string", "");
      category_->SetText(string);
      category_->TextView()->Select(start, static_cast<int32>(string.length()));
      break;
    }

#ifdef ENTER_NAVIGATION

    case M_ENTER_NAVIGATION: {
      if (!memo_->TextView()->IsFocus()) {
        DoNextField();
        break;
      }

      // fall through to the next case
    }

#endif

    case m_enter_transaction: {
      // The text filter sends this message whenever the user hits Enter
      // from the Memo field. The CheckView instance should do whatever is
      // needed to post the transaction into the register

      // NewGUI port: CategoryBox::validate() may have to ask for the
      // type; then it sends this message again once the user answered
      if (!date_->validate() || !payee_->validate() || !amount_->validate() ||
          !category_->validate(
              std::make_unique<BMessage>(m_enter_transaction))) {
        break;
      }

      Account* acc = database.current_account();
      if (acc == nullptr) {
        break;
      }

      // NewGUI port: the time stamp goes to set_time_stamp(); the original
      // passed it as the status (the last argument), whose low byte
      // then became the status
      TransactionData trans(acc, std::string(date_->Text()).c_str(),
                            category_->get_type().c_str(),
                            std::string(payee_->Text()).c_str(),
                            std::string(amount_->Text()).c_str(),
                            std::string(category_->Text()).c_str(),
                            std::string(memo_->Text()).c_str());
      trans.set_time_stamp(real_time_clock_usecs());

      database.add_transaction(trans);
      acc->set_current_transaction(trans.get_id());

      make_empty();

      database.get_transaction(trans.get_id(), trans);
      date_->set_date(trans.date());

      std::string str;
      default_locale.date_to_string(date_->get_date(), str);
      date_->SetText(str);
      date_->MakeFocus(true);
      break;
    }
    case m_previous_field: {
      if (date_->TextView()->IsFocus()) {
        if (date_->validate(false)) {
          if ((database.current_account() != nullptr) &&
              !date_->Text().empty()) {
            time_t date = 0;
            default_locale.string_to_date(std::string(date_->Text()).c_str(),
                                          date);
            date_->set_date(date);
          }
          memo_->MakeFocus(true);
        }
        break;
      }
      if (payee_->TextView()->IsFocus()) {
        if (payee_->validate(false)) {
          date_->MakeFocus(true);
        }
      } else if (amount_->TextView()->IsFocus()) {
        if (amount_->validate(false)) {
          payee_->MakeFocus(true);
        }
      } else if (category_->TextView()->IsFocus()) {
        //              if(fCategory->Validate())
        amount_->MakeFocus(true);
      }
      if (memo_->TextView()->IsFocus()) {
        category_->MakeFocus(true);
      }
      break;
    }
    case m_next_field: {
      do_next_field();
      break;
    }
    default: {
      BView::MessageReceived(msg);
    }
  }
}

void CheckView::clear_all_fields() {
  date_->SetText("");
  payee_->SetText("");
  amount_->SetText("");
  category_->SetText("");
  memo_->SetText("");
}

void CheckView::set_fields(const char* date, const char* /*type*/,
                           const char* payee, const char* amount,
                           const char* category, const char* memo) {
  time_t t_date = 0;
  default_locale.string_to_date(date, t_date);
  date_->set_date(t_date);
  date_->SetText(date);
  payee_->SetText(payee);
  amount_->SetText(amount);
  category_->SetText(category);
  memo_->SetText(memo);
}

void CheckView::handle_notify(const uint64& value, const BMessage* msg) {
  if ((value & WATCH_SELECT) != 0U) {
    if ((value & WATCH_ACCOUNT) != 0U) {
      make_empty();

      Account* account = msg != nullptr
                             ? static_cast<Account*>(const_cast<void*>(
                                   msg->GetPointer("item", nullptr)))
                             : nullptr;
      if ((account != nullptr) && !account->has_observer(this)) {
        account->add_observer(this);
      }

      if (account == nullptr) {
        // This happens when the last account is deleted -- there
        // is no longer a current account
        date_->MakeFocus(true);
        return;
      }

      if (account->count_transactions() > 0) {
        TransactionData data;
        database.get_transaction(account->get_id(), data);
        date_->set_date(data.date());

        std::string text;
        default_locale.date_to_string(data.date(), text);
        date_->SetText(text);
      } else {
        std::string text;
        default_locale.date_to_string(get_current_date(), text);
        date_->SetText(text);
      }

      date_->MakeFocus(true);
    } else if ((value & WATCH_TRANSACTION) != 0U) {
      if (auto id = msg->FindInt32("id"); id.has_value()) {
        if (database.current_account() != nullptr) {
          clear_all_fields();

          TransactionData data;
          database.get_transaction(static_cast<uint32>(*id), data);
          date_->set_date(data.date());

          std::string text;
          default_locale.date_to_string(data.date(), text);
          date_->SetText(text);
        }
      }
    }
  }
}

void CheckView::make_empty() {
  date_->SetText("");
  payee_->SetText("");
  amount_->SetText("");
  category_->SetText("");
  memo_->SetText("");
}

void CheckView::MakeFocus(bool value) { date_->MakeFocus(value); }

void CheckView::FrameResized(float /*width*/, float /*height*/) {}

void CheckView::do_next_field() {
  if (date_->TextView()->IsFocus()) {
    if (date_->validate(false)) {
      if ((database.current_account() != nullptr) && !date_->Text().empty()) {
        time_t date = 0;
        default_locale.string_to_date(std::string(date_->Text()).c_str(), date);
        date_->set_date(date);
      }
    }
    payee_->MakeFocus(true);
  } else if (payee_->TextView()->IsFocus()) {
    if (payee_->validate(false)) {
      amount_->MakeFocus(true);
    }
  } else if (amount_->TextView()->IsFocus()) {
    if (amount_->validate(false)) {
      category_->MakeFocus(true);
    }
  } else if (category_->TextView()->IsFocus()) {
    memo_->MakeFocus(true);
  } else if (memo_->TextView()->IsFocus()) {
    enter_->MakeFocus(true);
  } else {
    // We should *never* be here
    show_bug("M_NEXT_FIELD received for unknown view in CheckView");
  }
}

void CheckView::set_fields_enabled(bool enabled) {
  date_->SetEnabled(enabled);
  // NewGUI port: always on the window's thread, no LockLooper()
  date_->MakeFocus(enabled);

  payee_->SetEnabled(enabled);
  amount_->SetEnabled(enabled);
  category_->SetEnabled(enabled);
  memo_->SetEnabled(enabled);
  enter_->SetEnabled(enabled);
}

}  // namespace capitalbe_app
