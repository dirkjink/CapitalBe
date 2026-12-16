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

#include <libngui/AppDefs.hpp>
#include <libngui/Button.hpp>
#include <libngui/Catalog.hpp>
#include <libngui/CheckBox.hpp>
#include <libngui/Control.hpp>
#include <libngui/Font.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/LayoutUtils.hpp>
#include <libngui/Message.hpp>
#include <libngui/MessageFilter.hpp>
#include <libngui/Palette.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Color.hpp>
#include <libngui/gfx/Rect.hpp>
#include <libngui/gfx/Size.hpp>

#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

using namespace ngui;

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "Account"

namespace capitalbe_app {

constexpr std::uint32_t m_edit_account_settings = ngui::FourCharCode("east");
constexpr std::uint32_t m_data_changed = ngui::FourCharCode("dtch");
constexpr std::uint32_t m_negative_amount = ngui::FourCharCode("nega");
constexpr std::uint32_t m_toggle_use_default = ngui::FourCharCode("tgud");

AccountSettingsWindow::AccountSettingsWindow(Account* account)
    : BWindow(gfx::Rect{.x0 = 0, .y0 = 0, .x1 = 2, .y1 = 2},
              B_TRANSLATE("Account settings"), BWindowLook::Floating,
              BWindowFeel::ModalApp,
              BWindowFlag::NotResizable | BWindowFlag::NotZoomable |
                  BWindowFlag::AutoUpdateSizeLimits),

