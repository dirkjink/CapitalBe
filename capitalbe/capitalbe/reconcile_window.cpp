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

#include <libngui/app_defs.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/gfx/size.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/layout/grid_layout.hpp>
#include <libngui/layout/layout_builder.hpp>
#include <libngui/layout/layout_utils.hpp>
#include <libngui/locale/catalog.hpp>
#include <libngui/message.hpp>
#include <libngui/message_filter.hpp>
#include <libngui/text/font.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/alert.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/widgets/list_view.hpp>
#include <libngui/widgets/scroll_view.hpp>
#include <libngui/widgets/separator.hpp>
#include <libngui/widgets/text_field.hpp>
#include <libngui/widgets/text_view.hpp>
#include <libngui/window.hpp>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <memory>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

// The context of LIBNGUI_TRANSLATE() in this file.
constexpr const char* translation_context = "ReconcileWindow";

using namespace ngui;

namespace capitalbe_app {

constexpr std::uint32_t m_toggle_deposit = ngui::four_char_code("tgdp");
constexpr std::uint32_t m_toggle_charge = m_toggle_deposit + 1;
constexpr std::uint32_t m_set_balances = m_toggle_charge + 1;
constexpr std::uint32_t m_format_amount = m_set_balances + 1;
constexpr std::uint32_t m_reconcile = m_format_amount + 1;
constexpr std::uint32_t m_reset = m_reconcile + 1;
constexpr std::uint32_t m_autoreconcile = m_reset + 1;

ReconcileWindow::ReconcileWindow(const gfx::Rect frame, Account* account)
    : Window(frame, "", WindowLook::titled, WindowFeel::normal,
             WindowFlag::not_zoomable),
      current_date_(get_current_date()) {
  std::string temp;

  // NewGUI port: notifications arrive as messages on this window's thread
  set_notify_target(this);

  if (account != nullptr) {
    temp = LIBNGUI_TRANSLATE("Reconcile:");
    temp += " ";
    temp += account->name();
    set_title(temp);
    database().add_observer(this);
  }
  account_ = account;

  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE; there is no B_NOT_MINIMIZABLE
  add_shortcut(keys::escape, Modifier::no_command,
               std::make_unique<Message>(msg_quit_requested));
  add_shortcut('W', Modifier::command,
               std::make_unique<Message>(msg_quit_requested));
  add_shortcut('Q', Modifier::command,
               std::make_unique<Message>(msg_quit_requested));

  const text::Font plain_font = text::Font::plain();

  auto date_label = std::make_unique<widgets::Label>(
      "datelabel", LIBNGUI_TRANSLATE_CONTEXT("Date", "CommonTerms"));
  std::string datestr;
  Locale::date_to_string(current_date_, datestr);
  // NewGUI port: the boxes send M_NEXT_FIELD … to themselves (their
  // attached_to_window()), which pass them on to this window
  auto date =
      std::make_unique<DateBox>("dateentry", nullptr, datestr.c_str(), nullptr);
  date_ = date.get();

  auto calendar_button = std::make_unique<CalendarButton>(date_);

  float maxwidth = 0;
  std::string label(LIBNGUI_TRANSLATE("Starting balance"));
  auto opening = std::make_unique<CurrencyBox>(
      "starting", label.c_str(), "", std::make_unique<Message>(m_set_balances));
  opening_ = opening.get();
  opening_->validate(true);
  maxwidth = std::max(maxwidth, plain_font.string_width(label));

  label = LIBNGUI_TRANSLATE("Ending balance");
  auto closing = std::make_unique<CurrencyBox>(
      "closing", label.c_str(), "", std::make_unique<Message>(m_set_balances));
  closing_ = closing.get();
  closing_->validate(true);
  maxwidth = std::max(maxwidth, plain_font.string_width(label));

  label = LIBNGUI_TRANSLATE("Bank charges");
  auto charges = std::make_unique<CurrencyBox>(
      "charges", label.c_str(), "", std::make_unique<Message>(m_format_amount));
  charges_ = charges.get();
  charges_->validate(true);
  maxwidth = std::max(maxwidth, plain_font.string_width(label));

  label = LIBNGUI_TRANSLATE("Interest earned");
  auto interest =
      std::make_unique<CurrencyBox>("interest", label.c_str(), "",
                                    std::make_unique<Message>(m_format_amount));
  interest_ = interest.get();
  interest_->validate(true);
  maxwidth = std::max(maxwidth, plain_font.string_width(label));

  auto deposit_list = std::make_unique<widgets::ListView>(
      "depositlist", widgets::ListViewType::single_selection);
  deposit_list_ = deposit_list.get();
  deposit_list_->set_flags(deposit_list_->flags() |
                           ViewFlag::full_update_on_resize);
  deposit_list_->set_invocation_message(
      std::make_unique<Message>(m_toggle_deposit));
  auto dep_scroll = std::make_unique<widgets::ScrollView>(
      "fDepScroll", std::move(deposit_list), ViewFlags{}, false, true);
  dep_scroll_ = dep_scroll.get();

  auto charge_list = std::make_unique<widgets::ListView>(
      "chargelist", widgets::ListViewType::single_selection);
  charge_list_ = charge_list.get();
  charge_list_->set_flags(deposit_list_->flags() |
                          ViewFlag::full_update_on_resize);
  charge_list_->set_invocation_message(
      std::make_unique<Message>(m_toggle_charge));
  auto charge_scroll = std::make_unique<widgets::ScrollView>(
      "fChargeScroll", std::move(charge_list), ViewFlags{}, false, true);
  charge_scroll_ = charge_scroll.get();

  std::string total;

  current_locale().currency_to_string(deposit_total_, total);
  temp = LIBNGUI_TRANSLATE("Total deposits:");
  temp += " " + total;

  auto dep_label = std::make_unique<widgets::Label>("deplabel", temp);
  dep_label_ = dep_label.get();
  dep_label_->set_alignment(layout::HorizontalAlignment::center);
  dep_label_->set_explicit_size(gfx::Size{
      plain_font.string_width(temp) + plain_font.string_width("100.00.000,00"),
      layout::size_unset});

  current_locale().currency_to_string(charge_total_, total);
  temp = LIBNGUI_TRANSLATE("Total charges:");
  temp += " " + total;
  auto charge_label = std::make_unique<widgets::Label>("chargelabel", temp);
  charge_label_ = charge_label.get();
  charge_label_->set_alignment(layout::HorizontalAlignment::center);
  charge_label_->set_explicit_size(gfx::Size{
      plain_font.string_width(temp) + plain_font.string_width("100.000.000,00"),
      layout::size_unset});

  auto reconcile = std::make_unique<widgets::Button>(
      "reconcile", LIBNGUI_TRANSLATE("Reconcile"),
      std::make_unique<Message>(m_reconcile));
  reconcile_ = reconcile.get();
  auto cancel = std::make_unique<widgets::Button>(
      "cancel", LIBNGUI_TRANSLATE("Cancel"),
      std::make_unique<Message>(msg_quit_requested));
  cancel_ = cancel.get();
  auto reset = std::make_unique<widgets::Button>(
      "reset", LIBNGUI_TRANSLATE("Reset"), std::make_unique<Message>(m_reset));
  reset_ = reset.get();
  auto auto_reconcile = std::make_unique<widgets::Button>(
      "autoreconcile", LIBNGUI_TRANSLATE("Quick balance"),
      std::make_unique<Message>(m_autoreconcile));
  auto_reconcile_ = auto_reconcile.get();

  auto help_button = std::make_unique<HelpButton>("reconcile.html", nullptr);
  help_button_ = help_button.get();

  account_->get_locale().currency_to_string(total_ + difference_, total);
  temp =
      replace_first(LIBNGUI_TRANSLATE("Unreconciled total: %s"), "%s", total);
  auto total_label = std::make_unique<widgets::Label>("totallabel", temp);
  total_label_ = total_label.get();
  total_label_->set_alignment(layout::HorizontalAlignment::center);

  account->do_for_each_transaction(add_reconcile_items, this);

  date_->make_focus(true);

  auto calendar_widget =
      std::make_unique<View>("calendarwidget", ViewFlag::will_draw);
  layout::builder::Group<>(calendar_widget.get(),
                           layout::Orientation::horizontal, -2)
      .add(std::move(date))
      .add(std::move(calendar_button));

  // NewGUI port: the label's layout item of each box takes the box
  // (take_view()); the grid is built in place (no BGridLayoutBuilder)
  auto label_item = [](std::unique_ptr<widgets::TextField> control) {
    auto item = control->create_label_layout_item();
    std::ignore = item->take_view(std::move(control));
    return item;
  };
  layout::GridLayout* grid_layout = nullptr;

  layout::builder::Group<>(this, layout::Orientation::vertical)
      .set_insets(layout::use_default_spacing)
      .add_grid(layout::use_default_spacing, 1.0F)
      .get_layout(&grid_layout)
      .add(std::move(date_label), 0, 0)
      .add(std::move(calendar_widget), 0, 1)
      .add(label_item(std::move(opening)), 1, 0)
      .add(opening_->create_text_view_layout_item(), 1, 1)
      .add(label_item(std::move(closing)), 2, 0)
      .add(closing_->create_text_view_layout_item(), 2, 1)
      .add(label_item(std::move(charges)), 3, 0)
      .add(charges_->create_text_view_layout_item(), 3, 1)
      .add(label_item(std::move(interest)), 4, 0)
      .add(interest_->create_text_view_layout_item(), 4, 1)
      .end()
      .add(std::make_unique<widgets::Separator>(layout::Orientation::horizontal,
                                                BorderStyle::plain))
      .add_grid(layout::use_default_spacing, 1.0F)
      .add(std::move(dep_label), 0, 0)
      .add(std::move(dep_scroll), 0, 1)
      .add(std::move(charge_label), 1, 0)
      .add(std::move(charge_scroll), 1, 1)
      .end()
      .add_group(layout::Orientation::horizontal)
      .add(std::move(total_label))
      .end()
      .add(std::make_unique<widgets::Separator>(layout::Orientation::horizontal,
                                                BorderStyle::plain))
      .add_group(layout::Orientation::horizontal)
      .add(std::move(auto_reconcile))
      .add(std::move(help_button))
      .add_glue()
      .add(std::move(reset))
      .add_glue()
      .add(std::move(cancel))
      .add(std::move(reconcile))
      .end();

  for (std::int32_t i = 0; i < grid_layout->count_columns(); i++) {
    grid_layout->set_min_column_width(i, maxwidth);
  }
}

ReconcileWindow::~ReconcileWindow() {
  // NewGUI port: also here, in case the window goes without quit_requested()
  database().remove_observer(this);

  prefs_lock().lock();
  std::ignore = preferences().set_rect("reconcileframe", frame());
  prefs_lock().unlock();
}

void ReconcileWindow::message_received(Message* msg) {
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
      const Message notify;
      account_->notify(watch_redraw | watch_account, &notify);

      break;
    }
    default:
      Window::message_received(msg);
  }
}

