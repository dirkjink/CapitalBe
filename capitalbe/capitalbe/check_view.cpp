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
#include <ngui/Catalog.h>
#include <ngui/DateFormat.h>
#include <ngui/GridLayout.h>
#include <ngui/LayoutBuilder.h>
#include <ngui/Messenger.h>
#include <ngui/TextView.h>
#include <ngui/Window.h>

#include <memory>
#include <string>

#include <stdlib.h>

#include <capitalbe/account.hpp>
#include <capitalbe/calendar_button.hpp>
#include <capitalbe/category_box.hpp>
#include <capitalbe/category_button.hpp>
#include <capitalbe/check_view.hpp>
#include <capitalbe/currency_box.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/date_box.hpp>
#include <capitalbe/msg_defs.hpp>
#include <capitalbe/nav_text_box.hpp>
#include <capitalbe/payee_box.hpp>
#include <capitalbe/time_support.hpp>
#include <capitalbe/transaction_data.hpp>

using namespace ngui;

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "CheckView"

enum { M_ENTER_TRANSACTION = 'entr' };

CheckView::CheckView(const char* name, BViewFlags flags)
    : BView(name, flags | BViewFlag::FrameEvents) {
  auto dateLabel = std::make_unique<BStringView>(
      "datelabel", B_TRANSLATE_CONTEXT("Date", "CommonTerms"));
  dateLabel->SetExplicitMaxSize(gfx::Size{kSizeUnlimited, kSizeUnset});
  auto date = std::make_unique<DateBox>(
      "dateentry", "", nullptr, std::make_unique<BMessage>(M_DATE_CHANGED));
  fDate = date.get();

  auto calendarButton = std::make_unique<CalendarButton>(fDate);

  auto payeeLabel = std::make_unique<BStringView>(
      "payeelabel", B_TRANSLATE_CONTEXT("Payee", "CommonTerms"));
  payeeLabel->SetExplicitMaxSize(gfx::Size{kSizeUnlimited, kSizeUnset});
  auto payee = std::make_unique<PayeeBox>(
      "payeeentry", "", nullptr, std::make_unique<BMessage>(M_PAYEE_CHANGED));
  fPayee = payee.get();
  fPayee->SetCharacterLimit(63);

  auto amountLabel = std::make_unique<BStringView>(
      "amountlabel", B_TRANSLATE_CONTEXT("Amount", "CommonTerms"));
  amountLabel->SetExplicitSize(
      gfx::Size{StringWidth("$10,000,000,000.00"), kSizeUnset});
  auto amount = std::make_unique<CurrencyBox>(
      "amountentry", "", "", std::make_unique<BMessage>(M_AMOUNT_CHANGED));
  fAmount = amount.get();

  auto categoryLabel = std::make_unique<BStringView>(
      "categorylabel", B_TRANSLATE_CONTEXT("Category", "CommonTerms"));
  categoryLabel->SetExplicitSize(
      gfx::Size{StringWidth("aVeryLongCategoryName"), kSizeUnset});
  auto category = std::make_unique<CategoryBox>(
      "categoryentry", "", nullptr,
      std::make_unique<BMessage>(M_CATEGORY_CHANGED));
  fCategory = category.get();

  auto categoryButton = std::make_unique<CategoryButton>(fCategory);

  auto memoLabel = std::make_unique<BStringView>(
      "memolabel", B_TRANSLATE_CONTEXT("Memo", "CommonTerms"));
  memoLabel->SetExplicitMaxSize(gfx::Size{kSizeUnlimited, kSizeUnset});
  auto memo = std::make_unique<NavTextBox>(
      "memoentry", "", nullptr, std::make_unique<BMessage>(M_MEMO_CHANGED));
  fMemo = memo.get();
  fMemo->TextView()->DisallowChar(keys::kEscape);
  fMemo->SetCharacterLimit(63);

  auto enter = std::make_unique<BButton>(
      "enterbutton", B_TRANSLATE("Enter"),
      std::make_unique<BMessage>(M_ENTER_TRANSACTION));
  fEnter = enter.get();
  fEnter->SetExplicitMaxSize(gfx::Size{kSizeUnset, kSizeUnlimited});

#ifndef ENTER_NAVIGATION
  fEnter->MakeDefault(true);
#endif

  //  #ifndef ENTER_NAVIGATION
  //  fEnter->MoveBy(0,-8);
  //  #endif

  gDatabase.AddObserver(this);

  auto calendarWidget =
      std::make_unique<BView>("calendarwidget", BViewFlag::WillDraw);
  BLayoutBuilder::Group<>(calendarWidget.get(), BOrientation::Horizontal, -2)
      .Add(std::move(date))
      .Add(std::move(calendarButton));

  auto categoryWidget =
      std::make_unique<BView>("categorywidget", BViewFlag::WillDraw);
  BLayoutBuilder::Group<>(categoryWidget.get(), BOrientation::Horizontal, -2)
      .Add(std::move(category))
      .Add(std::move(categoryButton));

  BLayoutBuilder::Group<>(this, BOrientation::Vertical, 0)
      .SetInsets(0)
      .AddGrid(1.0f, 0.0f)
      .SetColumnWeight(2, 2.0f)
      .SetColumnWeight(3, 1.0f)
      .Add(std::move(dateLabel), 0, 0)
      .Add(std::move(calendarWidget), 0, 1)
      .Add(std::move(payeeLabel), 1, 0)
      .Add(std::move(payee), 1, 1)
      .Add(std::move(amountLabel), 2, 0)
      .Add(std::move(amount), 2, 1)
      .Add(std::move(categoryLabel), 0, 2)
      .Add(std::move(categoryWidget), 0, 3)
      .Add(std::move(memoLabel), 1, 2, 2)
      .Add(std::move(memo), 1, 3, 2)
      .Add(std::move(enter), 3, 1, 1, 3)
      .End();
}

