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
#include <ngui/AppDefs.h>
#include <ngui/Catalog.h>
#include <ngui/Font.h>
#include <ngui/InterfaceDefs.h>
#include <ngui/LayoutBuilder.h>
#include <ngui/MessageFilter.h>
#include <ngui/StringView.h>
#include <ngui/TextView.h>
#include <capitalbe/account_settings_window.hpp>

#include <cstring>
#include <memory>
#include <string>

#include <capitalbe/auto_text_control.hpp>
#include <capitalbe/calendar_button.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/help.hpp>
#include <capitalbe/msg_defs.hpp>
#include <capitalbe/pref_window.hpp>
#include <capitalbe/preferences.hpp>

using namespace ngui;

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "Account"

enum {
  M_EDIT_ACCOUNT_SETTINGS = 'east',
  M_DATA_CHANGED = 'dtch',
  M_NEGATIVE_AMOUNT = 'nega',
  M_TOGGLE_USE_DEFAULT = 'tgud'
};

AccountSettingsWindow::AccountSettingsWindow(Account* account)
    : BWindow(gfx::Rect{0, 0, 2, 2}, B_TRANSLATE("Account settings"),
              BWindowLook::Floating, BWindowFeel::ModalApp,
              BWindowFlag::NotResizable | BWindowFlag::NotZoomable |
                  BWindowFlag::AutoUpdateSizeLimits),
      fAccount(account) {
  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE; there is no B_NOT_MINIMIZABLE
  AddShortcut(keys::kEscape, BModifier::NoCommand,
              std::make_unique<BMessage>(kQuitRequested));
  AddShortcut('W', BModifier::Command,
              std::make_unique<BMessage>(kQuitRequested));
  AddShortcut('Q', BModifier::Command,
              std::make_unique<BMessage>(kQuitRequested));

  fOpeningTransactionExists = false;

  if (fAccount == NULL) {
    SetTitle(B_TRANSLATE("New account"));
  } else {
    fOpeningTransactionExists = _GetOpeningTransaction();
  }

  auto accountName = std::make_unique<AutoTextControl>(
      "accname", B_TRANSLATE("Name:"), (fAccount ? fAccount->Name() : ""),
      std::make_unique<BMessage>(M_DATA_CHANGED));
  fAccountName = accountName.get();
  fAccountName->SetCharacterLimit(32);
  fAccountName->TextView()->SetExplicitMinSize(gfx::Size{
      BFont::Plain().StringWidth("QuiteALongAccountName"), kSizeUnset});

  auto openingDate = std::make_unique<DateBox>(
      "opendate", nullptr, "", std::make_unique<BMessage>(M_DATA_CHANGED));
  fOpeningDate = openingDate.get();
  auto calendarButton = std::make_unique<CalendarButton>(fOpeningDate);

  auto openingAmount = std::make_unique<CurrencyBox>(
      "openamount", nullptr, "", std::make_unique<BMessage>(M_DATA_CHANGED));
  fOpeningAmount = openingAmount.get();

  auto negativeButton = std::make_unique<BButton>(
      "\xcc\xb5", std::make_unique<BMessage>(M_NEGATIVE_AMOUNT));
  fNegativeButton = negativeButton.get();
  fNegativeButton->SetBehavior(BButton::BBehavior::Toggle);
  fNegativeButton->SetToolTip(B_TRANSLATE("Use a negative opening balance."));
  float width, height;
  fOpeningAmount->GetPreferredSize(&width, &height);
  gfx::Size size{height - 2, height};
  fNegativeButton->SetExplicitSize(size);

  if (fOpeningTransactionExists) {
    fOpeningDate->SetDate(fOpeningTransaction.Date());
    fOpeningDate->Validate();
    std::string tempstr;
    bool negative = fOpeningTransaction.Amount() < 0;
    gCurrentLocale.CurrencyToString(
        negative ? fOpeningTransaction.Amount().InvertAsCopy()
                 : fOpeningTransaction.Amount(),
        tempstr);
    fOpeningAmount->SetText(tempstr);
    if (negative) {
      fNegativeButton->SetValue(kControlOn);
      (void)PostMessage(M_NEGATIVE_AMOUNT);
    }
  }

  auto useDefault = std::make_unique<BCheckBox>(
      "usedefault", B_TRANSLATE("Use system currency format"),
      std::make_unique<BMessage>(M_TOGGLE_USE_DEFAULT));
  fUseDefault = useDefault.get();
  if (!fAccount || fAccount->IsUsingDefaultLocale()) {
    fUseDefault->SetValue(kControlOn);
  }

  Locale templocale;
  if (fAccount) {
    templocale = fAccount->GetLocale();
  }
  auto prefView = std::make_unique<CurrencyPrefView>("prefview", &templocale);
  fPrefView = prefView.get();

  auto helpButton = std::make_unique<HelpButton>("start.html", "#new-account");

  auto ok = std::make_unique<BButton>(
      "okbutton", B_TRANSLATE("OK"),
      std::make_unique<BMessage>(M_EDIT_ACCOUNT_SETTINGS));
  fOK = ok.get();

  if (fAccountName->Text().empty()) {
    fOK->SetEnabled(false);
  }

  auto cancel =
      std::make_unique<BButton>("cancelbutton", B_TRANSLATE("Cancel"),
                                std::make_unique<BMessage>(kQuitRequested));

  fOK->MakeDefault(true);

  if (!fAccount || fAccount->IsUsingDefaultLocale()) {
    fPrefView->Hide();
  }

  auto calendarWidget =
      std::make_unique<BView>("calendarwidget", BViewFlag::WillDraw);
  BLayoutBuilder::Group<>(calendarWidget.get(), BOrientation::Horizontal, -2)
      .Add(std::move(openingDate))
      .Add(std::move(calendarButton));

  auto amountWidget =
      std::make_unique<BView>("amountwidget", BViewFlag::WillDraw);
  BLayoutBuilder::Group<>(amountWidget.get(), BOrientation::Horizontal, -2)
      .Add(std::move(openingAmount))
      .Add(std::move(negativeButton));

  // NewGUI port: the label's layout item takes the control (TakeView())
  auto nameLabelItem = fAccountName->CreateLabelLayoutItem();
  (void)nameLabelItem->TakeView(std::move(accountName));

  BLayoutBuilder::Group<>(this, BOrientation::Vertical, kUseDefaultSpacing)
      .SetInsets(kUseDefaultSpacing)
      .AddGrid(kUseSmallSpacing)
      .Add(std::move(nameLabelItem), 0, 0)
      .Add(fAccountName->CreateTextViewLayoutItem(), 1, 0)
      .Add(std::make_unique<BStringView>("", B_TRANSLATE("Opening date:")), 0,
           1)
      .Add(std::move(calendarWidget), 1, 1)
      .Add(std::make_unique<BStringView>("", B_TRANSLATE("Opening balance:")),
           0, 2)
      .Add(std::move(amountWidget), 1, 2)
      .End()
      .AddGroup(BOrientation::Vertical, kUseDefaultSpacing)
      .Add(std::move(useDefault))
      .Add(std::move(prefView))
      .End()
      .AddGroup(BOrientation::Horizontal, kUseDefaultSpacing)
      .AddGlue(0)
      .Add(std::move(helpButton))
      .AddGlue(1)
      .Add(std::move(cancel))
      .Add(std::move(ok))
      .End();

  CenterIn(Frame());
  fAccountName->MakeFocus(true);
}

