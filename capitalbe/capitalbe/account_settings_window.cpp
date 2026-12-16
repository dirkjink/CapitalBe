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
 *  waddlesplash (Augustin Cavalier)
 */
#include <capitalbe/account_settings_window.hpp>

#include <capitalbe/account.hpp>
#include <capitalbe/auto_text_control.hpp>
#include <capitalbe/calendar_button.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/cpp_sqlite3.hpp>
#include <capitalbe/currency_box.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/date_box.hpp>
#include <capitalbe/help.hpp>
#include <capitalbe/msg_defs.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/pref_window.hpp>
#include <capitalbe/preferences.hpp>
#include <capitalbe/transaction.hpp>

#include <libngui/app_defs.hpp>
#include <libngui/gfx/color.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/gfx/size.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/layout/layout_builder.hpp>
#include <libngui/layout/layout_utils.hpp>
#include <libngui/locale/catalog.hpp>
#include <libngui/look/palette.hpp>
#include <libngui/message.hpp>
#include <libngui/message_filter.hpp>
#include <libngui/text/font.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/check_box.hpp>
#include <libngui/widgets/control.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/widgets/text_view.hpp>
#include <libngui/window.hpp>

#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

using namespace ngui;

// The context of LIBNGUI_TRANSLATE() in this file.
constexpr const char* translation_context = "Account";

namespace capitalbe_app {

constexpr std::uint32_t m_edit_account_settings = ngui::four_char_code("east");
constexpr std::uint32_t m_data_changed = ngui::four_char_code("dtch");
constexpr std::uint32_t m_negative_amount = ngui::four_char_code("nega");
constexpr std::uint32_t m_toggle_use_default = ngui::four_char_code("tgud");

AccountSettingsWindow::AccountSettingsWindow(Account* account)
    : Window(gfx::Rect{0, 0, 2, 2}, LIBNGUI_TRANSLATE("Account settings"),
             WindowLook::floating, WindowFeel::modal_app,
             WindowFlag::not_resizable | WindowFlag::not_zoomable |
                 WindowFlag::auto_update_size_limits),