      account_(account) {
  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE; there is no B_NOT_MINIMIZABLE
  AddShortcut(keys::kEscape, BModifier::NoCommand,
              std::make_unique<BMessage>(kQuitRequested));
  AddShortcut('W', BModifier::Command,
              std::make_unique<BMessage>(kQuitRequested));
  AddShortcut('Q', BModifier::Command,
              std::make_unique<BMessage>(kQuitRequested));

  if (account_ == nullptr) {
    SetTitle(B_TRANSLATE("New account"));
  } else {
    opening_transaction_exists_ = get_opening_transaction();
  }

  auto account_name = std::make_unique<AutoTextControl>(
      "accname", B_TRANSLATE("Name:"),
      ((account_ != nullptr) ? account_->name() : ""),
      std::make_unique<BMessage>(m_data_changed));
  account_name_ = account_name.get();
  account_name_->set_character_limit(32);
  account_name_->TextView()->SetExplicitMinSize(
      gfx::Size{.w = BFont::Plain().StringWidth("QuiteALongAccountName"),
                .h = kSizeUnset});

  auto opening_date = std::make_unique<DateBox>(
      "opendate", nullptr, "", std::make_unique<BMessage>(m_data_changed));
  opening_date_ = opening_date.get();
  auto calendar_button = std::make_unique<CalendarButton>(opening_date_);

  auto opening_amount = std::make_unique<CurrencyBox>(
      "openamount", nullptr, "", std::make_unique<BMessage>(m_data_changed));
  opening_amount_ = opening_amount.get();

  auto negative_button = std::make_unique<BButton>(
      "\xcc\xb5", std::make_unique<BMessage>(m_negative_amount));
  negative_button_ = negative_button.get();
  negative_button_->SetBehavior(BButton::BBehavior::Toggle);
  negative_button_->SetToolTip(B_TRANSLATE("Use a negative opening balance."));
  float width = 0.0F;
  float height = 0.0F;
  opening_amount_->GetPreferredSize(&width, &height);
  const gfx::Size size{.w = height - 2, .h = height};
  negative_button_->SetExplicitSize(size);

  if (opening_transaction_exists_) {
    opening_date_->set_date(opening_transaction_.date());
    opening_date_->validate();
    std::string tempstr;
    const bool negative = opening_transaction_.amount() < 0;
    current_locale().currency_to_string(
        negative ? opening_transaction_.amount().invert_as_copy()
                 : opening_transaction_.amount(),
        tempstr);
    opening_amount_->SetText(tempstr);
    if (negative) {
      negative_button_->SetValue(kControlOn);
      std::ignore = PostMessage(m_negative_amount);
    }
  }

  auto use_default = std::make_unique<BCheckBox>(
      "usedefault", B_TRANSLATE("Use system currency format"),
      std::make_unique<BMessage>(m_toggle_use_default));
  use_default_ = use_default.get();
  if ((account_ == nullptr) || account_->is_using_default_locale()) {
    use_default_->SetValue(kControlOn);
  }

  Locale templocale;
  if (account_ != nullptr) {
    templocale = account_->get_locale();
  }
  auto pref_view = std::make_unique<CurrencyPrefView>("prefview", &templocale);
  pref_view_ = pref_view.get();

  auto help_button = std::make_unique<HelpButton>("start.html", "#new-account");

  auto ok = std::make_unique<BButton>(
      "okbutton", B_TRANSLATE("OK"),
      std::make_unique<BMessage>(m_edit_account_settings));
  ok_ = ok.get();

  if (account_name_->Text().empty()) {
    ok_->SetEnabled(false);
  }

  auto cancel =
      std::make_unique<BButton>("cancelbutton", B_TRANSLATE("Cancel"),
                                std::make_unique<BMessage>(kQuitRequested));

  ok_->MakeDefault(true);

  if ((account_ == nullptr) || account_->is_using_default_locale()) {
    pref_view_->Hide();
  }

  auto calendar_widget =
      std::make_unique<BView>("calendarwidget", BViewFlag::WillDraw);
  BLayoutBuilder::Group<>(calendar_widget.get(), BOrientation::Horizontal, -2)
      .Add(std::move(opening_date))
      .Add(std::move(calendar_button));

  auto amount_widget =
      std::make_unique<BView>("amountwidget", BViewFlag::WillDraw);
  BLayoutBuilder::Group<>(amount_widget.get(), BOrientation::Horizontal, -2)
      .Add(std::move(opening_amount))
      .Add(std::move(negative_button));

  // NewGUI port: the label's layout item takes the control (TakeView())
  auto name_label_item = account_name_->CreateLabelLayoutItem();
  std::ignore = name_label_item->TakeView(std::move(account_name));

  BLayoutBuilder::Group<>(this, BOrientation::Vertical, kUseDefaultSpacing)
      .SetInsets(kUseDefaultSpacing)
      .AddGrid(kUseSmallSpacing)
      .Add(std::move(name_label_item), 0, 0)
      .Add(account_name_->CreateTextViewLayoutItem(), 1, 0)
      .Add(std::make_unique<BStringView>("", B_TRANSLATE("Opening date:")), 0,
           1)
      .Add(std::move(calendar_widget), 1, 1)
      .Add(std::make_unique<BStringView>("", B_TRANSLATE("Opening balance:")),
           0, 2)
      .Add(std::move(amount_widget), 1, 2)
      .End()
      .AddGroup(BOrientation::Vertical, kUseDefaultSpacing)
      .Add(std::move(use_default))
      .Add(std::move(pref_view))
      .End()
      .AddGroup(BOrientation::Horizontal, kUseDefaultSpacing)
      .AddGlue(0)
      .Add(std::move(help_button))
      .AddGlue(1)
      .Add(std::move(cancel))
      .Add(std::move(ok))
      .End();

  CenterIn(Frame());
  account_name_->MakeFocus(true);
}

void AccountSettingsWindow::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case m_previous_field: {
      if (opening_date_->TextView()->IsFocus()) {
        account_name_->MakeFocus(true);
      } else if (opening_amount_->TextView()->IsFocus()) {
        opening_date_->MakeFocus(true);
      }
      break;
    }
    case m_next_field: {
      if (opening_date_->TextView()->IsFocus()) {
        opening_amount_->MakeFocus(true);
      } else if (opening_amount_->TextView()->IsFocus()) {
        use_default_->MakeFocus(true);
      }
      break;
    }
    case m_edit_account_settings: {
      handle_edit_account_settings();
      break;
    }
    case m_toggle_use_default: {
      const bool use_default = use_default_->Value() == kControlOn;

      if (use_default) {
        pref_view_->Hide();
      } else {
        pref_view_->Show();
      }

      break;
    }
    case m_data_changed: {
      update_states();
      break;
    }
    case m_negative_amount: {
      const gfx::Color color = negative_button_->Value() == kControlOff
                                   ? ui_color(BColorWhich::ControlText)
                                   : negative_color();
      const BFont plain = BFont::Plain();
      opening_amount_->TextView()->SetFontAndColor(&plain, kFontAll, &color);
      break;
    }
    default: {
      BWindow::MessageReceived(msg);
      break;
    }
  }
}