void AccountSettingsWindow::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case M_PREVIOUS_FIELD: {
      if (fOpeningDate->TextView()->IsFocus()) {
        fAccountName->MakeFocus(true);
      } else if (fOpeningAmount->TextView()->IsFocus()) {
        fOpeningDate->MakeFocus(true);
      }
      break;
    }
    case M_NEXT_FIELD: {
      if (fOpeningDate->TextView()->IsFocus()) {
        fOpeningAmount->MakeFocus(true);
      } else if (fOpeningAmount->TextView()->IsFocus()) {
        fUseDefault->MakeFocus(true);
      }
      break;
    }
    case M_EDIT_ACCOUNT_SETTINGS: {
      _UpdateStates();
      if (!fOK->IsEnabled()) {
        break;
      }

      Locale customLocale;
      fPrefView->GetSettings(customLocale);

      const std::string name(fAccountName->Text());
      if (!fAccount) {
        gDatabase.AddAccount(
            name.c_str(), ACCOUNT_BANK, "Open",
            fUseDefault->Value() == kControlOn ? NULL : &customLocale);
        fAccount = gDatabase.AccountByName(name.c_str());
      } else {
        if (name != fAccount->Name()) {
          gDatabase.RenameAccount(fAccount, name.c_str());
        }

        if (fUseDefault->Value() != kControlOn) {
          fAccount->UseDefaultLocale(false);
          fAccount->SetLocale(customLocale);
        } else {
          fAccount->UseDefaultLocale(true);
        }
      }

      // Opening balance date and amount not empty, create opening transaction.
      if (!fOpeningAmount->Text().empty() && !fOpeningDate->Text().empty()) {
        const char* type =
            fNegativeButton->Value() == kControlOff ? "DEP" : "ATM";
        fOpeningTransaction.Set(
            fAccount, std::string(fOpeningDate->Text()).c_str(), type, NULL,
            std::string(fOpeningAmount->Text()).c_str(),
            B_TRANSLATE_CONTEXT("Opening balance", "CommonTerms"), NULL,
            fOpeningTransaction.Status());
        try {
          if (fOpeningTransactionExists) {
            gDatabase.RemoveTransaction(fOpeningTransaction.GetID());
          }

          gDatabase.AddTransaction(fOpeningTransaction);
        } catch (CppSQLite3Exception& e) {
          // NewGUI port: not the message, which may quote the
          // opening transaction (see ReportableError())
          const std::string msg =
              "Database Exception in AccountSettingsWindow: " +
              ReportableError(e) + "\n";
          ShowBug(msg.c_str());
        }
      }

      (void)PostMessage(kQuitRequested);
      break;
    }
    case M_TOGGLE_USE_DEFAULT: {
      bool useDefault = fUseDefault->Value() == kControlOn;

      if (useDefault) {
        fPrefView->Hide();
      } else {
        fPrefView->Show();
      }

      break;
    }
    case M_DATA_CHANGED: {
      _UpdateStates();
      break;
    }
    case M_NEGATIVE_AMOUNT: {
      gfx::Color color = fNegativeButton->Value() == kControlOff
                             ? ui_color(BColorWhich::ControlText)
                             : gNegativeColor;
      const BFont plain = BFont::Plain();
      fOpeningAmount->TextView()->SetFontAndColor(&plain, kFontAll, &color);
      break;
    }
    default: {
      BWindow::MessageReceived(msg);
      break;
    }
  }
}