void ReconcileWindow::handle_previous_field() {
  if (date_->text_view()->is_focus()) {
    reconcile_->make_focus(true);
  } else if (opening_->text_view()->is_focus()) {
    date_->make_focus(true);
  } else if (closing_->text_view()->is_focus()) {
    opening_->make_focus(true);
  } else if (charges_->text_view()->is_focus()) {
    closing_->make_focus(true);
  } else if (interest_->text_view()->is_focus()) {
    charges_->make_focus(true);
  }
}

void ReconcileWindow::handle_next_field() {
  if (date_->text_view()->is_focus()) {
    opening_->make_focus(true);
  } else if (opening_->text_view()->is_focus()) {
    closing_->make_focus(true);
  } else if (closing_->text_view()->is_focus()) {
    charges_->make_focus(true);
  } else if (charges_->text_view()->is_focus()) {
    interest_->make_focus(true);
  } else if (interest_->text_view()->is_focus()) {
    deposit_list_->make_focus(true);
  }
}

void ReconcileWindow::handle_reconcile() {
  apply_charges_and_interest();

  std::int32_t i = 0;
  ReconcileItem* item = nullptr;
  for (i = 0; i < deposit_list_->count_items(); i++) {
    item = dynamic_cast<ReconcileItem*>(deposit_list_->item_at(i));
    if (item->is_reconciled()) {
      item->sync_to_transaction();
    }
  }

  for (i = 0; i < charge_list_->count_items(); i++) {
    item = dynamic_cast<ReconcileItem*>(charge_list_->item_at(i));
    if (item->is_reconciled()) {
      item->sync_to_transaction();
    }
  }

  const Message notify;
  account_->notify(watch_redraw | watch_account, &notify);
  std::ignore = post_message(msg_quit_requested);
}