      account_(account) {
  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE; there is no B_NOT_MINIMIZABLE
  add_shortcut(keys::escape, Modifier::no_command,
               std::make_unique<Message>(msg_quit_requested));
  add_shortcut('W', Modifier::command,
               std::make_unique<Message>(msg_quit_requested));
  add_shortcut('Q', Modifier::command,
               std::make_unique<Message>(msg_quit_requested));

  if (account_ == nullptr) {
    set_title(LIBNGUI_TRANSLATE("New account"));
  } else {
    opening_transaction_exists_ = get_opening_transaction();
  }

  auto account_name = std::make_unique<AutoTextControl>(
      "accname", LIBNGUI_TRANSLATE("Name:"),
      ((account_ != nullptr) ? account_->name() : ""),
      std::make_unique<Message>(m_data_changed));
  account_name_ = account_name.get();
  account_name_->set_character_limit(32);
  account_name_->text_view()->set_explicit_min_size(
      gfx::Size{text::Font::plain().string_width("QuiteALongAccountName"),
                layout::size_unset});

  auto opening_date = std::make_unique<DateBox>(
      "opendate", nullptr, "", std::make_unique<Message>(m_data_changed));
  opening_date_ = opening_date.get();
  auto calendar_button = std::make_unique<CalendarButton>(opening_date_);

  auto opening_amount = std::make_unique<CurrencyBox>(
      "openamount", nullptr, "", std::make_unique<Message>(m_data_changed));
  opening_amount_ = opening_amount.get();

  auto negative_button = std::make_unique<widgets::Button>(
      "\xcc\xb5", std::make_unique<Message>(m_negative_amount));
  negative_button_ = negative_button.get();
  negative_button_->set_behavior(widgets::Button::Behavior::toggle);
  negative_button_->set_tool_tip(
      LIBNGUI_TRANSLATE("Use a negative opening balance."));
  float width = 0.0F;
  float height = 0.0F;
  opening_amount_->get_preferred_size(&width, &height);
  const gfx::Size size{height - 2, height};
  negative_button_->set_explicit_size(size);

  if (opening_transaction_exists_) {
    opening_date_->set_date(opening_transaction_.date());
    opening_date_->validate();
    std::string tempstr;
    const bool negative = opening_transaction_.amount() < 0;
    current_locale().currency_to_string(
        negative ? opening_transaction_.amount().invert_as_copy()
                 : opening_transaction_.amount(),
        tempstr);
    opening_amount_->set_text(tempstr);
    if (negative) {
      negative_button_->set_value(widgets::control_on);
      std::ignore = post_message(m_negative_amount);
    }
  }

  auto use_default = std::make_unique<widgets::CheckBox>(
      "usedefault", LIBNGUI_TRANSLATE("Use system currency format"),
      std::make_unique<Message>(m_toggle_use_default));
  use_default_ = use_default.get();
  if ((account_ == nullptr) || account_->is_using_default_locale()) {
    use_default_->set_value(widgets::control_on);
  }

  Locale templocale;
  if (account_ != nullptr) {
    templocale = account_->get_locale();
  }
  auto pref_view = std::make_unique<CurrencyPrefView>("prefview", &templocale);
  pref_view_ = pref_view.get();

  auto help_button = std::make_unique<HelpButton>("start.html", "#new-account");

  auto ok = std::make_unique<widgets::Button>(
      "okbutton", LIBNGUI_TRANSLATE("OK"),
      std::make_unique<Message>(m_edit_account_settings));
  ok_ = ok.get();

  if (account_name_->text().empty()) {
    ok_->set_enabled(false);
  }

  auto cancel = std::make_unique<widgets::Button>(
      "cancelbutton", LIBNGUI_TRANSLATE("Cancel"),
      std::make_unique<Message>(msg_quit_requested));

  ok_->make_default(true);

  if ((account_ == nullptr) || account_->is_using_default_locale()) {
    pref_view_->hide();
  }

  auto calendar_widget =
      std::make_unique<View>("calendarwidget", ViewFlag::will_draw);
  layout::builder::Group<>(calendar_widget.get(),
                           layout::Orientation::horizontal, -2)
      .add(std::move(opening_date))
      .add(std::move(calendar_button));

  auto amount_widget =
      std::make_unique<View>("amountwidget", ViewFlag::will_draw);
  layout::builder::Group<>(amount_widget.get(), layout::Orientation::horizontal,
                           -2)
      .add(std::move(opening_amount))
      .add(std::move(negative_button));

  // NewGUI port: the label's layout item takes the control (take_view())
  auto name_label_item = account_name_->create_label_layout_item();
  std::ignore = name_label_item->take_view(std::move(account_name));

  layout::builder::Group<>(this, layout::Orientation::vertical,
                           layout::use_default_spacing)
      .set_insets(layout::use_default_spacing)
      .add_grid(layout::use_small_spacing)
      .add(std::move(name_label_item), 0, 0)
      .add(account_name_->create_text_view_layout_item(), 1, 0)
      .add(std::make_unique<widgets::Label>("",
                                            LIBNGUI_TRANSLATE("Opening date:")),
           0, 1)
      .add(std::move(calendar_widget), 1, 1)
      .add(std::make_unique<widgets::Label>(
               "", LIBNGUI_TRANSLATE("Opening balance:")),
           0, 2)
      .add(std::move(amount_widget), 1, 2)
      .end()
      .add_group(layout::Orientation::vertical, layout::use_default_spacing)
      .add(std::move(use_default))
      .add(std::move(pref_view))
      .end()
      .add_group(layout::Orientation::horizontal, layout::use_default_spacing)
      .add_glue(0)
      .add(std::move(help_button))
      .add_glue(1)
      .add(std::move(cancel))
      .add(std::move(ok))
      .end();

  center_in(frame());
  account_name_->make_focus(true);
}

void AccountSettingsWindow::message_received(Message* msg) {
  switch (msg->what) {
    case m_previous_field: {
      if (opening_date_->text_view()->is_focus()) {
        account_name_->make_focus(true);
      } else if (opening_amount_->text_view()->is_focus()) {
        opening_date_->make_focus(true);
      }
      break;
    }
    case m_next_field: {
      if (opening_date_->text_view()->is_focus()) {
        opening_amount_->make_focus(true);
      } else if (opening_amount_->text_view()->is_focus()) {
        use_default_->make_focus(true);
      }
      break;
    }
    case m_edit_account_settings: {
      handle_edit_account_settings();
      break;
    }
    case m_toggle_use_default: {
      const bool use_default = use_default_->value() == widgets::control_on;

      if (use_default) {
        pref_view_->hide();
      } else {
        pref_view_->show();
      }

      break;
    }
    case m_data_changed: {
      update_states();
      break;
    }
    case m_negative_amount: {
      const gfx::Color color = negative_button_->value() == widgets::control_off
                                   ? ui_color(look::ColorRole::control_text)
                                   : negative_color();
      const text::Font plain = text::Font::plain();
      opening_amount_->text_view()->set_font_and_color(&plain, text::font_all,
                                                       &color);
      break;
    }
    default: {
      Window::message_received(msg);
      break;
    }
  }
}

void AccountSettingsWindow::handle_edit_account_settings() {
  update_states();
  if (!ok_->is_enabled()) {
    return;
  }

  Locale custom_locale;
  pref_view_->get_settings(custom_locale);

  const std::string name(account_name_->text());
  if (account_ == nullptr) {
    database().add_account(name.c_str(), AccountType::bank, "Open",
                           use_default_->value() == widgets::control_on
                               ? nullptr
                               : &custom_locale);
    account_ = database().account_by_name(name.c_str());
  } else {
    if (name != account_->name()) {
      database().rename_account(account_, name.c_str());
    }

    if (use_default_->value() != widgets::control_on) {
      account_->use_default_locale(false);
      account_->set_locale(custom_locale);
    } else {
      account_->use_default_locale(true);
    }
  }

  // Opening balance date and amount not empty, create opening transaction.
  if (!opening_amount_->text().empty() && !opening_date_->text().empty()) {
    save_opening_transaction();
  }

  std::ignore = post_message(msg_quit_requested);
}

void AccountSettingsWindow::save_opening_transaction() {
  const char* type =
      negative_button_->value() == widgets::control_off ? "DEP" : "ATM";
  opening_transaction_.set(
      account_, std::string(opening_date_->text()).c_str(), type, nullptr,
      std::string(opening_amount_->text()).c_str(),
      LIBNGUI_TRANSLATE_CONTEXT("Opening balance", "CommonTerms"), nullptr,
      opening_transaction_.status());
  try {
    if (opening_transaction_exists_) {
      database().remove_transaction(opening_transaction_.get_id());
    }

    database().add_transaction(opening_transaction_);
  } catch (CppSQLite3Exception& e) {
    // NewGUI port: not the message, which may quote the
    // opening transaction (see reportable_error())
    const std::string msg =
        "Database Exception in AccountSettingsWindow: " + reportable_error(e) +
        "\n";
    show_bug(msg.c_str());
  }
}

bool AccountSettingsWindow::get_opening_transaction() {
  std::string command;
  std::string category;
  CppSQLite3Buffer sql_buf;

  category = std::string("%") +
             LIBNGUI_TRANSLATE_CONTEXT("Opening balance", "CommonTerms") + "%";
  sql_buf.format("%Q", category.c_str());  // Make sure the string is escaped

  command = "SELECT * FROM account_" + std::to_string(account_->get_id()) +
            " WHERE" + " LOWER(category) LIKE LOWER(" +
            static_cast<const char*>(sql_buf) + ")" + " ORDER BY date, payee;";

  CppSQLite3Query query =
      database().db_query(command.c_str(), "Find opening transaction");

  bool found = false;
  std::uint32_t currentid = 0;
  if (!query.eof()) {
    found = true;
    currentid = static_cast<std::uint32_t>(query.get_int_field(1));
    opening_transaction_.set_id(currentid);
    opening_transaction_.set_date(query.get_int64_field(2));
    opening_transaction_.set_type(query.get_string_field(3));
    opening_transaction_.set_payee(query.get_string_field(4));
    opening_transaction_.set_account(account_);

    Fixed f;
    f.set_premultiplied(query.get_int64_field(5));
    opening_transaction_.add_category(query.get_string_field(6), f, true);

    if (!query.field_is_null(7)) {
      opening_transaction_.set_memo_at(
          opening_transaction_.count_categories() - 1,
          query.get_string_field(7));
    }

    const std::string status = query.get_string_field(8);
    if (i_compare(status, "Reconciled") == 0) {
      opening_transaction_.set_status(TransactionStatus::reconciled);
    } else if (i_compare(status, "Cleared") == 0) {
      opening_transaction_.set_status(TransactionStatus::cleared);
    } else {
      opening_transaction_.set_status(TransactionStatus::open);
    }
  }
  return found;
}

void AccountSettingsWindow::update_states() {
  const bool name_empty = account_name_->text().empty();
  const bool date_empty = opening_date_->text().empty();
  const bool amount_empty = opening_amount_->text().empty();

  account_name_->mark_as_invalid(name_empty);

  if (!date_empty) {
    opening_date_->validate();
  }

  if (!amount_empty) {
    opening_amount_->validate();
  }

  if (date_empty && amount_empty) {
    opening_date_->mark_as_invalid(false);
    opening_amount_->mark_as_invalid(false);
  } else {
    opening_date_->mark_as_invalid(date_empty);
    opening_amount_->mark_as_invalid(amount_empty);
  }

  ok_->set_enabled((static_cast<int>(!name_empty) &
                    static_cast<int>((date_empty ^ amount_empty) == 0)) != 0);
}

}  // namespace capitalbe_app
