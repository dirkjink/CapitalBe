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
#include <capitalbe/transfer_window.hpp>

#include <capitalbe/account.hpp>
#include <capitalbe/account_list_view.hpp>
#include <capitalbe/calendar_button.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/currency_box.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/date_box.hpp>
#include <capitalbe/fixed.hpp>
#include <capitalbe/help.hpp>
#include <capitalbe/msg_defs.hpp>

#include <libngui/app_defs.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/gfx/size.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/layout/layout_builder.hpp>
#include <libngui/layout/layout_utils.hpp>
#include <libngui/layout/space_layout_item.hpp>
#include <libngui/locale/catalog.hpp>
#include <libngui/message.hpp>
#include <libngui/message_filter.hpp>
#include <libngui/messenger.hpp>
#include <libngui/text/font.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/widgets/list_view.hpp>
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
constexpr const char* translation_context = "TransferWindow";

namespace capitalbe_app {

constexpr std::uint32_t m_source_selected = ngui::four_char_code("srsl");
constexpr std::uint32_t m_dest_selected = ngui::four_char_code("dssl");

// NewGUI port: no B_NOT_MINIMIZABLE; B_CLOSE_ON_ESCAPE is a shortcut
// (init_object())
TransferWindow::TransferWindow(Messenger target)
    : Window(gfx::Rect{0, 0, 401, 351},
             LIBNGUI_TRANSLATE("Add account transfer"), WindowLook::titled,
             WindowFeel::modal_app,
             WindowFlag::not_zoomable | WindowFlag::auto_update_size_limits),
      messenger_(std::move(target)),
      message_(m_create_transfer) {
  init_object(nullptr, nullptr, Fixed(0));
}

TransferWindow::TransferWindow(Messenger target, Account* src, Account* dest,
                               const Fixed& amount)
    : Window(gfx::Rect{0, 0, 401, 351}, LIBNGUI_TRANSLATE("Edit transfer"),
             WindowLook::titled, WindowFeel::modal_app,
             WindowFlag::not_zoomable | WindowFlag::auto_update_size_limits),
      messenger_(std::move(target)) {
  init_object(src, dest, amount);
}

void TransferWindow::init_object(Account* src, Account* dest,
                                 const Fixed& amount) {
  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE
  add_shortcut(keys::escape, Modifier::no_command,
               std::make_unique<Message>(msg_quit_requested));
  add_shortcut('W', Modifier::command,
               std::make_unique<Message>(msg_quit_requested));
  add_shortcut('Q', Modifier::command,
               std::make_unique<Message>(msg_quit_requested));

  auto from_label = std::make_unique<widgets::Label>(
      "fromlabel", LIBNGUI_TRANSLATE("From account:"));
  from_label_ = from_label.get();
  from_label_->set_explicit_max_size(
      gfx::Size{layout::size_unlimited, layout::size_unset});

  auto to_label = std::make_unique<widgets::Label>(
      "tolabel", LIBNGUI_TRANSLATE("To account:"));
  to_label_ = to_label.get();
  to_label_->set_explicit_max_size(
      gfx::Size{layout::size_unlimited, layout::size_unset});

  auto help_button = std::make_unique<HelpButton>("start.html", "#transfer");

  auto ok = std::make_unique<widgets::Button>(
      "okbutton", LIBNGUI_TRANSLATE("OK"),
      std::make_unique<Message>(m_create_transfer));
  ok_ = ok.get();
  ok_->set_enabled(false);
  ok_->make_default(true);

  auto cancel = std::make_unique<widgets::Button>(
      "cancelbutton", LIBNGUI_TRANSLATE("Cancel"),
      std::make_unique<Message>(msg_quit_requested));
  cancel_ = cancel.get();

  auto memo = std::make_unique<widgets::TextField>(
      "memobox", LIBNGUI_TRANSLATE("Memo:"), "", nullptr);
  memo_ = memo.get();

  std::string amt;
  std::string temp = LIBNGUI_TRANSLATE_CONTEXT("Amount", "CommonTerms");
  temp += ":";
  current_locale().currency_to_string(amount, amt);
  auto amount_box = std::make_unique<CurrencyBox>("amountbox", temp.c_str(),
                                                  amt.c_str(), nullptr);
  amount_ = amount_box.get();
  // NewGUI port: the box sends M_NEXT_FIELD … to itself (attached_to_window());
  // it passes them on to its parents and this window

  auto date_label =
      std::make_unique<widgets::Label>("datelabel", LIBNGUI_TRANSLATE("Date:"));
  date_label->set_explicit_min_size(gfx::Size{
      text::Font::plain().string_width(LIBNGUI_TRANSLATE("Date:")) + 10,
      layout::size_unset});
  auto date_box = std::make_unique<DateBox>("datebox", nullptr, "", nullptr);
  date_ = date_box.get();
  //  fDate->SetEscapeCancel(true);

  auto calendar_button = std::make_unique<CalendarButton>(date_);

  if ((src != nullptr) && (dest != nullptr)) {
    std::string datestr;
    Locale::date_to_string(date_->get_date(), datestr);
    date_->set_text(datestr);
  } else {
    std::string datestr;
    Locale::date_to_string(date_->get_date(), datestr);
    date_->set_text(datestr);
  }

  auto source_list = std::make_unique<widgets::ListView>("sourcelist");
  source_list_ = source_list.get();
  auto scrollsrc = std::make_unique<widgets::ScrollView>(
      "sourcescroll", std::move(source_list), ViewFlags{}, false, true);
  source_list_->set_selection_message(
      std::make_unique<Message>(m_source_selected));

  auto dest_list = std::make_unique<widgets::ListView>("destlist");
  dest_list_ = dest_list.get();
  auto scrolldest = std::make_unique<widgets::ScrollView>(
      "destscroll", std::move(dest_list), ViewFlags{}, false, true);
  dest_list_->set_selection_message(std::make_unique<Message>(m_dest_selected));

  std::int32_t current = -1;
  for (std::int32_t i = 0; i < database().count_accounts(); i++) {
    Account* acc = database().account_at(i);
    if ((acc != nullptr) && !acc->is_closed()) {
      source_list_->add_item(std::make_unique<AccountListItem>(acc));
      dest_list_->add_item(std::make_unique<AccountListItem>(acc));
      if (acc == database().current_account()) {
        current = i;
      }
    }
  }

  if (current >= 0 && dest_list_->item_at(current) != nullptr) {
    source_list_->select(current);
    dest_list_->item_at(current)->set_enabled(false);
  }

  if (database().count_accounts() == 2) {
    // When there are just 2 accounts, automatically select the other account
    // and set focus to the amount box
    if (source_list_->current_selection() == 0) {
      dest_list_->select(1);
    } else {
      dest_list_->select(0);
    }
    amount_->make_focus(true);
    ok_->set_enabled(true);
  } else {
    dest_list_->make_focus(true);
  }

  auto calendar_widget =
      std::make_unique<View>("calendarwidget", ViewFlag::will_draw);
  layout::builder::Group<>(calendar_widget.get(),
                           layout::Orientation::horizontal, -2)
      .add(std::move(date_box))
      .add(std::move(calendar_button));

  // NewGUI port: the label's layout item takes the control (take_view())
  auto amount_label_item = amount_->create_label_layout_item();
  std::ignore = amount_label_item->take_view(std::move(amount_box));
  auto amount_text_item = amount_->create_text_view_layout_item();
  auto memo_label_item = memo_->create_label_layout_item();
  std::ignore = memo_label_item->take_view(std::move(memo));
  auto memo_text_item = memo_->create_text_view_layout_item();

  layout::builder::Group<>(this, layout::Orientation::vertical,
                           layout::use_half_item_spacing)
      .set_insets(layout::use_window_spacing)
      .add_group(layout::Orientation::horizontal)
      .add_group(layout::Orientation::vertical, 0)
      .add(std::move(from_label))
      .add(std::move(scrollsrc))
      .end()
      .add_group(layout::Orientation::vertical, 0)
      .add(std::move(to_label))
      .add(std::move(scrolldest))
      .end()
      .end()
      .add_grid(0.0, layout::use_small_spacing)
      .add(std::move(date_label), 0, 0)
      .add(std::move(calendar_widget), 1, 0)
      .add(layout::SpaceLayoutItem::create_horizontal_strut(
               layout::use_default_spacing),
           2, 0)
      .add(std::move(amount_label_item), 3, 0)
      .add(std::move(amount_text_item), 4, 0)
      .add(std::move(memo_label_item), 0, 1)
      .add(std::move(memo_text_item), 1, 1, 4, 1)
      .end()
      .add_strut(layout::use_default_spacing)
      .add_group(layout::Orientation::horizontal)
      .add_glue(0)
      .add(std::move(help_button))
      .add_glue(1)
      .add(std::move(cancel))
      .add(std::move(ok))
      .add_glue()
      .end();
}

void TransferWindow::set_message(Message msg) { message_ = std::move(msg); }

void TransferWindow::message_received(Message* msg) {
  switch (msg->what) {
    case m_source_selected: {
      for (std::int32_t i = 0; i < dest_list_->count_items(); i++) {
        auto* item = dynamic_cast<AccountListItem*>(dest_list_->item_at(i));
        if ((item != nullptr) && !item->is_enabled()) {
          item->set_enabled(true);
          dest_list_->invalidate_item(i);
        }
      }
      if (source_list_->current_selection() >= 0) {
        dest_list_->item_at(source_list_->current_selection())
            ->set_enabled(false);
        dest_list_->invalidate_item(source_list_->current_selection());
      }
      handle_ok_button();
      break;
    }
    case m_dest_selected: {
      handle_ok_button();
      break;
    }
    case m_previous_field: {
      // This message is received from the text filter in order to
      // use the Enter key to change from one entry field to another but in the
      // reverse order from M_NEXT_FIELD
      if (date_->text_view()->is_focus()) {
        date_->validate(false);
        ok_->make_focus(true);
      } else if (amount_->text_view()->is_focus()) {
        amount_->validate(false);
        date_->make_focus(true);
      }
      handle_ok_button();
      break;
    }
    case m_next_field: {
      // This message is received from the text filter in order to
      // use the Enter key to change from one entry field to another
      if (date_->text_view()->is_focus()) {
        date_->validate(false);
        amount_->make_focus(true);
      } else if (amount_->text_view()->is_focus()) {
        amount_->validate(false);
        memo_->make_focus(true);
      }
      handle_ok_button();
      break;
    }
    case m_create_transfer: {
      if (!date_->validate()) {
        break;
      }

      if (!amount_->validate()) {
        break;
      }

      auto* sitem = dynamic_cast<AccountListItem*>(
          source_list_->item_at(source_list_->current_selection()));
      if (sitem == nullptr) {
        break;
      }

      auto* ditem = dynamic_cast<AccountListItem*>(
          dest_list_->item_at(dest_list_->current_selection()));
      if (ditem == nullptr) {
        break;
      }

      Fixed amount;
      current_locale().string_to_currency(std::string(amount_->text()).c_str(),
                                          amount);
      if (amount == 0) {
        show_alert(LIBNGUI_TRANSLATE("Not transferring any money"),
                   LIBNGUI_TRANSLATE(
                       "If you intend to transfer money, it will need to "
                       "be an amount that is not zero."));
        break;
      }

      std::ignore = message_.add_pointer("from", sitem->get_account());
      std::ignore = message_.add_pointer("to", ditem->get_account());
      std::ignore = message_.add_string("amount", amount_->text());
      std::ignore = message_.add_string("memo", memo_->text());
      std::ignore = message_.add_string("date", date_->text());
      std::ignore = messenger_.send_message(message_);
      message_.make_empty();

      std::ignore = post_message(msg_quit_requested);
      break;
    }
    default: {
      Window::message_received(msg);
      break;
    }
  }
}

void TransferWindow::handle_ok_button() {
  if (source_list_->current_selection() >= 0) {
    auto* item = dynamic_cast<AccountListItem*>(
        dest_list_->item_at(dest_list_->current_selection()));
    if ((item != nullptr) && item->is_enabled()) {
      ok_->set_enabled(true);
      return;
    }
  }

  if (ok_->is_enabled()) {
    ok_->set_enabled(false);
  }
}

}  // namespace capitalbe_app