CheckView::~CheckView() {
  gDatabase.RemoveObserver(this);
  for (int32 i = 0; i < gDatabase.CountAccounts(); i++) {
    Account* account = gDatabase.AccountAt(i);
    account->RemoveObserver(this);
  }
}

void CheckView::AttachedToWindow() {
  SetViewColor(Parent()->ViewColor());
  SetNotifyTarget(this);

  fEnter->SetTarget(this);
}

void CheckView::AllAttached() {
  BView::AllAttached();

  // NewGUI port: here, after the boxes set their own messengers in their
  // AttachedToWindow() (Haiku: in AttachedToWindow())
  fDate->GetFilter()->SetMessenger(std::make_unique<BMessenger>(this));
  fPayee->GetFilter()->SetMessenger(std::make_unique<BMessenger>(this));
  fAmount->GetFilter()->SetMessenger(std::make_unique<BMessenger>(this));
  fCategory->GetFilter()->SetMessenger(std::make_unique<BMessenger>(this));
  fMemo->GetFilter()->SetMessenger(std::make_unique<BMessenger>(this));
}

void CheckView::MessageReceived(BMessage* msg) {
  if (DispatchNotification(msg)) {
    return;
  }

  int32 start;
  std::string string;
  switch (msg->what) {
    case M_PAYEE_AUTOCOMPLETE: {
      start = msg->GetInt32("start", 0);
      string = msg->GetString("string", "");
      fPayee->SetText(string);
      fPayee->TextView()->Select(start, static_cast<int32>(string.length()));
      break;
    }
    case M_CATEGORY_AUTOCOMPLETE: {
      start = msg->GetInt32("start", 0);
      string = msg->GetString("string", "");
      fCategory->SetText(string);
      fCategory->TextView()->Select(start, static_cast<int32>(string.length()));
      break;
    }

#ifdef ENTER_NAVIGATION

    case M_ENTER_NAVIGATION: {
      if (!fMemo->TextView()->IsFocus()) {
        DoNextField();
        break;
      }

      // fall through to the next case
    }

#endif

    case M_ENTER_TRANSACTION: {
      // The text filter sends this message whenever the user hits Enter
      // from the Memo field. The CheckView instance should do whatever is
      // needed to post the transaction into the register

      // NewGUI port: CategoryBox::Validate() may have to ask for the
      // type; then it sends this message again once the user answered
      if (!fDate->Validate() || !fPayee->Validate() || !fAmount->Validate() ||
          !fCategory->Validate(
              std::make_unique<BMessage>(M_ENTER_TRANSACTION))) {
        break;
      }

      Account* acc = gDatabase.CurrentAccount();
      if (!acc) {
        break;
      }

      // NewGUI port: the time stamp goes to SetTimeStamp(); the original
      // passed it as the status (the last argument), whose low byte
      // then became the status
      TransactionData trans(acc, std::string(fDate->Text()).c_str(),
                            fCategory->GetType().c_str(),
                            std::string(fPayee->Text()).c_str(),
                            std::string(fAmount->Text()).c_str(),
                            std::string(fCategory->Text()).c_str(),
                            std::string(fMemo->Text()).c_str());
      trans.SetTimeStamp(real_time_clock_usecs());

      gDatabase.AddTransaction(trans);
      acc->SetCurrentTransaction(trans.GetID());

      MakeEmpty();

      gDatabase.GetTransaction(trans.GetID(), trans);
      fDate->SetDate(trans.Date());

      std::string str;
      gDefaultLocale.DateToString(fDate->GetDate(), str);
      fDate->SetText(str);
      fDate->MakeFocus(true);
      break;
    }
    case M_PREVIOUS_FIELD: {
      if (fDate->TextView()->IsFocus()) {
        if (fDate->Validate(false)) {
          if (gDatabase.CurrentAccount() && !fDate->Text().empty()) {
            time_t date;
            gDefaultLocale.StringToDate(std::string(fDate->Text()).c_str(),
                                        date);
            fDate->SetDate(date);
          }
          fMemo->MakeFocus(true);
        }
        break;
      } else if (fPayee->TextView()->IsFocus()) {
        if (fPayee->Validate(false)) {
          fDate->MakeFocus(true);
        }
      } else if (fAmount->TextView()->IsFocus()) {
        if (fAmount->Validate(false)) {
          fPayee->MakeFocus(true);
        }
      } else if (fCategory->TextView()->IsFocus()) {
        //              if(fCategory->Validate())
        fAmount->MakeFocus(true);
      }
      if (fMemo->TextView()->IsFocus()) {
        fCategory->MakeFocus(true);
      }
      break;
    }
    case M_NEXT_FIELD: {
      _DoNextField();
      break;
    }
    default: {
      BView::MessageReceived(msg);
    }
  }
}