void ReconcileWindow::handle_reset() {
  std::int32_t i = 0;
  ReconcileItem* item = nullptr;
  for (i = 0; i < deposit_list_->count_items(); i++) {
    item = dynamic_cast<ReconcileItem*>(deposit_list_->item_at(i));
    if (item->is_reconciled()) {
      item->revert_transaction();
      deposit_list_->invalidate_item(i);
    }
  }

  for (i = 0; i < charge_list_->count_items(); i++) {
    item = dynamic_cast<ReconcileItem*>(charge_list_->item_at(i));
    if (item->is_reconciled()) {
      item->revert_transaction();
      charge_list_->invalidate_item(i);
    }
  }
}

void ReconcileWindow::handle_toggle_deposit() {
  const std::int32_t index = deposit_list_->current_selection();
  auto* selection = dynamic_cast<ReconcileItem*>(deposit_list_->item_at(index));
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
    deposit_list_->invalidate_item(index);

    std::string label;
    account_->get_locale().currency_to_string(deposit_total_, label);
    std::string temp =
        replace_first(LIBNGUI_TRANSLATE("Total deposits: %s"), "%s", label);
    dep_label_->set_text(temp);

    account_->get_locale().currency_to_string(total_ + difference_, label);
    temp =
        replace_first(LIBNGUI_TRANSLATE("Unreconciled total: %s"), "%s", label);
    total_label_->set_text(temp);

    if ((total_ + difference_) == 0) {
      reconcile_->set_enabled(true);
    } else {
      reconcile_->set_enabled(false);
    }
  }
}

