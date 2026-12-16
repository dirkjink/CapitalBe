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
#include <capitalbe/port_support.hpp>
#include <capitalbe/quick_tracker_item.hpp>
#include <capitalbe/time_support.hpp>
#include <capitalbe/transaction_view.hpp>

#include <libngui/Box.hpp>
#include <libngui/Catalog.hpp>
#include <libngui/Font.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/LayoutUtils.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/Palette.hpp>
#include <libngui/ScrollView.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Size.hpp>

#include <memory>
#include <string>
#include <tuple>
#include <utility>

using namespace ngui;

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "RegisterView"

namespace capitalbe_app {

namespace {

// The index of the account's item in the list, -1 if it has none
int32 index_of_account(const AccountList& list, const Account* acc) {
  for (int32 i = 0; i < list.CountItems(); i++) {
    auto* listitem = dynamic_cast<AccountListItem*>(list.ItemAt(i));
    if ((listitem != nullptr) && listitem->get_account() == acc) {
      return i;
    }
  }
  return -1;
}

}  // namespace

RegisterView::RegisterView(const char* name, int32 select)
    : BView(name, BViewFlag::WillDraw | BViewFlag::FrameEvents),
      selected_acc_(select) {
  SetViewUIColor(BColorWhich::PanelBackground);

  // Accounts
  auto account_label =
      std::make_unique<BStringView>("accountlabel", B_TRANSLATE("Accounts"));
  account_label->SetFont(BFont::Bold());
  account_label->SetExplicitMaxSize(
      gfx::Size{.w = kSizeUnlimited, .h = kSizeUnset});

  //  fAccountView = new DragListView(r,"accountview");
  auto account_view = std::make_unique<AccountList>();
  account_view_ = account_view.get();
  account_view_->SetSelectionMessage(
      std::make_unique<BMessage>(m_select_account));
  account_view_->SetInvocationMessage(
      std::make_unique<BMessage>(m_show_account_settings));

  auto account_scroller = std::make_unique<BScrollView>(
      "accountscroll", std::move(account_view), BViewFlags(), false, true);
  account_scroller_ = account_scroller.get();
  account_scroller_->SetViewColor(ViewColor());

  // Checkview
  auto check_view =
      std::make_unique<CheckView>("checkview", BViewFlag::WillDraw);
  check_view_ = check_view.get();
  database().add_observer(check_view_);

  for (int32 i = 0; i < database().count_accounts(); i++) {
    Account* acc = database().account_at(i);
    account_view_->AddItem(std::make_unique<AccountListItem>(acc));
    acc->add_observer(this);
  }

  // Transactions list
  auto transaction_label = std::make_unique<BStringView>(
      "transactionlabel", B_TRANSLATE("Transactions"));
  transactionlabel_ = transaction_label.get();
  transactionlabel_->SetFont(BFont::Bold());
  transactionlabel_->SetExplicitMaxSize(
      gfx::Size{.w = kSizeUnlimited, .h = kSizeUnset});

  auto transaction_view = std::make_unique<TransactionView>();
  transaction_view_ = transaction_view.get();
  database().add_observer(transaction_view_);
  database().add_observer(this);

  // Filter
  auto filter_box = std::make_unique<BBox>("filterbox");
  filter_box->SetLabel(B_TRANSLATE("Filter"));
  auto filter_view =
      std::make_unique<FilterView>("filterview", BViewFlag::WillDraw);
  filter_view_ = filter_view.get();

  // QuickTracker
  auto qt_box = std::make_unique<BBox>("qtbox");
  qt_box->SetLabel(B_TRANSLATE("QuickTracker"));
  auto qt_item = std::make_unique<QTNetWorthItem>("networth");

  BLayoutBuilder::Group<>(filter_box.get(), BOrientation::Vertical, 0)
      .SetInsets(kUseDefaultSpacing, kUseBigSpacing, kUseDefaultSpacing,
                 kUseDefaultSpacing)
      .Add(std::move(filter_view));

  BLayoutBuilder::Group<>(qt_box.get(), BOrientation::Vertical, 0)
      .SetInsets(kUseDefaultSpacing, kUseBigSpacing, kUseDefaultSpacing,
                 kUseDefaultSpacing)
      .Add(std::move(qt_item))
      .AddGlue(10);

  BLayoutBuilder::Group<>(this, BOrientation::Vertical, 0)
      .SetInsets(kUseDefaultSpacing, 0, kUseDefaultSpacing, kUseDefaultSpacing)
      .AddGroup(BOrientation::Horizontal)
      .AddGroup(BOrientation::Vertical, 0)
      .Add(std::move(account_label))
      .Add(std::move(account_scroller), 2)
      .AddStrut(kUseDefaultSpacing)
      .Add(std::move(filter_box))
      .AddStrut(kUseDefaultSpacing)
      .Add(std::move(qt_box))
      .End()
      .AddGroup(BOrientation::Vertical, 0)
      .Add(std::move(transaction_label))
      .Add(std::move(transaction_view))
      .Add(std::move(check_view))
      .End()
      .End();
}

RegisterView::~RegisterView() {
  for (int32 i = 0; i < database().count_accounts(); i++) {
    Account* acc = database().account_at(i);
    acc->remove_observer(this);
  }
  database().remove_observer(check_view_);
  database().remove_observer(transaction_view_);
  database().remove_observer(this);
}

void RegisterView::AttachedToWindow() {
  account_view_->SetTarget(this);
  filter_view_->set_messenger(BMessenger(this));
  set_notify_target(this);

  if (selected_acc_ > account_view_->CountItems() || selected_acc_ < 0) {
    selected_acc_ = 0;
  }

  account_view_->Select(selected_acc_);

  check_view_->MakeFocus(true);
}

void RegisterView::MessageReceived(BMessage* msg) {
  if (dispatch_notification(msg)) {
    return;
  }

  switch (msg->what) {
    case m_select_account: {
      if (account_view_->CurrentSelection() < 0) {
        break;
      }
      database().set_current_account(account_view_->CurrentSelection());
      check_view_->set_fields_enabled(
          !database().current_account()->is_closed());

      break;
    }
    case m_filter: {
      if (filter_view_->is_empty()) {
        transactionlabel_->SetText(B_TRANSLATE("Transactions"));
      } else {
        transactionlabel_->SetText(B_TRANSLATE("Transactions (filtered)"));
      }
      transaction_view_->MessageReceived(msg);
      break;
    }
    case m_show_account_settings: {
      if (Window() != nullptr) {
        std::ignore = Window()->PostMessage(m_show_account_settings);
      }
      break;
    }
    default: {
      BView::MessageReceived(msg);
      break;
    }
  }
}

void RegisterView::handle_notify(const uint64& value, const BMessage* msg) {
  if ((value & watch_account) != 0U) {
    handle_account_notify(value, msg);
  } else if ((value & watch_transaction) != 0U) {
    if (((value & watch_create) != 0U) || ((value & watch_delete) != 0U) ||
        ((value & watch_change) != 0U)) {
      account_view_->Invalidate();
    }
  } else if ((value & watch_locale) != 0U) {
    for (int32 i = 0; i < account_view_->CountItems(); i++) {
      auto* listitem = dynamic_cast<AccountListItem*>(account_view_->ItemAt(i));
      if (listitem != nullptr) {
        account_view_->InvalidateItem(i);
      }
    }
  }
}

void RegisterView::handle_account_notify(const uint64& value,
                                         const BMessage* msg) {
  if (msg == nullptr || !msg->HasPointer("item")) {
    return;
  }
  auto* acc = account_from_pointer(msg->GetPointer("item", nullptr));
  if (acc == nullptr) {
    return;
  }

  if ((value & watch_create) != 0U) {
    account_view_->AddItem(std::make_unique<AccountListItem>(acc));
    if (account_view_->CountItems() == 1) {
      account_view_->Select(0);
    }
    acc->add_observer(this);
  } else if ((value & watch_delete) != 0U) {
    // NewGUI port: the account has left the database when the
    // notification arrives, so its item is found by the account
    // (Haiku: gDatabase.IndexOf(acc))
    const int32 index = index_of_account(*account_view_, acc);
    if (index >= 0) {
      account_view_->RemoveItem(index);
    }
    account_view_->Select(0);
  } else if ((value & watch_change) != 0U) {
    const int32 index = index_of_account(*account_view_, acc);
    if (index >= 0) {
      account_view_->InvalidateItem(index);
    }
    check_view_->set_fields_enabled(!acc->is_closed());
  }
}

void RegisterView::select_account(const int32& index) {
  if (index < 0 || index > account_view_->CountItems() - 1) {
    return;
  }

  account_view_->Select(index);
}

void RegisterView::set_check_fields(const TransactionData& data) {
  std::string amount;
  current_locale().currency_to_string(data.amount().absolute_value(), amount);

  std::string date;
  Locale::date_to_string(get_current_date(), date);

  check_view_->set_fields(date.c_str(), data.type().type(), data.payee(),
                          amount.c_str(), data.name_at(0), data.memo_at(0));

  auto* date_box =
      dynamic_cast<BTextControl*>(check_view_->FindView("dateentry"));
  date_box->TextView()->MakeFocus(true);
}

}  // namespace capitalbe_app