bool AccountSettingsWindow::_GetOpeningTransaction() {
  std::string command;
  std::string category;
  CppSQLite3Buffer sqlBuf;

  category = std::string("%") +
             B_TRANSLATE_CONTEXT("Opening balance", "CommonTerms") + "%";
  sqlBuf.format("%Q", category.c_str());  // Make sure the string is escaped

  command = "SELECT * FROM account_" + std::to_string(fAccount->GetID()) +
            " WHERE" + " LOWER(category) LIKE LOWER(" + (const char*)sqlBuf +
            ")" + " ORDER BY date, payee;";

  CppSQLite3Query query =
      gDatabase.DBQuery(command.c_str(), "Find opening transaction");

  bool found = false;
  uint32 currentid = 0;
  if (!query.eof()) {
    found = true;
    currentid = static_cast<uint32>(query.getIntField(1));
    fOpeningTransaction.SetID(currentid);
    fOpeningTransaction.SetDate(query.getInt64Field(2));
    fOpeningTransaction.SetType(query.getStringField(3));
    fOpeningTransaction.SetPayee(query.getStringField(4));
    fOpeningTransaction.SetAccount(fAccount);

    Fixed f;
    f.SetPremultiplied(query.getInt64Field(5));
    fOpeningTransaction.AddCategory(query.getStringField(6), f, true);

    if (!query.fieldIsNull(7)) {
      fOpeningTransaction.SetMemoAt(fOpeningTransaction.CountCategories() - 1,
                                    query.getStringField(7));
    }

    std::string status = query.getStringField(8);
    if (ICompare(status, "Reconciled") == 0) {
      fOpeningTransaction.SetStatus(TRANS_RECONCILED);
    } else if (ICompare(status, "Cleared") == 0) {
      fOpeningTransaction.SetStatus(TRANS_CLEARED);
    } else {
      fOpeningTransaction.SetStatus(TRANS_OPEN);
    }
  }
  return found;
}

void AccountSettingsWindow::_UpdateStates() {
  bool nameEmpty = fAccountName->Text().empty();
  bool dateEmpty = fOpeningDate->Text().empty();
  bool amountEmpty = fOpeningAmount->Text().empty();

  fAccountName->MarkAsInvalid(nameEmpty);

  if (!dateEmpty) {
    fOpeningDate->Validate();
  }

  if (!amountEmpty) {
    fOpeningAmount->Validate();
  }

  if (dateEmpty && amountEmpty) {
    fOpeningDate->MarkAsInvalid(false);
    fOpeningAmount->MarkAsInvalid(false);
  } else {
    fOpeningDate->MarkAsInvalid(dateEmpty);
    fOpeningAmount->MarkAsInvalid(amountEmpty);
  }

  fOK->SetEnabled(!nameEmpty & !(dateEmpty ^ amountEmpty));
}