void ReconcileWindow::handle_toggle_charge() {
  const std::int32_t index = charge_list_->current_selection();
  auto* selection = dynamic_cast<ReconcileItem*>(charge_list_->item_at(index));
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
    charge_list_->invalidate_item(index);

    std::string label;
    account_->get_locale().currency_to_string(charge_total_, label);
    std::string temp =
        replace_first(LIBNGUI_TRANSLATE("Total charges: %s"), "%s", label);
    charge_label_->set_text(temp);

    account_->get_locale().currency_to_string(total_ + difference_, label);
    temp =
        replace_first(LIBNGUI_TRANSLATE("Unreconciled total: %s"), "%s", label);
    total_label_->set_text(temp);

    if ((total_ + difference_) == 0) {
      reconcile_->set_enabled(true);
    } else {
      reconcile_->set_enabled(false);
    }
  }
}

void ReconcileWindow::handle_set_balances() {
  Fixed fixed;
  Fixed fixed2;
  if (current_locale().string_to_currency(std::string(opening_->text()).c_str(),
                                          fixed) != Status::ok ||
      current_locale().string_to_currency(std::string(closing_->text()).c_str(),
                                          fixed2) != Status::ok) {
    return;
  }

  difference_ = fixed - fixed2;

  std::string label;
  current_locale().currency_to_string(total_ + difference_, label);
  label.insert(0, " ");
  label.insert(0, "Unreconciled total:");
  total_label_->set_text(label);

  if ((total_ + difference_) == 0) {
    reconcile_->set_enabled(true);
  } else {
    reconcile_->set_enabled(false);
  }

  opening_->validate(true);
  closing_->validate(true);
}