void CheckView::ClearAllFields() {
  fDate->SetText("");
  fPayee->SetText("");
  fAmount->SetText("");
  fCategory->SetText("");
  fMemo->SetText("");
}

void CheckView::SetFields(const char* date, const char* /*type*/,
                          const char* payee, const char* amount,
                          const char* category, const char* memo) {
  time_t tDate = 0;
  gDefaultLocale.StringToDate(date, tDate);
  fDate->SetDate(tDate);
  fDate->SetText(date);
  fPayee->SetText(payee);
  fAmount->SetText(amount);
  fCategory->SetText(category);
  fMemo->SetText(memo);
}

void CheckView::HandleNotify(const uint64& value, const BMessage* msg) {
  if (value & WATCH_SELECT) {
    if (value & WATCH_ACCOUNT) {
      MakeEmpty();

      Account* account = msg != NULL ? static_cast<Account*>(const_cast<void*>(
                                           msg->GetPointer("item", NULL)))
                                     : NULL;
      if (account && !account->HasObserver(this)) {
        account->AddObserver(this);
      }

      if (!account) {
        // This happens when the last account is deleted -- there
        // is no longer a current account
        fDate->MakeFocus(true);
        return;
      }

      if (account->CountTransactions() > 0) {
        TransactionData data;
        gDatabase.GetTransaction(account->GetID(), data);
        fDate->SetDate(data.Date());

        std::string text;
        gDefaultLocale.DateToString(data.Date(), text);
        fDate->SetText(text);
      } else {
        std::string text;
        gDefaultLocale.DateToString(GetCurrentDate(), text);
        fDate->SetText(text);
      }

      fDate->MakeFocus(true);
    } else if (value & WATCH_TRANSACTION) {
      if (auto id = msg->FindInt32("id"); id.has_value()) {
        if (gDatabase.CurrentAccount()) {
          ClearAllFields();

          TransactionData data;
          gDatabase.GetTransaction(static_cast<uint32>(*id), data);
          fDate->SetDate(data.Date());

          std::string text;
          gDefaultLocale.DateToString(data.Date(), text);
          fDate->SetText(text);
        }
      }
    }
  }
}

void CheckView::MakeEmpty() {
  fDate->SetText("");
  fPayee->SetText("");
  fAmount->SetText("");
  fCategory->SetText("");
  fMemo->SetText("");
}

void CheckView::MakeFocus(bool value) { fDate->MakeFocus(value); }

void CheckView::FrameResized(float /*width*/, float /*height*/) {}

void CheckView::_DoNextField() {
  if (fDate->TextView()->IsFocus()) {
    if (fDate->Validate(false)) {
      if (gDatabase.CurrentAccount() && !fDate->Text().empty()) {
        time_t date;
        gDefaultLocale.StringToDate(std::string(fDate->Text()).c_str(), date);
        fDate->SetDate(date);
      }
    }
    fPayee->MakeFocus(true);
  } else if (fPayee->TextView()->IsFocus()) {
    if (fPayee->Validate(false)) {
      fAmount->MakeFocus(true);
    }
  } else if (fAmount->TextView()->IsFocus()) {
    if (fAmount->Validate(false)) {
      fCategory->MakeFocus(true);
    }
  } else if (fCategory->TextView()->IsFocus()) {
    fMemo->MakeFocus(true);
  } else if (fMemo->TextView()->IsFocus()) {
    fEnter->MakeFocus(true);
  } else {
    // We should *never* be here
    ShowBug("M_NEXT_FIELD received for unknown view in CheckView");
  }
}

void CheckView::SetFieldsEnabled(bool enabled) {
  fDate->SetEnabled(enabled);
  // NewGUI port: always on the window's thread, no LockLooper()
  fDate->MakeFocus(enabled);

  fPayee->SetEnabled(enabled);
  fAmount->SetEnabled(enabled);
  fCategory->SetEnabled(enabled);
  fMemo->SetEnabled(enabled);
  fEnter->SetEnabled(enabled);
}
