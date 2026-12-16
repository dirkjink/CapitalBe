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
#include <capitalbe/port_support.hpp>

#include <libngui/AppDefs.hpp>
#include <libngui/Button.hpp>
#include <libngui/Catalog.hpp>
#include <libngui/Font.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/LayoutUtils.hpp>
#include <libngui/ListView.hpp>
#include <libngui/Message.hpp>
#include <libngui/MessageFilter.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/ScrollView.hpp>
#include <libngui/SpaceLayoutItem.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Rect.hpp>
#include <libngui/gfx/Size.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

using namespace ngui;

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "TransferWindow"

namespace capitalbe_app {

constexpr std::uint32_t m_source_selected = ngui::FourCharCode("srsl");
constexpr std::uint32_t m_dest_selected = ngui::FourCharCode("dssl");

// NewGUI port: no B_NOT_MINIMIZABLE; B_CLOSE_ON_ESCAPE is a shortcut
// (init_object())
TransferWindow::TransferWindow(BMessenger target)
    : BWindow(gfx::Rect{.x0 = 0, .y0 = 0, .x1 = 401, .y1 = 351},
              B_TRANSLATE("Add account transfer"), BWindowLook::Titled,
              BWindowFeel::ModalApp,
              BWindowFlag::NotZoomable | BWindowFlag::AutoUpdateSizeLimits),
      messenger_(std::move(target)),
      message_(m_create_transfer) {
  init_object(nullptr, nullptr, Fixed(0));
}

TransferWindow::TransferWindow(BMessenger target, Account* src, Account* dest,
                               const Fixed& amount)
    : BWindow(gfx::Rect{.x0 = 0, .y0 = 0, .x1 = 401, .y1 = 351},
              B_TRANSLATE("Edit transfer"), BWindowLook::Titled,
              BWindowFeel::ModalApp,
              BWindowFlag::NotZoomable | BWindowFlag::AutoUpdateSizeLimits),
      messenger_(std::move(target)) {
  init_object(src, dest, amount);
}

void TransferWindow::init_object(Account* src, Account* dest,
                                 const Fixed& amount) {
  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE
  AddShortcut(keys::kEscape, BModifier::NoCommand,
              std::make_unique<BMessage>(kQuitRequested));
  AddShortcut('W', BModifier::Command,
              std::make_unique<BMessage>(kQuitRequested));
  AddShortcut('Q', BModifier::Command,
              std::make_unique<BMessage>(kQuitRequested));

  auto from_label =
      std::make_unique<BStringView>("fromlabel", B_TRANSLATE("From account:"));
  from_label_ = from_label.get();
  from_label_->SetExplicitMaxSize(
      gfx::Size{.w = kSizeUnlimited, .h = kSizeUnset});

  auto to_label =
      std::make_unique<BStringView>("tolabel", B_TRANSLATE("To account:"));
  to_label_ = to_label.get();
  to_label_->SetExplicitMaxSize(
      gfx::Size{.w = kSizeUnlimited, .h = kSizeUnset});

  auto help_button = std::make_unique<HelpButton>("start.html", "#transfer");

  auto ok =
      std::make_unique<BButton>("okbutton", B_TRANSLATE("OK"),
                                std::make_unique<BMessage>(m_create_transfer));
  ok_ = ok.get();
  ok_->SetEnabled(false);
  ok_->MakeDefault(true);

  auto cancel =
      std::make_unique<BButton>("cancelbutton", B_TRANSLATE("Cancel"),
                                std::make_unique<BMessage>(kQuitRequested));
  cancel_ = cancel.get();

  auto memo = std::make_unique<BTextControl>("memobox", B_TRANSLATE("Memo:"),
                                             "", nullptr);
  memo_ = memo.get();

  std::string amt;
  std::string temp = B_TRANSLATE_CONTEXT("Amount", "CommonTerms");
  temp += ":";
  current_locale().currency_to_string(amount, amt);
  auto amount_box = std::make_unique<CurrencyBox>("amountbox", temp.c_str(),
                                                  amt.c_str(), nullptr);
  amount_ = amount_box.get();
  // NewGUI port: the box sends M_NEXT_FIELD … to itself (AttachedToWindow());
  // it passes them on to its parents and this window

  auto date_label =
      std::make_unique<BStringView>("datelabel", B_TRANSLATE("Date:"));
  date_label->SetExplicitMinSize(
      gfx::Size{.w = BFont::Plain().StringWidth(B_TRANSLATE("Date:")) + 10,
                .h = kSizeUnset});
  auto date_box = std::make_unique<DateBox>("datebox", nullptr, "", nullptr);
  date_ = date_box.get();
  //  fDate->SetEscapeCancel(true);

  auto calendar_button = std::make_unique<CalendarButton>(date_);

  if ((src != nullptr) && (dest != nullptr)) {
    std::string datestr;
    Locale::date_to_string(date_->get_date(), datestr);
    date_->SetText(datestr);
  } else {
    std::string datestr;
    Locale::date_to_string(date_->get_date(), datestr);
    date_->SetText(datestr);
  }

  auto source_list = std::make_unique<BListView>("sourcelist");
  source_list_ = source_list.get();
  auto scrollsrc = std::make_unique<BScrollView>(
      "sourcescroll", std::move(source_list), BViewFlags{}, false, true);
  source_list_->SetSelectionMessage(
      std::make_unique<BMessage>(m_source_selected));

  auto dest_list = std::make_unique<BListView>("destlist");
  dest_list_ = dest_list.get();
  auto scrolldest = std::make_unique<BScrollView>(
      "destscroll", std::move(dest_list), BViewFlags{}, false, true);
  dest_list_->SetSelectionMessage(std::make_unique<BMessage>(m_dest_selected));

  int32 current = -1;
  for (int32 i = 0; i < database().count_accounts(); i++) {
    Account* acc = database().account_at(i);
    if ((acc != nullptr) && !acc->is_closed()) {
      source_list_->AddItem(std::make_unique<AccountListItem>(acc));
      dest_list_->AddItem(std::make_unique<AccountListItem>(acc));
      if (acc == database().current_account()) {
        current = i;
      }
    }
  }

  if (current >= 0 && dest_list_->ItemAt(current) != nullptr) {
    source_list_->Select(current);
    dest_list_->ItemAt(current)->SetEnabled(false);
  }

  if (database().count_accounts() == 2) {
    // When there are just 2 accounts, automatically select the other account
    // and set focus to the amount box
    if (source_list_->CurrentSelection() == 0) {
      dest_list_->Select(1);
    } else {
      dest_list_->Select(0);
    }
    amount_->MakeFocus(true);
    ok_->SetEnabled(true);
  } else {
    dest_list_->MakeFocus(true);
  }

  auto calendar_widget =
      std::make_unique<BView>("calendarwidget", BViewFlag::WillDraw);
  BLayoutBuilder::Group<>(calendar_widget.get(), BOrientation::Horizontal, -2)
      .Add(std::move(date_box))
      .Add(std::move(calendar_button));

  // NewGUI port: the label's layout item takes the control (TakeView())
  auto amount_label_item = amount_->CreateLabelLayoutItem();
  std::ignore = amount_label_item->TakeView(std::move(amount_box));
  auto amount_text_item = amount_->CreateTextViewLayoutItem();
  auto memo_label_item = memo_->CreateLabelLayoutItem();
  std::ignore = memo_label_item->TakeView(std::move(memo));
  auto memo_text_item = memo_->CreateTextViewLayoutItem();

  BLayoutBuilder::Group<>(this, BOrientation::Vertical, kUseHalfItemSpacing)
      .SetInsets(kUseWindowSpacing)
      .AddGroup(BOrientation::Horizontal)
      .AddGroup(BOrientation::Vertical, 0)
      .Add(std::move(from_label))
      .Add(std::move(scrollsrc))
      .End()
      .AddGroup(BOrientation::Vertical, 0)
      .Add(std::move(to_label))
      .Add(std::move(scrolldest))
      .End()
      .End()
      .AddGrid(0.0, kUseSmallSpacing)
      .Add(std::move(date_label), 0, 0)
      .Add(std::move(calendar_widget), 1, 0)
      .Add(BSpaceLayoutItem::CreateHorizontalStrut(kUseDefaultSpacing), 2, 0)
      .Add(std::move(amount_label_item), 3, 0)
      .Add(std::move(amount_text_item), 4, 0)
      .Add(std::move(memo_label_item), 0, 1)
      .Add(std::move(memo_text_item), 1, 1, 4, 1)
      .End()
      .AddStrut(kUseDefaultSpacing)
      .AddGroup(BOrientation::Horizontal)
      .AddGlue(0)
      .Add(std::move(help_button))
      .AddGlue(1)
      .Add(std::move(cancel))
      .Add(std::move(ok))
      .AddGlue()
      .End();
}

void TransferWindow::set_message(BMessage msg) { message_ = std::move(msg); }

void TransferWindow::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case m_source_selected: {
      for (int32 i = 0; i < dest_list_->CountItems(); i++) {
        auto* item = dynamic_cast<AccountListItem*>(dest_list_->ItemAt(i));
        if ((item != nullptr) && !item->IsEnabled()) {
          item->SetEnabled(true);
          dest_list_->InvalidateItem(i);
        }
      }
      if (source_list_->CurrentSelection() >= 0) {
        dest_list_->ItemAt(source_list_->CurrentSelection())->SetEnabled(false);
        dest_list_->InvalidateItem(source_list_->CurrentSelection());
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
      if (date_->TextView()->IsFocus()) {
        date_->validate(false);
        ok_->MakeFocus(true);
      } else if (amount_->TextView()->IsFocus()) {
        amount_->validate(false);
        date_->MakeFocus(true);
      }
      handle_ok_button();
      break;
    }
    case m_next_field: {
      // This message is received from the text filter in order to
      // use the Enter key to change from one entry field to another
      if (date_->TextView()->IsFocus()) {
        date_->validate(false);
        amount_->MakeFocus(true);
      } else if (amount_->TextView()->IsFocus()) {
        amount_->validate(false);
        memo_->MakeFocus(true);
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
          source_list_->ItemAt(source_list_->CurrentSelection()));
      if (sitem == nullptr) {
        break;
      }

      auto* ditem = dynamic_cast<AccountListItem*>(
          dest_list_->ItemAt(dest_list_->CurrentSelection()));
      if (ditem == nullptr) {
        break;
      }

      Fixed amount;
      current_locale().string_to_currency(std::string(amount_->Text()).c_str(),
                                          amount);
      if (amount == 0) {
        show_alert(
            B_TRANSLATE("Not transferring any money"),
            B_TRANSLATE("If you intend to transfer money, it will need to "
                        "be an amount that is not zero."));
        break;
      }

      std::ignore = message_.AddPointer("from", sitem->get_account());
      std::ignore = message_.AddPointer("to", ditem->get_account());
      std::ignore = message_.AddString("amount", amount_->Text());
      std::ignore = message_.AddString("memo", memo_->Text());
      std::ignore = message_.AddString("date", date_->Text());
      std::ignore = messenger_.SendMessage(message_);
      message_.MakeEmpty();

      std::ignore = PostMessage(kQuitRequested);
      break;
    }
    default: {
      BWindow::MessageReceived(msg);
      break;
    }
  }
}

void TransferWindow::handle_ok_button() {
  if (source_list_->CurrentSelection() >= 0) {
    auto* item = dynamic_cast<AccountListItem*>(
        dest_list_->ItemAt(dest_list_->CurrentSelection()));
    if ((item != nullptr) && item->IsEnabled()) {
      ok_->SetEnabled(true);
      return;
    }
  }

  if (ok_->IsEnabled()) {
    ok_->SetEnabled(false);
  }
}

}  // namespace capitalbe_app