void ReconcileWindow::handle_notify(const std::uint64_t& value,
                                    const Message* msg) {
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
    if (auto item = msg->find_pointer("item"); item.has_value()) {
      acc = account_from_pointer(*item);
      if (acc == account_) {
        std::ignore = post_message(msg_quit_requested);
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

void ReconcileWindow::transaction_deleted(const Message* msg) {
  if (auto found_id = msg->find_int32("id"); found_id.has_value()) {
    const auto id = static_cast<std::uint32_t>(*found_id);
    ReconcileItem* deleteditem = nullptr;
    widgets::ListView* itemlist = nullptr;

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
    std::ignore = itemlist->remove_item(deleteditem);
  }
}

void ReconcileWindow::transaction_created(const Message* msg) {
  auto accountid = msg->find_int32("accountid");
  if (!accountid.has_value() ||
      static_cast<std::uint32_t>(*accountid) != account_->get_id()) {
    return;
  }

  // NewGUI port: the notification carries the transaction's ID (was
  // a pointer to it in "item")
  TransactionData data;
  if (auto id = msg->find_int32("id");
      id.has_value() && database().get_transaction(
                            static_cast<std::uint32_t>(*id),
                            static_cast<std::uint32_t>(*accountid), data)) {
    auto newitem = std::make_unique<ReconcileItem>(data);

    if (data.type().type_code() == TransactionTypeCode::dep) {
      insert_transaction_item(deposit_list_, std::move(newitem));
    } else {
      insert_transaction_item(charge_list_, std::move(newitem));
    }
  }
}

bool ReconcileWindow::quit_requested() {
  database().remove_observer(this);
  return true;
}

void ReconcileWindow::apply_charges_and_interest() {
  const std::string date(date_->text());
  const std::string charges(charges_->text());
  const std::string interests(interest_->text());

  Fixed charge;
  if (!charges.empty() && current_locale().string_to_currency(
                              charges.c_str(), charge) == Status::ok) {
    TransactionData chargetrans(
        account_, date.c_str(), "ATM", LIBNGUI_TRANSLATE("Bank charge"),
        charges.c_str(), LIBNGUI_TRANSLATE("Bank charge"), nullptr,
        TransactionStatus::reconciled);
    database().add_transaction(chargetrans);
  }

  Fixed interest;
  if (!interests.empty() && current_locale().string_to_currency(
                                interests.c_str(), interest) == Status::ok) {
    TransactionData interesttrans(
        account_, date.c_str(), LIBNGUI_TRANSLATE("DEP"),
        LIBNGUI_TRANSLATE("Account interest"), interests.c_str(),
        LIBNGUI_TRANSLATE("Account interest"), nullptr,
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
  std::int32_t i = 0;
  ReconcileItem* item = nullptr;
  const std::string date(date_->text());
  const std::string charges(charges_->text());
  const std::string interests(interest_->text());

  if (Locale::string_to_date(date.c_str(), statdate) != Status::ok) {
    // Do we have an empty date box?
    if (date.empty()) {
      show_alert(
          LIBNGUI_TRANSLATE("Date is missing"),
          LIBNGUI_TRANSLATE("You need to enter the date for the statement to "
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
          LIBNGUI_TRANSLATE(
              "CapitalBe didn't understand the amount for 'Bank charges'"),
          LIBNGUI_TRANSLATE(
              "There may be a typo or the wrong kind of currency symbol "
              "for this account."));
      return false;
    }
  }

  if (!interests.empty()) {
    if (current_locale().string_to_currency(interests.c_str(), interest) !=
        Status::ok) {
      show_alert(
          LIBNGUI_TRANSLATE(
              "CapitalBe didn't understand the amount for 'Interest earned'"),
          LIBNGUI_TRANSLATE(
              "There may be a typo or the wrong kind of currency symbol "
              "for this account."));
      return false;
    }
  }

  for (i = 0; i < deposit_list_->count_items(); i++) {
    item = dynamic_cast<ReconcileItem*>(deposit_list_->item_at(i));
    if (item->get_transaction()->date() >= statdate) {
      break;
    }

    if (!item->is_reconciled()) {
      dep += item->get_transaction()->amount();
      list.push_back(item);
    }
  }

  for (i = 0; i < charge_list_->count_items(); i++) {
    item = dynamic_cast<ReconcileItem*>(charge_list_->item_at(i));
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
    show_alert(LIBNGUI_TRANSLATE("Success!"),
               LIBNGUI_TRANSLATE("Quick balance successful!"),
               widgets::AlertType::idea);
    std::ignore = post_message(msg_quit_requested);
    return true;
  }

  show_alert(
      LIBNGUI_TRANSLATE("Couldn't Quick balance"),
      LIBNGUI_TRANSLATE(
          "Quick balance failed. This doesn't mean "
          "that you did something wrong - it's just that 'Quick balance' "
          "works on "
          "simpler cases in balancing an account than this one. Sorry."));
  return false;
}

ReconcileItem* ReconcileWindow::find_item_for_id(widgets::ListView* target,
                                                 const std::uint32_t& id) {
  for (std::int32_t i = 0; i < target->count_items(); i++) {
    auto* temp = dynamic_cast<ReconcileItem*>(target->item_at(i));
    if (temp->get_transaction()->get_id() == id) {
      return temp;
    }
  }
  return nullptr;
}

void ReconcileWindow::insert_transaction_item(
    widgets::ListView* target, std::unique_ptr<ReconcileItem> item) {
  TransactionData* itemdata = item->get_transaction();

  for (std::int32_t i = 0; i < target->count_items(); i++) {
    auto* temp = dynamic_cast<ReconcileItem*>(target->item_at(i));
    TransactionData* tempdata = temp->get_transaction();

    if (itemdata->date() < tempdata->date() ||
        (itemdata->date() == tempdata->date() &&
         strcmp(itemdata->payee(), tempdata->payee()) <= 0)) {
      target->add_item(std::move(item), i);
      return;
    }
  }

  target->add_item(std::move(item));
}

void add_reconcile_items(const TransactionData& data, void* ptr) {
  if (data.status() == TransactionStatus::reconciled) {
    return;
  }

  auto* win = static_cast<ReconcileWindow*>(ptr);

  switch (data.type().type_code()) {
    case TransactionTypeCode::dep: {
      win->deposit_list_->add_item(std::make_unique<ReconcileItem>(data));
      break;
    }

    case TransactionTypeCode::atm:
    case TransactionTypeCode::xfer:
    default: {
      win->charge_list_->add_item(std::make_unique<ReconcileItem>(data));
      break;
    }
  }
}

}  // namespace capitalbe_app
