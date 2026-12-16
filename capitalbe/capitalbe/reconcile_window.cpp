/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  bitigchi (Emir Sari)
 *  dospuntos (Johan Wagenheim)
 *  fantoro
 *  humdinger (Joachim Seemer)
 *  raefaldhia (Raefaldhi Amartya Junior)
 */
#include <capitalbe/reconcile_window.hpp>

#include <capitalbe/account.hpp>
#include <capitalbe/calendar_button.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/currency_box.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/date_box.hpp>
#include <capitalbe/help.hpp>
#include <capitalbe/msg_defs.hpp>
#include <capitalbe/notifier.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/preferences.hpp>
#include <capitalbe/reconcile_item.hpp>
#include <capitalbe/time_support.hpp>
#include <capitalbe/transaction.hpp>

#include <libngui/Alert.hpp>
#include <libngui/AppDefs.hpp>
#include <libngui/Button.hpp>
#include <libngui/Catalog.hpp>
#include <libngui/Font.hpp>
#include <libngui/GridLayout.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/LayoutUtils.hpp>
#include <libngui/ListView.hpp>
#include <libngui/Message.hpp>
#include <libngui/MessageFilter.hpp>
#include <libngui/ScrollView.hpp>
#include <libngui/SeparatorView.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Rect.hpp>
#include <libngui/gfx/Size.hpp>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <memory>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "ReconcileWindow"

using namespace ngui;

