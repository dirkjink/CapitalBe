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
#include <capitalbe/register_view.hpp>

#include <capitalbe/account.hpp>
#include <capitalbe/account_list_view.hpp>
#include <capitalbe/check_view.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/filter_view.hpp>
#include <capitalbe/main_window.hpp>
#include <capitalbe/notifier.hpp>
#include <capitalbe/quick_tracker_item.hpp>
#include <capitalbe/time_support.hpp>
#include <capitalbe/transaction_view.hpp>

#include <libngui/gfx/size.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/layout/layout_builder.hpp>
#include <libngui/layout/layout_utils.hpp>
#include <libngui/locale/catalog.hpp>
#include <libngui/look/palette.hpp>
#include <libngui/messenger.hpp>
#include <libngui/text/font.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/group_box.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/widgets/scroll_view.hpp>
#include <libngui/widgets/text_field.hpp>
#include <libngui/widgets/text_view.hpp>
#include <libngui/window.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

using namespace ngui;

// The context of LIBNGUI_TRANSLATE() in this file.
constexpr const char* translation_context = "RegisterView";

namespace capitalbe_app {

namespace {

// The index of the account's item in the list, -1 if it has none
std::int32_t index_of_account(const AccountList& list, const Account* acc) {
  for (std::int32_t i = 0; i < list.count_items(); i++) {
    auto* listitem = dynamic_cast<AccountListItem*>(list.item_at(i));
    if ((listitem != nullptr) && listitem->get_account() == acc) {
      return i;
    }
  }
  return -1;
}

}  // namespace

RegisterView::RegisterView(const char* name, std::int32_t select)
    : View(name, ViewFlag::will_draw | ViewFlag::frame_events),
      selected_acc_(select) {
  set_view_color(look::ColorRole::panel_background);

  // Accounts
  auto account_label = std::make_unique<widgets::Label>(
      "accountlabel", LIBNGUI_TRANSLATE("Accounts"));
  account_label->set_font(text::Font::bold());
  account_label->set_explicit_max_size(
      gfx::Size{layout::size_unlimited, layout::size_unset});

  //  fAccountView = new DragListView(r,"accountview");
  auto account_view = std::make_unique<AccountList>();
  account_view_ = account_view.get();
  account_view_->set_selection_message(
      std::make_unique<Message>(m_select_account));
  account_view_->set_invocation_message(
      std::make_unique<Message>(m_show_account_settings));

  auto account_scroller = std::make_unique<widgets::ScrollView>(
      "accountscroll", std::move(account_view), ViewFlags(), false, true);
  account_scroller_ = account_scroller.get();
  account_scroller_->set_view_color(view_color());

  // Checkview
  auto check_view =
      std::make_unique<CheckView>("checkview", ViewFlag::will_draw);
  check_view_ = check_view.get();
  database().add_observer(check_view_);

  for (std::int32_t i = 0; i < database().count_accounts(); i++) {
    Account* acc = database().account_at(i);
    account_view_->add_item(std::make_unique<AccountListItem>(acc));
    acc->add_observer(this);
  }

  // Transactions list
  auto transaction_label = std::make_unique<widgets::Label>(
      "transactionlabel", LIBNGUI_TRANSLATE("Transactions"));
  transactionlabel_ = transaction_label.get();
  transactionlabel_->set_font(text::Font::bold());
  transactionlabel_->set_explicit_max_size(
      gfx::Size{layout::size_unlimited, layout::size_unset});

  auto transaction_view = std::make_unique<TransactionView>();
  transaction_view_ = transaction_view.get();
  database().add_observer(transaction_view_);
  database().add_observer(this);

  // Filter
  auto filter_box = std::make_unique<widgets::GroupBox>("filterbox");
  filter_box->set_label(LIBNGUI_TRANSLATE("Filter"));
  auto filter_view =
      std::make_unique<FilterView>("filterview", ViewFlag::will_draw);
  filter_view_ = filter_view.get();

  // QuickTracker
  auto qt_box = std::make_unique<widgets::GroupBox>("qtbox");
  qt_box->set_label(LIBNGUI_TRANSLATE("QuickTracker"));
  auto qt_item = std::make_unique<QTNetWorthItem>("networth");

  layout::builder::Group<>(filter_box.get(), layout::Orientation::vertical, 0)
      .set_insets(layout::use_default_spacing, layout::use_big_spacing,
                  layout::use_default_spacing, layout::use_default_spacing)
      .add(std::move(filter_view));

  layout::builder::Group<>(qt_box.get(), layout::Orientation::vertical, 0)
      .set_insets(layout::use_default_spacing, layout::use_big_spacing,
                  layout::use_default_spacing, layout::use_default_spacing)
      .add(std::move(qt_item))
      .add_glue(10);

  layout::builder::Group<>(this, layout::Orientation::vertical, 0)
      .set_insets(layout::use_default_spacing, 0, layout::use_default_spacing,
                  layout::use_default_spacing)
      .add_group(layout::Orientation::horizontal)
      .add_group(layout::Orientation::vertical, 0)
      .add(std::move(account_label))
      .add(std::move(account_scroller), 2)
      .add_strut(layout::use_default_spacing)
      .add(std::move(filter_box))
      .add_strut(layout::use_default_spacing)
      .add(std::move(qt_box))
      .end()
      .add_group(layout::Orientation::vertical, 0)
      .add(std::move(transaction_label))
      .add(std::move(transaction_view))
      .add(std::move(check_view))
      .end()
      .end();
}

RegisterView::~RegisterView() {
  for (std::int32_t i = 0; i < database().count_accounts(); i++) {
    Account* acc = database().account_at(i);
    acc->remove_observer(this);
  }
  database().remove_observer(check_view_);
  database().remove_observer(transaction_view_);
  database().remove_observer(this);
}

void RegisterView::attached_to_window() {
  std::ignore = account_view_->set_target(this);
  filter_view_->set_messenger(Messenger(this));
  set_notify_target(this);

  if (selected_acc_ > account_view_->count_items() || selected_acc_ < 0) {
    selected_acc_ = 0;
  }

  account_view_->select(selected_acc_);

  check_view_->make_focus(true);
}

void RegisterView::message_received(Message* msg) {
  if (dispatch_notification(msg)) {
    return;
  }

  switch (msg->what) {
    case m_select_account: {
      if (account_view_->current_selection() < 0) {
        break;
      }
      database().set_current_account(account_view_->current_selection());
      check_view_->set_fields_enabled(
          !database().current_account()->is_closed());

      break;
    }
    case m_filter: {
      if (filter_view_->is_empty()) {
        transactionlabel_->set_text(LIBNGUI_TRANSLATE("Transactions"));
      } else {
        transactionlabel_->set_text(
            LIBNGUI_TRANSLATE("Transactions (filtered)"));
      }
      transaction_view_->message_received(msg);
      break;
    }
    case m_show_account_settings: {
      if (window() != nullptr) {
        std::ignore = window()->post_message(m_show_account_settings);
      }
      break;
    }
    default: {
      View::message_received(msg);
      break;
    }
  }
}

void RegisterView::handle_notify(const std::uint64_t& value,
                                 const Message* msg) {
  if ((value & watch_account) != 0U) {
    handle_account_notify(value, msg);
  } else if ((value & watch_transaction) != 0U) {
    if (((value & watch_create) != 0U) || ((value & watch_delete) != 0U) ||
        ((value & watch_change) != 0U)) {
      account_view_->invalidate();
    }
  } else if ((value & watch_locale) != 0U) {
    for (std::int32_t i = 0; i < account_view_->count_items(); i++) {
      auto* listitem =
          dynamic_cast<AccountListItem*>(account_view_->item_at(i));
      if (listitem != nullptr) {
        account_view_->invalidate_item(i);
      }
    }
  }
}

void RegisterView::handle_account_notify(const std::uint64_t& value,
                                         const Message* msg) {
  if (msg == nullptr || !msg->has_pointer("item")) {
    return;
  }
  auto* acc = account_from_pointer(msg->get_pointer("item", nullptr));
  if (acc == nullptr) {
    return;
  }

  if ((value & watch_create) != 0U) {
    account_view_->add_item(std::make_unique<AccountListItem>(acc));
    if (account_view_->count_items() == 1) {
      account_view_->select(0);
    }
    acc->add_observer(this);
  } else if ((value & watch_delete) != 0U) {
    // NewGUI port: the account has left the database when the
    // notification arrives, so its item is found by the account
    // (Haiku: gDatabase.IndexOf(acc))
    const std::int32_t index = index_of_account(*account_view_, acc);
    if (index >= 0) {
      (void)account_view_->remove_item(index);
    }
    account_view_->select(0);
  } else if ((value & watch_change) != 0U) {
    const std::int32_t index = index_of_account(*account_view_, acc);
    if (index >= 0) {
      account_view_->invalidate_item(index);
    }
    check_view_->set_fields_enabled(!acc->is_closed());
  }
}

void RegisterView::select_account(const std::int32_t& index) {
  if (index < 0 || index > account_view_->count_items() - 1) {
    return;
  }

  account_view_->select(index);
}

void RegisterView::set_check_fields(const TransactionData& data) {
  std::string amount;
  current_locale().currency_to_string(data.amount().absolute_value(), amount);

  std::string date;
  Locale::date_to_string(get_current_date(), date);

  check_view_->set_fields(date.c_str(), data.type().type(), data.payee(),
                          amount.c_str(), data.name_at(0), data.memo_at(0));

  auto* date_box =
      dynamic_cast<widgets::TextField*>(check_view_->find_view("dateentry"));
  date_box->text_view()->make_focus(true);
}

}  // namespace capitalbe_app