void AccountSettingsWindow::handle_edit_account_settings() {
  update_states();
  if (!ok_->IsEnabled()) {
    return;
  }

  Locale custom_locale;
  pref_view_->get_settings(custom_locale);

  const std::string name(account_name_->Text());
  if (account_ == nullptr) {
    database().add_account(
        name.c_str(), AccountType::bank, "Open",
        use_default_->Value() == kControlOn ? nullptr : &custom_locale);
    account_ = database().account_by_name(name.c_str());
  } else {
    if (name != account_->name()) {
      database().rename_account(account_, name.c_str());
    }

    if (use_default_->Value() != kControlOn) {
      account_->use_default_locale(false);
      account_->set_locale(custom_locale);
    } else {
      account_->use_default_locale(true);
    }
  }

  // Opening balance date and amount not empty, create opening transaction.
  if (!opening_amount_->Text().empty() && !opening_date_->Text().empty()) {
    save_opening_transaction();
  }

  std::ignore = PostMessage(kQuitRequested);
}

void AccountSettingsWindow::save_opening_transaction() {
  const char* type = negative_button_->Value() == kControlOff ? "DEP" : "ATM";
  opening_transaction_.set(
      account_, std::string(opening_date_->Text()).c_str(), type, nullptr,
      std::string(opening_amount_->Text()).c_str(),
      B_TRANSLATE_CONTEXT("Opening balance", "CommonTerms"), nullptr,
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
             B_TRANSLATE_CONTEXT("Opening balance", "CommonTerms") + "%";
  sql_buf.format("%Q", category.c_str());  // Make sure the string is escaped

  command = "SELECT * FROM account_" + std::to_string(account_->get_id()) +
            " WHERE" + " LOWER(category) LIKE LOWER(" +
            static_cast<const char*>(sql_buf) + ")" + " ORDER BY date, payee;";

  CppSQLite3Query query =
      database().db_query(command.c_str(), "Find opening transaction");

  bool found = false;
  uint32 currentid = 0;
  if (!query.eof()) {
    found = true;
    currentid = static_cast<uint32>(query.get_int_field(1));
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
  const bool name_empty = account_name_->Text().empty();
  const bool date_empty = opening_date_->Text().empty();
  const bool amount_empty = opening_amount_->Text().empty();

  account_name_->MarkAsInvalid(name_empty);

  if (!date_empty) {
    opening_date_->validate();
  }

  if (!amount_empty) {
    opening_amount_->validate();
  }

  if (date_empty && amount_empty) {
    opening_date_->MarkAsInvalid(false);
    opening_amount_->MarkAsInvalid(false);
  } else {
    opening_date_->MarkAsInvalid(date_empty);
    opening_amount_->MarkAsInvalid(amount_empty);
  }

  ok_->SetEnabled((static_cast<int>(!name_empty) &
                   static_cast<int>((date_empty ^ amount_empty) == 0)) != 0);
}

}  // namespace capitalbe_app