namespace capitalbe_app {

constexpr std::uint32_t m_toggle_deposit = ngui::FourCharCode("tgdp");
constexpr std::uint32_t m_toggle_charge = m_toggle_deposit + 1;
constexpr std::uint32_t m_set_balances = m_toggle_charge + 1;
constexpr std::uint32_t m_format_amount = m_set_balances + 1;
constexpr std::uint32_t m_reconcile = m_format_amount + 1;
constexpr std::uint32_t m_reset = m_reconcile + 1;
constexpr std::uint32_t m_autoreconcile = m_reset + 1;

ReconcileWindow::ReconcileWindow(const gfx::Rect frame, Account* account)
    : BWindow(frame, "", BWindowLook::Titled, BWindowFeel::Normal,
              BWindowFlag::NotZoomable),
      current_date_(get_current_date()) {
  std::string temp;

  // NewGUI port: notifications arrive as messages on this window's thread
  set_notify_target(this);

  if (account != nullptr) {
    temp = B_TRANSLATE("Reconcile:");
    temp += " ";
    temp += account->name();
    SetTitle(temp);
    database().add_observer(this);
  }
  account_ = account;

  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE; there is no B_NOT_MINIMIZABLE
  AddShortcut(keys::kEscape, BModifier::NoCommand,
              std::make_unique<BMessage>(kQuitRequested));
  AddShortcut('W', BModifier::Command,
              std::make_unique<BMessage>(kQuitRequested));
  AddShortcut('Q', BModifier::Command,
              std::make_unique<BMessage>(kQuitRequested));

  const BFont plain_font = BFont::Plain();

  auto date_label = std::make_unique<BStringView>(
      "datelabel", B_TRANSLATE_CONTEXT("Date", "CommonTerms"));
  std::string datestr;
  Locale::date_to_string(current_date_, datestr);
  // NewGUI port: the boxes send M_NEXT_FIELD … to themselves (their
  // AttachedToWindow()), which pass them on to this window
  auto date =
      std::make_unique<DateBox>("dateentry", nullptr, datestr.c_str(), nullptr);
  date_ = date.get();

  auto calendar_button = std::make_unique<CalendarButton>(date_);

  float maxwidth = 0;
  std::string label(B_TRANSLATE("Starting balance"));
  auto opening =
      std::make_unique<CurrencyBox>("starting", label.c_str(), "",
                                    std::make_unique<BMessage>(m_set_balances));
  opening_ = opening.get();
  opening_->validate(true);
  maxwidth = std::max(maxwidth, plain_font.StringWidth(label));

  label = B_TRANSLATE("Ending balance");
  auto closing = std::make_unique<CurrencyBox>(
      "closing", label.c_str(), "", std::make_unique<BMessage>(m_set_balances));
  closing_ = closing.get();
  closing_->validate(true);
  maxwidth = std::max(maxwidth, plain_font.StringWidth(label));

  label = B_TRANSLATE("Bank charges");
  auto charges = std::make_unique<CurrencyBox>(
      "charges", label.c_str(), "",
      std::make_unique<BMessage>(m_format_amount));
  charges_ = charges.get();
  charges_->validate(true);
  maxwidth = std::max(maxwidth, plain_font.StringWidth(label));

  label = B_TRANSLATE("Interest earned");
  auto interest = std::make_unique<CurrencyBox>(
      "interest", label.c_str(), "",
      std::make_unique<BMessage>(m_format_amount));
  interest_ = interest.get();
  interest_->validate(true);
  maxwidth = std::max(maxwidth, plain_font.StringWidth(label));

  auto deposit_list = std::make_unique<BListView>(
      "depositlist", BListViewType::SingleSelection);
  deposit_list_ = deposit_list.get();
  deposit_list_->SetFlags(deposit_list_->Flags() |
                          BViewFlag::FullUpdateOnResize);
  deposit_list_->SetInvocationMessage(
      std::make_unique<BMessage>(m_toggle_deposit));
  auto dep_scroll = std::make_unique<BScrollView>(
      "fDepScroll", std::move(deposit_list), BViewFlags{}, false, true);
  dep_scroll_ = dep_scroll.get();

  auto charge_list =
      std::make_unique<BListView>("chargelist", BListViewType::SingleSelection);
  charge_list_ = charge_list.get();
  charge_list_->SetFlags(deposit_list_->Flags() |
                         BViewFlag::FullUpdateOnResize);
  charge_list_->SetInvocationMessage(
      std::make_unique<BMessage>(m_toggle_charge));
  auto charge_scroll = std::make_unique<BScrollView>(
      "fChargeScroll", std::move(charge_list), BViewFlags{}, false, true);
  charge_scroll_ = charge_scroll.get();

  std::string total;

  current_locale().currency_to_string(deposit_total_, total);
  temp = B_TRANSLATE("Total deposits:");
  temp += " " + total;

  auto dep_label = std::make_unique<BStringView>("deplabel", temp);
  dep_label_ = dep_label.get();
  dep_label_->SetAlignment(BHorizontalAlignment::Center);
  dep_label_->SetExplicitSize(
      gfx::Size{.w = plain_font.StringWidth(temp) +
                     plain_font.StringWidth("100.00.000,00"),
                .h = kSizeUnset});

  current_locale().currency_to_string(charge_total_, total);
  temp = B_TRANSLATE("Total charges:");
  temp += " " + total;
  auto charge_label = std::make_unique<BStringView>("chargelabel", temp);
  charge_label_ = charge_label.get();
  charge_label_->SetAlignment(BHorizontalAlignment::Center);
  charge_label_->SetExplicitSize(
      gfx::Size{.w = plain_font.StringWidth(temp) +
                     plain_font.StringWidth("100.000.000,00"),
                .h = kSizeUnset});

  auto reconcile =
      std::make_unique<BButton>("reconcile", B_TRANSLATE("Reconcile"),
                                std::make_unique<BMessage>(m_reconcile));
  reconcile_ = reconcile.get();
  auto cancel =
      std::make_unique<BButton>("cancel", B_TRANSLATE("Cancel"),
                                std::make_unique<BMessage>(kQuitRequested));
  cancel_ = cancel.get();
  auto reset = std::make_unique<BButton>("reset", B_TRANSLATE("Reset"),
                                         std::make_unique<BMessage>(m_reset));
  reset_ = reset.get();
  auto auto_reconcile =
      std::make_unique<BButton>("autoreconcile", B_TRANSLATE("Quick balance"),
                                std::make_unique<BMessage>(m_autoreconcile));
  auto_reconcile_ = auto_reconcile.get();

  auto help_button = std::make_unique<HelpButton>("reconcile.html", nullptr);
  help_button_ = help_button.get();

  account_->get_locale().currency_to_string(total_ + difference_, total);
  temp = replace_first(B_TRANSLATE("Unreconciled total: %s"), "%s", total);
  auto total_label = std::make_unique<BStringView>("totallabel", temp);
  total_label_ = total_label.get();
  total_label_->SetAlignment(BHorizontalAlignment::Center);

  account->do_for_each_transaction(add_reconcile_items, this);

  date_->MakeFocus(true);

  auto calendar_widget =
      std::make_unique<BView>("calendarwidget", BViewFlag::WillDraw);
  BLayoutBuilder::Group<>(calendar_widget.get(), BOrientation::Horizontal, -2)
      .Add(std::move(date))
      .Add(std::move(calendar_button));

  // NewGUI port: the label's layout item of each box takes the box
  // (TakeView()); the grid is built in place (no BGridLayoutBuilder)
  auto label_item = [](std::unique_ptr<BTextControl> control) {
    auto item = control->CreateLabelLayoutItem();
    std::ignore = item->TakeView(std::move(control));
    return item;
  };
  BGridLayout* grid_layout = nullptr;

  BLayoutBuilder::Group<>(this, BOrientation::Vertical)
      .SetInsets(kUseDefaultSpacing)
      .AddGrid(kUseDefaultSpacing, 1.0F)
      .GetLayout(&grid_layout)
      .Add(std::move(date_label), 0, 0)
      .Add(std::move(calendar_widget), 0, 1)
      .Add(label_item(std::move(opening)), 1, 0)
      .Add(opening_->CreateTextViewLayoutItem(), 1, 1)
      .Add(label_item(std::move(closing)), 2, 0)
      .Add(closing_->CreateTextViewLayoutItem(), 2, 1)
      .Add(label_item(std::move(charges)), 3, 0)
      .Add(charges_->CreateTextViewLayoutItem(), 3, 1)
      .Add(label_item(std::move(interest)), 4, 0)
      .Add(interest_->CreateTextViewLayoutItem(), 4, 1)
      .End()
      .Add(std::make_unique<BSeparatorView>(BOrientation::Horizontal,
                                            BBorderStyle::Plain))
      .AddGrid(kUseDefaultSpacing, 1.0F)
      .Add(std::move(dep_label), 0, 0)
      .Add(std::move(dep_scroll), 0, 1)
      .Add(std::move(charge_label), 1, 0)
      .Add(std::move(charge_scroll), 1, 1)
      .End()
      .AddGroup(BOrientation::Horizontal)
      .Add(std::move(total_label))
      .End()
      .Add(std::make_unique<BSeparatorView>(BOrientation::Horizontal,
                                            BBorderStyle::Plain))
      .AddGroup(BOrientation::Horizontal)
      .Add(std::move(auto_reconcile))
      .Add(std::move(help_button))
      .AddGlue()
      .Add(std::move(reset))
      .AddGlue()
      .Add(std::move(cancel))
      .Add(std::move(reconcile))
      .End();

  for (int32 i = 0; i < grid_layout->CountColumns(); i++) {
    grid_layout->SetMinColumnWidth(i, maxwidth);
  }
}

ReconcileWindow::~ReconcileWindow() {
  // NewGUI port: also here, in case the window goes without QuitRequested()
  database().remove_observer(this);

  prefs_lock().Lock();
  std::ignore = preferences().SetRect("reconcileframe", Frame());
  prefs_lock().Unlock();
}

void ReconcileWindow::MessageReceived(BMessage* msg) {
  if (dispatch_notification(msg)) {
    return;
  }

  switch (msg->what) {
    case m_previous_field: {
      handle_previous_field();
      break;
    }
    case m_next_field: {
      handle_next_field();
      break;
    }
    case m_reconcile: {
      handle_reconcile();
      break;
    }
    case m_reset: {
      handle_reset();
      break;
    }
    case m_toggle_deposit: {
      handle_toggle_deposit();
      break;
    }
    case m_toggle_charge: {
      handle_toggle_charge();
      break;
    }
    case m_set_balances: {
      handle_set_balances();
      break;
    }
    case m_format_amount: {
      charges_->validate(true);
      interest_->validate(true);
      break;
    }
    case m_autoreconcile: {
      auto_reconcile();
      const BMessage notify;
      account_->notify(watch_redraw | watch_account, &notify);

      break;
    }
    default:
      BWindow::MessageReceived(msg);
  }
}

void ReconcileWindow::handle_previous_field() {
  if (date_->TextView()->IsFocus()) {
    reconcile_->MakeFocus(true);
  } else if (opening_->TextView()->IsFocus()) {
    date_->MakeFocus(true);
  } else if (closing_->TextView()->IsFocus()) {
    opening_->MakeFocus(true);
  } else if (charges_->TextView()->IsFocus()) {
    closing_->MakeFocus(true);
  } else if (interest_->TextView()->IsFocus()) {
    charges_->MakeFocus(true);
  }
}

void ReconcileWindow::handle_next_field() {
  if (date_->TextView()->IsFocus()) {
    opening_->MakeFocus(true);
  } else if (opening_->TextView()->IsFocus()) {
    closing_->MakeFocus(true);
  } else if (closing_->TextView()->IsFocus()) {
    charges_->MakeFocus(true);
  } else if (charges_->TextView()->IsFocus()) {
    interest_->MakeFocus(true);
  } else if (interest_->TextView()->IsFocus()) {
    deposit_list_->MakeFocus(true);
  }
}

void ReconcileWindow::handle_reconcile() {
  apply_charges_and_interest();

  int32 i = 0;
  ReconcileItem* item = nullptr;
  for (i = 0; i < deposit_list_->CountItems(); i++) {
    item = dynamic_cast<ReconcileItem*>(deposit_list_->ItemAt(i));
    if (item->is_reconciled()) {
      item->sync_to_transaction();
    }
  }

  for (i = 0; i < charge_list_->CountItems(); i++) {
    item = dynamic_cast<ReconcileItem*>(charge_list_->ItemAt(i));
    if (item->is_reconciled()) {
      item->sync_to_transaction();
    }
  }

  const BMessage notify;
  account_->notify(watch_redraw | watch_account, &notify);
  std::ignore = PostMessage(kQuitRequested);
}

void ReconcileWindow::handle_reset() {
  int32 i = 0;
  ReconcileItem* item = nullptr;
  for (i = 0; i < deposit_list_->CountItems(); i++) {
    item = dynamic_cast<ReconcileItem*>(deposit_list_->ItemAt(i));
    if (item->is_reconciled()) {
      item->revert_transaction();
      deposit_list_->InvalidateItem(i);
    }
  }

  for (i = 0; i < charge_list_->CountItems(); i++) {
    item = dynamic_cast<ReconcileItem*>(charge_list_->ItemAt(i));
    if (item->is_reconciled()) {
      item->revert_transaction();
      charge_list_->InvalidateItem(i);
    }
  }
}

void ReconcileWindow::handle_toggle_deposit() {
  const int32 index = deposit_list_->CurrentSelection();
  auto* selection = dynamic_cast<ReconcileItem*>(deposit_list_->ItemAt(index));
  if (selection != nullptr) {
    if (selection->is_reconciled()) {
      selection->set_reconciled(false);
      deposit_total_ -= selection->get_transaction()->amount();
      total_ -= selection->get_transaction()->amount();
    } else {
      selection->set_reconciled(true);
      deposit_total_ += selection->get_transaction()->amount();
      total_ += selection->get_transaction()->amount();
    }
    deposit_list_->InvalidateItem(index);

    std::string label;
    account_->get_locale().currency_to_string(deposit_total_, label);
    std::string temp =
        replace_first(B_TRANSLATE("Total deposits: %s"), "%s", label);
    dep_label_->SetText(temp);

    account_->get_locale().currency_to_string(total_ + difference_, label);
    temp = replace_first(B_TRANSLATE("Unreconciled total: %s"), "%s", label);
    total_label_->SetText(temp);

    if ((total_ + difference_) == 0) {
      reconcile_->SetEnabled(true);
    } else {
      reconcile_->SetEnabled(false);
    }
  }
}

void ReconcileWindow::handle_toggle_charge() {
  const int32 index = charge_list_->CurrentSelection();
  auto* selection = dynamic_cast<ReconcileItem*>(charge_list_->ItemAt(index));
  if (selection != nullptr) {
    if (selection->is_reconciled()) {
      selection->set_reconciled(false);
      charge_total_ += selection->get_transaction()->amount();
      total_ -= selection->get_transaction()->amount();
    } else {
      selection->set_reconciled(true);
      charge_total_ -= selection->get_transaction()->amount();
      total_ += selection->get_transaction()->amount();
    }
    charge_list_->InvalidateItem(index);

    std::string label;
    account_->get_locale().currency_to_string(charge_total_, label);
    std::string temp =
        replace_first(B_TRANSLATE("Total charges: %s"), "%s", label);
    charge_label_->SetText(temp);

    account_->get_locale().currency_to_string(total_ + difference_, label);
    temp = replace_first(B_TRANSLATE("Unreconciled total: %s"), "%s", label);
    total_label_->SetText(temp);

    if ((total_ + difference_) == 0) {
      reconcile_->SetEnabled(true);
    } else {
      reconcile_->SetEnabled(false);
    }
  }
}

void ReconcileWindow::handle_set_balances() {
  Fixed fixed;
  Fixed fixed2;
  if (current_locale().string_to_currency(std::string(opening_->Text()).c_str(),
                                          fixed) != Status::ok ||
      current_locale().string_to_currency(std::string(closing_->Text()).c_str(),
                                          fixed2) != Status::ok) {
    return;
  }

  difference_ = fixed - fixed2;

  std::string label;
  current_locale().currency_to_string(total_ + difference_, label);
  label.insert(0, " ");
  label.insert(0, "Unreconciled total:");
  total_label_->SetText(label);

  if ((total_ + difference_) == 0) {
    reconcile_->SetEnabled(true);
  } else {
    reconcile_->SetEnabled(false);
  }

  opening_->validate(true);
  closing_->validate(true);
}

void ReconcileWindow::handle_notify(const uint64& value, const BMessage* msg) {
  // NewGUI port: runs on this window's thread (dispatch_notification()), so
  // the window is not locked any more

  // This should prevent a rather spectacular slowdown if the user decides to
  // import some accounts while reconciling. Bizarre and unthinkable, but people
  // is people. :P
  if ((value & watch_mass_edit) != 0U) {
    if (is_watching(watch_transaction)) {
      remove_watch(watch_all);
      add_watch(watch_mass_edit);
    } else {
      add_watch(watch_all);
    }

    return;
  }

  Account* acc = nullptr;
  if (((value & watch_account) != 0U) && ((value & watch_delete) != 0U)) {
    if (auto item = msg->FindPointer("item"); item.has_value()) {
      acc = account_from_pointer(*item);
      if (acc == account_) {
        std::ignore = PostMessage(kQuitRequested);
      }
    }
  } else if ((value & watch_transaction) != 0U) {
    if ((value & watch_delete) != 0U) {
      transaction_deleted(msg);
    } else if ((value & watch_create) != 0U) {
      transaction_created(msg);
    }
  }
}

void ReconcileWindow::transaction_deleted(const BMessage* msg) {
  if (auto found_id = msg->FindInt32("id"); found_id.has_value()) {
    const auto id = static_cast<uint32>(*found_id);
    ReconcileItem* deleteditem = nullptr;
    BListView* itemlist = nullptr;

    deleteditem = find_item_for_id(deposit_list_, id);
    if (deleteditem != nullptr) {
      itemlist = deposit_list_;
    } else {
      deleteditem = find_item_for_id(charge_list_, id);
      if (deleteditem != nullptr) {
        itemlist = charge_list_;
      } else {
        show_bug("No list for ID in ReconcileWindow::HandleNotify");
        return;
      }
    }

    // the list gives the item back; dropping it deletes it
    std::ignore = itemlist->RemoveItem(deleteditem);
  }
}

void ReconcileWindow::transaction_created(const BMessage* msg) {
  auto accountid = msg->FindInt32("accountid");
  if (!accountid.has_value() ||
      static_cast<uint32>(*accountid) != account_->get_id()) {
    return;
  }

  // NewGUI port: the notification carries the transaction's ID (was
  // a pointer to it in "item")
  TransactionData data;
  if (auto id = msg->FindInt32("id");
      id.has_value() &&
      database().get_transaction(static_cast<uint32>(*id),
                                 static_cast<uint32>(*accountid), data)) {
    auto newitem = std::make_unique<ReconcileItem>(data);

    if (data.type().type_code() == TransactionTypeCode::dep) {
      insert_transaction_item(deposit_list_, std::move(newitem));
    } else {
      insert_transaction_item(charge_list_, std::move(newitem));
    }
  }
}

bool ReconcileWindow::QuitRequested() {
  database().remove_observer(this);
  return true;
}

void ReconcileWindow::apply_charges_and_interest() {
  const std::string date(date_->Text());
  const std::string charges(charges_->Text());
  const std::string interests(interest_->Text());

  Fixed charge;
  if (!charges.empty() && current_locale().string_to_currency(
                              charges.c_str(), charge) == Status::ok) {
    TransactionData chargetrans(account_, date.c_str(), "ATM",
                                B_TRANSLATE("Bank charge"), charges.c_str(),
                                B_TRANSLATE("Bank charge"), nullptr,
                                TransactionStatus::reconciled);
    database().add_transaction(chargetrans);
  }

  Fixed interest;
  if (!interests.empty() && current_locale().string_to_currency(
                                interests.c_str(), interest) == Status::ok) {
    TransactionData interesttrans(account_, date.c_str(), B_TRANSLATE("DEP"),
                                  B_TRANSLATE("Account interest"),
                                  interests.c_str(),
                                  B_TRANSLATE("Account interest"), nullptr,
                                  TransactionStatus::reconciled);
    database().add_transaction(interesttrans);
  }
}

bool ReconcileWindow::auto_reconcile() {
  // We are going to attempt to automatically reconcile the account. We will do
  // this by adding up the values of all transactions unreconciled before the
  // statement date. If they balance, we can notify the user that we were
  // successful and we've saved him/her quite a bit of time in finance handling.
  // If not, we can tell the user that it failed and the conditions under which
  // it works.
  time_t statdate = 0;
  int32 i = 0;
  ReconcileItem* item = nullptr;
  const std::string date(date_->Text());
  const std::string charges(charges_->Text());
  const std::string interests(interest_->Text());

  if (Locale::string_to_date(date.c_str(), statdate) != Status::ok) {
    // Do we have an empty date box?
    if (date.empty()) {
      show_alert(B_TRANSLATE("Date is missing"),
                 B_TRANSLATE("You need to enter the date for the statement to "
                             "'Quick balance'."));
      return false;
    }
  }

  Fixed dep;
  Fixed chrg;
  const Fixed chk;
  Fixed bankchrg;
  Fixed interest;
  std::vector<ReconcileItem*> list;

  if (!charges.empty()) {
    if (current_locale().string_to_currency(charges.c_str(), bankchrg) ==
        Status::ok) {
      bankchrg.invert();
    } else {
      show_alert(
          B_TRANSLATE(
              "CapitalBe didn't understand the amount for 'Bank charges'"),
          B_TRANSLATE(
              "There may be a typo or the wrong kind of currency symbol "
              "for this account."));
      return false;
    }
  }

  if (!interests.empty()) {
    if (current_locale().string_to_currency(interests.c_str(), interest) !=
        Status::ok) {
      show_alert(
          B_TRANSLATE(
              "CapitalBe didn't understand the amount for 'Interest earned'"),
          B_TRANSLATE(
              "There may be a typo or the wrong kind of currency symbol "
              "for this account."));
      return false;
    }
  }

  for (i = 0; i < deposit_list_->CountItems(); i++) {
    item = dynamic_cast<ReconcileItem*>(deposit_list_->ItemAt(i));
    if (item->get_transaction()->date() >= statdate) {
      break;
    }

    if (!item->is_reconciled()) {
      dep += item->get_transaction()->amount();
      list.push_back(item);
    }
  }

  for (i = 0; i < charge_list_->CountItems(); i++) {
    item = dynamic_cast<ReconcileItem*>(charge_list_->ItemAt(i));
    if (item->get_transaction()->date() >= statdate) {
      break;
    }

    if (!item->is_reconciled()) {
      chrg += item->get_transaction()->amount();
      list.push_back(item);
    }
  }

  if (dep + chk + chrg + bankchrg + interest + difference_ == 0) {
    for (ReconcileItem* reconciled : list) {
      reconciled->set_reconciled(true);
    }
    apply_charges_and_interest();
    show_alert(B_TRANSLATE("Success!"),
               B_TRANSLATE("Quick balance successful!"), BAlertType::Idea);
    std::ignore = PostMessage(kQuitRequested);
    return true;
  }

  show_alert(
      B_TRANSLATE("Couldn't Quick balance"),
      B_TRANSLATE(
          "Quick balance failed. This doesn't mean "
          "that you did something wrong - it's just that 'Quick balance' "
          "works on "
          "simpler cases in balancing an account than this one. Sorry."));
  return false;
}

ReconcileItem* ReconcileWindow::find_item_for_id(BListView* target,
                                                 const uint32& id) {
  for (int32 i = 0; i < target->CountItems(); i++) {
    auto* temp = dynamic_cast<ReconcileItem*>(target->ItemAt(i));
    if (temp->get_transaction()->get_id() == id) {
      return temp;
    }
  }
  return nullptr;
}

void ReconcileWindow::insert_transaction_item(
    BListView* target, std::unique_ptr<ReconcileItem> item) {
  TransactionData* itemdata = item->get_transaction();

  for (int32 i = 0; i < target->CountItems(); i++) {
    auto* temp = dynamic_cast<ReconcileItem*>(target->ItemAt(i));
    TransactionData* tempdata = temp->get_transaction();

    if (itemdata->date() < tempdata->date() ||
        (itemdata->date() == tempdata->date() &&
         strcmp(itemdata->payee(), tempdata->payee()) <= 0)) {
      target->AddItem(std::move(item), i);
      return;
    }
  }

  target->AddItem(std::move(item));
}

void add_reconcile_items(const TransactionData& data, void* ptr) {
  if (data.status() == TransactionStatus::reconciled) {
    return;
  }

  auto* win = static_cast<ReconcileWindow*>(ptr);

  switch (data.type().type_code()) {
    case TransactionTypeCode::dep: {
      win->deposit_list_->AddItem(std::make_unique<ReconcileItem>(data));
      break;
    }

    case TransactionTypeCode::atm:
    case TransactionTypeCode::xfer:
    default: {
      win->charge_list_->AddItem(std::make_unique<ReconcileItem>(data));
      break;
    }
  }
}

}  // namespace capitalbe_app
