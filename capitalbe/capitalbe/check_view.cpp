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
#include <capitalbe/check_view.hpp>

#include <capitalbe/account.hpp>
#include <capitalbe/calendar_button.hpp>
#include <capitalbe/category_box.hpp>
#include <capitalbe/category_button.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/currency_box.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/date_box.hpp>
#include <capitalbe/msg_defs.hpp>
#include <capitalbe/nav_text_box.hpp>
#include <capitalbe/notifier.hpp>
#include <capitalbe/payee_box.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/time_support.hpp>
#include <capitalbe/transaction_data.hpp>

#include <libngui/gfx/size.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/layout/layout_builder.hpp>
#include <libngui/layout/layout_utils.hpp>
#include <libngui/locale/catalog.hpp>
#include <libngui/message.hpp>
#include <libngui/messenger.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/widgets/text_view.hpp>
#include <libngui/window.hpp>

#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

using namespace ngui;

// The context of LIBNGUI_TRANSLATE() in this file.
constexpr const char* translation_context = "CheckView";

namespace capitalbe_app {

constexpr std::uint32_t m_enter_transaction = ngui::four_char_code("entr");

CheckView::CheckView(const char* name, ViewFlags flags)
    : View(name, flags | ViewFlag::frame_events) {
  auto date_label = std::make_unique<widgets::Label>(
      "datelabel", LIBNGUI_TRANSLATE_CONTEXT("Date", "CommonTerms"));
  date_label->set_explicit_max_size(
      gfx::Size{layout::size_unlimited, layout::size_unset});
  auto date = std::make_unique<DateBox>(
      "dateentry", "", nullptr, std::make_unique<Message>(m_date_changed));
  date_ = date.get();

  auto calendar_button = std::make_unique<CalendarButton>(date_);

  auto payee_label = std::make_unique<widgets::Label>(
      "payeelabel", LIBNGUI_TRANSLATE_CONTEXT("Payee", "CommonTerms"));
  payee_label->set_explicit_max_size(
      gfx::Size{layout::size_unlimited, layout::size_unset});
  auto payee = std::make_unique<PayeeBox>(
      "payeeentry", "", nullptr, std::make_unique<Message>(m_payee_changed));
  payee_ = payee.get();
  payee_->set_character_limit(63);

  auto amount_label = std::make_unique<widgets::Label>(
      "amountlabel", LIBNGUI_TRANSLATE_CONTEXT("Amount", "CommonTerms"));
  amount_label->set_explicit_size(
      gfx::Size{string_width("$10,000,000,000.00"), layout::size_unset});
  auto amount = std::make_unique<CurrencyBox>(
      "amountentry", "", "", std::make_unique<Message>(m_amount_changed));
  amount_ = amount.get();

  auto category_label = std::make_unique<widgets::Label>(
      "categorylabel", LIBNGUI_TRANSLATE_CONTEXT("Category", "CommonTerms"));
  category_label->set_explicit_size(
      gfx::Size{string_width("aVeryLongCategoryName"), layout::size_unset});
  auto category = std::make_unique<CategoryBox>(
      "categoryentry", "", nullptr,
      std::make_unique<Message>(m_category_changed));
  category_ = category.get();

  auto category_button = std::make_unique<CategoryButton>(category_);

  auto memo_label = std::make_unique<widgets::Label>(
      "memolabel", LIBNGUI_TRANSLATE_CONTEXT("Memo", "CommonTerms"));
  memo_label->set_explicit_max_size(
      gfx::Size{layout::size_unlimited, layout::size_unset});
  auto memo = std::make_unique<NavTextBox>(
      "memoentry", "", nullptr, std::make_unique<Message>(m_memo_changed));
  memo_ = memo.get();
  memo_->text_view()->disallow_char(keys::escape);
  memo_->set_character_limit(63);

  auto enter = std::make_unique<widgets::Button>(
      "enterbutton", LIBNGUI_TRANSLATE("Enter"),
      std::make_unique<Message>(m_enter_transaction));
  enter_ = enter.get();
  enter_->set_explicit_max_size(
      gfx::Size{layout::size_unset, layout::size_unlimited});

  enter_->make_default(true);

  database().add_observer(this);

  auto calendar_widget =
      std::make_unique<View>("calendarwidget", ViewFlag::will_draw);
  layout::builder::Group<>(calendar_widget.get(),
                           layout::Orientation::horizontal, -2)
      .add(std::move(date))
      .add(std::move(calendar_button));

  auto category_widget =
      std::make_unique<View>("categorywidget", ViewFlag::will_draw);
  layout::builder::Group<>(category_widget.get(),
                           layout::Orientation::horizontal, -2)
      .add(std::move(category))
      .add(std::move(category_button));

  layout::builder::Group<>(this, layout::Orientation::vertical, 0)
      .set_insets(0)
      .add_grid(1.0F, 0.0F)
      .set_column_weight(2, 2.0F)
      .set_column_weight(3, 1.0F)
      .add(std::move(date_label), 0, 0)
      .add(std::move(calendar_widget), 0, 1)
      .add(std::move(payee_label), 1, 0)
      .add(std::move(payee), 1, 1)
      .add(std::move(amount_label), 2, 0)
      .add(std::move(amount), 2, 1)
      .add(std::move(category_label), 0, 2)
      .add(std::move(category_widget), 0, 3)
      .add(std::move(memo_label), 1, 2, 2)
      .add(std::move(memo), 1, 3, 2)
      .add(std::move(enter), 3, 1, 1, 3)
      .end();
}

CheckView::~CheckView() {
  database().remove_observer(this);
  for (std::int32_t i = 0; i < database().count_accounts(); i++) {
    Account* account = database().account_at(i);
    account->remove_observer(this);
  }
}

void CheckView::attached_to_window() {
  set_view_color(parent()->view_color());
  set_notify_target(this);

  std::ignore = enter_->set_target(this);
}

void CheckView::all_attached() {
  View::all_attached();

  // NewGUI port: here, after the boxes set their own messengers in their
  // attached_to_window() (Haiku: in AttachedToWindow())
  date_->get_filter()->set_messenger(std::make_unique<Messenger>(this));
  payee_->get_filter()->set_messenger(std::make_unique<Messenger>(this));
  amount_->get_filter()->set_messenger(std::make_unique<Messenger>(this));
  category_->get_filter()->set_messenger(std::make_unique<Messenger>(this));
  memo_->get_filter()->set_messenger(std::make_unique<Messenger>(this));
}

void CheckView::message_received(Message* msg) {
  if (dispatch_notification(msg)) {
    return;
  }

  std::int32_t start = 0;
  std::string string;
  switch (msg->what) {
    case m_payee_autocomplete: {
      start = msg->get_int32("start", 0);
      string = msg->get_string("string", "");
      payee_->set_text(string);
      payee_->text_view()->select(start,
                                  static_cast<std::int32_t>(string.length()));
      break;
    }
    case m_category_autocomplete: {
      start = msg->get_int32("start", 0);
      string = msg->get_string("string", "");
      category_->set_text(string);
      category_->text_view()->select(
          start, static_cast<std::int32_t>(string.length()));
      break;
    }

    case m_enter_transaction: {
      handle_enter_transaction();
      break;
    }
    case m_previous_field: {
      handle_previous_field();
      break;
    }
    case m_next_field: {
      do_next_field();
      break;
    }
    default: {
      View::message_received(msg);
    }
  }
}

void CheckView::handle_enter_transaction() {
  // The text filter sends this message whenever the user hits Enter
  // from the Memo field. The CheckView instance should do whatever is
  // needed to post the transaction into the register

  // NewGUI port: CategoryBox::validate() may have to ask for the
  // type; then it sends this message again once the user answered
  if (!date_->validate() || !payee_->validate() || !amount_->validate() ||
      !category_->validate(std::make_unique<Message>(m_enter_transaction))) {
    return;
  }

  Account* acc = database().current_account();
  if (acc == nullptr) {
    return;
  }

  // NewGUI port: the time stamp goes to set_time_stamp(); the original
  // passed it as the status (the last argument), whose low byte
  // then became the status
  TransactionData trans(
      acc, std::string(date_->text()).c_str(), category_->get_type().c_str(),
      std::string(payee_->text()).c_str(), std::string(amount_->text()).c_str(),
      std::string(category_->text()).c_str(),
      std::string(memo_->text()).c_str());
  trans.set_time_stamp(real_time_clock_usecs());

  database().add_transaction(trans);
  acc->set_current_transaction(trans.get_id());

  make_empty();

  database().get_transaction(trans.get_id(), trans);
  date_->set_date(trans.date());

  std::string str;
  Locale::date_to_string(date_->get_date(), str);
  date_->set_text(str);
  date_->make_focus(true);
}

void CheckView::handle_previous_field() {
  if (date_->text_view()->is_focus()) {
    if (date_->validate(false)) {
      if ((database().current_account() != nullptr) && !date_->text().empty()) {
        time_t date = 0;
        Locale::string_to_date(std::string(date_->text()).c_str(), date);
        date_->set_date(date);
      }
      memo_->make_focus(true);
    }
    return;
  }
  if (payee_->text_view()->is_focus()) {
    if (payee_->validate(false)) {
      date_->make_focus(true);
    }
  } else if (amount_->text_view()->is_focus()) {
    if (amount_->validate(false)) {
      payee_->make_focus(true);
    }
  } else if (category_->text_view()->is_focus()) {
    //              if(fCategory->Validate())
    amount_->make_focus(true);
  }
  if (memo_->text_view()->is_focus()) {
    category_->make_focus(true);
  }
}

void CheckView::clear_all_fields() {
  date_->set_text("");
  payee_->set_text("");
  amount_->set_text("");
  category_->set_text("");
  memo_->set_text("");
}

void CheckView::set_fields(const char* date, const char* /*type*/,
                           const char* payee, const char* amount,
                           const char* category, const char* memo) {
  time_t t_date = 0;
  Locale::string_to_date(date, t_date);
  date_->set_date(t_date);
  date_->set_text(date);
  payee_->set_text(payee);
  amount_->set_text(amount);
  category_->set_text(category);
  memo_->set_text(memo);
}

void CheckView::handle_notify(const std::uint64_t& value, const Message* msg) {
  if ((value & watch_select) != 0U) {
    if ((value & watch_account) != 0U) {
      make_empty();

      Account* account =
          msg != nullptr
              ? account_from_pointer(msg->get_pointer("item", nullptr))
              : nullptr;
      if ((account != nullptr) && !account->has_observer(this)) {
        account->add_observer(this);
      }

      if (account == nullptr) {
        // This happens when the last account is deleted -- there
        // is no longer a current account
        date_->make_focus(true);
        return;
      }

      if (account->count_transactions() > 0) {
        TransactionData data;
        database().get_transaction(account->get_id(), data);
        date_->set_date(data.date());

        std::string text;
        Locale::date_to_string(data.date(), text);
        date_->set_text(text);
      } else {
        std::string text;
        Locale::date_to_string(get_current_date(), text);
        date_->set_text(text);
      }

      date_->make_focus(true);
    } else if ((value & watch_transaction) != 0U) {
      if (auto id = msg->find_int32("id"); id.has_value()) {
        if (database().current_account() != nullptr) {
          clear_all_fields();

          TransactionData data;
          database().get_transaction(static_cast<std::uint32_t>(*id), data);
          date_->set_date(data.date());

          std::string text;
          Locale::date_to_string(data.date(), text);
          date_->set_text(text);
        }
      }
    }
  }
}

void CheckView::make_empty() {
  date_->set_text("");
  payee_->set_text("");
  amount_->set_text("");
  category_->set_text("");
  memo_->set_text("");
}

void CheckView::make_focus(bool value) { date_->make_focus(value); }

void CheckView::frame_resized(float /*width*/, float /*height*/) {}

void CheckView::do_next_field() {
  if (date_->text_view()->is_focus()) {
    if (date_->validate(false)) {
      if ((database().current_account() != nullptr) && !date_->text().empty()) {
        time_t date = 0;
        Locale::string_to_date(std::string(date_->text()).c_str(), date);
        date_->set_date(date);
      }
    }
    payee_->make_focus(true);
  } else if (payee_->text_view()->is_focus()) {
    if (payee_->validate(false)) {
      amount_->make_focus(true);
    }
  } else if (amount_->text_view()->is_focus()) {
    if (amount_->validate(false)) {
      category_->make_focus(true);
    }
  } else if (category_->text_view()->is_focus()) {
    memo_->make_focus(true);
  } else if (memo_->text_view()->is_focus()) {
    enter_->make_focus(true);
  } else {
    // We should *never* be here
    show_bug("M_NEXT_FIELD received for unknown view in CheckView");
  }
}

void CheckView::set_fields_enabled(bool enabled) {
  date_->set_enabled(enabled);
  // NewGUI port: always on the window's thread, no LockLooper()
  date_->make_focus(enabled);

  payee_->set_enabled(enabled);
  amount_->set_enabled(enabled);
  category_->set_enabled(enabled);
  memo_->set_enabled(enabled);
  enter_->set_enabled(enabled);
}

}  // namespace capitalbe_app
