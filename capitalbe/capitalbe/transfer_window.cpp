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

#include <ngui/AppDefs.h>
#include <ngui/Catalog.h>
#include <ngui/Font.h>
#include <ngui/InterfaceDefs.h>
#include <ngui/LayoutBuilder.h>
#include <ngui/MessageFilter.h>
#include <ngui/Messenger.h>
#include <ngui/ScrollView.h>
#include <ngui/SpaceLayoutItem.h>
#include <ngui/TextView.h>

#include <memory>
#include <string>

#include <capitalbe/calendar_button.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/currency_box.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/date_box.hpp>
#include <capitalbe/fixed.hpp>
#include <capitalbe/help.hpp>
#include <capitalbe/msg_defs.hpp>

using namespace ngui;

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "TransferWindow"

#define M_SOURCE_SELECTED 'srsl'
#define M_DEST_SELECTED 'dssl'
#define M_DATE_CHANGED 'dtch'
#define M_AMOUNT_CHANGED 'amch'
#define M_SHOW_CALENDER 'shca'
#define M_SET_DATE 'stdt'

// NewGUI port: no B_NOT_MINIMIZABLE; B_CLOSE_ON_ESCAPE is a shortcut
// (_InitObject())
TransferWindow::TransferWindow(BMessenger target)
    : BWindow(gfx::Rect{0, 0, 401, 351}, B_TRANSLATE("Add account transfer"),
              BWindowLook::Titled, BWindowFeel::ModalApp,
              BWindowFlag::NotZoomable | BWindowFlag::AutoUpdateSizeLimits),
      fMessenger(std::move(target)),
      fMessage(M_CREATE_TRANSFER) {
  _InitObject(NULL, NULL, Fixed(0));
}

TransferWindow::TransferWindow(BMessenger target, Account* src, Account* dest,
                               const Fixed& amount)
    : BWindow(gfx::Rect{0, 0, 401, 351}, B_TRANSLATE("Edit transfer"),
              BWindowLook::Titled, BWindowFeel::ModalApp,
              BWindowFlag::NotZoomable | BWindowFlag::AutoUpdateSizeLimits),
      fMessenger(std::move(target)) {
  _InitObject(src, dest, amount);
}

void TransferWindow::_InitObject(Account* src, Account* dest,
                                 const Fixed& amount) {
  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE
  AddShortcut(keys::kEscape, BModifier::NoCommand,
              std::make_unique<BMessage>(kQuitRequested));
  AddShortcut('W', BModifier::Command,
              std::make_unique<BMessage>(kQuitRequested));
  AddShortcut('Q', BModifier::Command,
              std::make_unique<BMessage>(kQuitRequested));

  auto fromLabel =
      std::make_unique<BStringView>("fromlabel", B_TRANSLATE("From account:"));
  fFromLabel = fromLabel.get();
  fFromLabel->SetExplicitMaxSize(gfx::Size{kSizeUnlimited, kSizeUnset});

  auto toLabel =
      std::make_unique<BStringView>("tolabel", B_TRANSLATE("To account:"));
  fToLabel = toLabel.get();
  fToLabel->SetExplicitMaxSize(gfx::Size{kSizeUnlimited, kSizeUnset});

  auto helpButton = std::make_unique<HelpButton>("start.html", "#transfer");

  auto ok =
      std::make_unique<BButton>("okbutton", B_TRANSLATE("OK"),
                                std::make_unique<BMessage>(M_CREATE_TRANSFER));
  fOK = ok.get();
  fOK->SetEnabled(false);
  fOK->MakeDefault(true);

  auto cancel =
      std::make_unique<BButton>("cancelbutton", B_TRANSLATE("Cancel"),
                                std::make_unique<BMessage>(kQuitRequested));
  fCancel = cancel.get();

  auto memo = std::make_unique<BTextControl>("memobox", B_TRANSLATE("Memo:"),
                                             "", nullptr);
  fMemo = memo.get();

  std::string amt;
  std::string temp = B_TRANSLATE_CONTEXT("Amount", "CommonTerms");
  temp += ":";
  gCurrentLocale.CurrencyToString(amount, amt);
  auto amountBox = std::make_unique<CurrencyBox>("amountbox", temp.c_str(),
                                                 amt.c_str(), nullptr);
  fAmount = amountBox.get();
  // NewGUI port: the box sends M_NEXT_FIELD … to itself (AttachedToWindow());
  // it passes them on to its parents and this window

  auto dateLabel =
      std::make_unique<BStringView>("datelabel", B_TRANSLATE("Date:"));
  dateLabel->SetExplicitMinSize(gfx::Size{
      BFont::Plain().StringWidth(B_TRANSLATE("Date:")) + 10, kSizeUnset});
  auto dateBox = std::make_unique<DateBox>("datebox", nullptr, "", nullptr);
  fDate = dateBox.get();
  //  fDate->SetEscapeCancel(true);

  auto calendarButton = std::make_unique<CalendarButton>(fDate);

  if (src && dest) {
    std::string datestr;
    gDefaultLocale.DateToString(fDate->GetDate(), datestr);
    fDate->SetText(datestr);
  } else {
    std::string datestr;
    gDefaultLocale.DateToString(fDate->GetDate(), datestr);
    fDate->SetText(datestr);
  }

  auto sourceList = std::make_unique<BListView>("sourcelist");
  fSourceList = sourceList.get();
  auto scrollsrc = std::make_unique<BScrollView>(
      "sourcescroll", std::move(sourceList), BViewFlags{}, false, true);
  fSourceList->SetSelectionMessage(
      std::make_unique<BMessage>(M_SOURCE_SELECTED));

  auto destList = std::make_unique<BListView>("destlist");
  fDestList = destList.get();
  auto scrolldest = std::make_unique<BScrollView>(
      "destscroll", std::move(destList), BViewFlags{}, false, true);
  fDestList->SetSelectionMessage(std::make_unique<BMessage>(M_DEST_SELECTED));

  int32 current = -1;
  for (int32 i = 0; i < gDatabase.CountAccounts(); i++) {
    Account* acc = gDatabase.AccountAt(i);
    if (acc && !acc->IsClosed()) {
      fSourceList->AddItem(std::make_unique<AccountListItem>(acc));
      fDestList->AddItem(std::make_unique<AccountListItem>(acc));
      if (acc == gDatabase.CurrentAccount()) {
        current = i;
      }
    }
  }

  if (current >= 0 && fDestList->ItemAt(current) != NULL) {
    fSourceList->Select(current);
    fDestList->ItemAt(current)->SetEnabled(false);
  }

  if (gDatabase.CountAccounts() == 2) {
    // When there are just 2 accounts, automatically select the other account
    // and set focus to the amount box
    if (fSourceList->CurrentSelection() == 0) {
      fDestList->Select(1);
    } else {
      fDestList->Select(0);
    }
    fAmount->MakeFocus(true);
    fOK->SetEnabled(true);
  } else {
    fDestList->MakeFocus(true);
  }

  auto calendarWidget =
      std::make_unique<BView>("calendarwidget", BViewFlag::WillDraw);
  BLayoutBuilder::Group<>(calendarWidget.get(), BOrientation::Horizontal, -2)
      .Add(std::move(dateBox))
      .Add(std::move(calendarButton));

  // NewGUI port: the label's layout item takes the control (TakeView())
  auto amountLabelItem = fAmount->CreateLabelLayoutItem();
  (void)amountLabelItem->TakeView(std::move(amountBox));
  auto amountTextItem = fAmount->CreateTextViewLayoutItem();
  auto memoLabelItem = fMemo->CreateLabelLayoutItem();
  (void)memoLabelItem->TakeView(std::move(memo));
  auto memoTextItem = fMemo->CreateTextViewLayoutItem();

  BLayoutBuilder::Group<>(this, BOrientation::Vertical, kUseHalfItemSpacing)
      .SetInsets(kUseWindowSpacing)
      .AddGroup(BOrientation::Horizontal)
      .AddGroup(BOrientation::Vertical, 0)
      .Add(std::move(fromLabel))
      .Add(std::move(scrollsrc))
      .End()
      .AddGroup(BOrientation::Vertical, 0)
      .Add(std::move(toLabel))
      .Add(std::move(scrolldest))
      .End()
      .End()
      .AddGrid(0.0, kUseSmallSpacing)
      .Add(std::move(dateLabel), 0, 0)
      .Add(std::move(calendarWidget), 1, 0)
      .Add(BSpaceLayoutItem::CreateHorizontalStrut(kUseDefaultSpacing), 2, 0)
      .Add(std::move(amountLabelItem), 3, 0)
      .Add(std::move(amountTextItem), 4, 0)
      .Add(std::move(memoLabelItem), 0, 1)
      .Add(std::move(memoTextItem), 1, 1, 4, 1)
      .End()
      .AddStrut(kUseDefaultSpacing)
      .AddGroup(BOrientation::Horizontal)
      .AddGlue(0)
      .Add(std::move(helpButton))
      .AddGlue(1)
      .Add(std::move(cancel))
      .Add(std::move(ok))
      .AddGlue()
      .End();
}

void TransferWindow::SetMessage(BMessage msg) { fMessage = std::move(msg); }

void TransferWindow::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case M_SOURCE_SELECTED: {
      for (int32 i = 0; i < fDestList->CountItems(); i++) {
        AccountListItem* item = (AccountListItem*)fDestList->ItemAt(i);
        if (item && !item->IsEnabled()) {
          item->SetEnabled(true);
          fDestList->InvalidateItem(i);
        }
      }
      if (fSourceList->CurrentSelection() >= 0) {
        fDestList->ItemAt(fSourceList->CurrentSelection())->SetEnabled(false);
        fDestList->InvalidateItem(fSourceList->CurrentSelection());
      }
      _HandleOKButton();
      break;
    }
    case M_DEST_SELECTED: {
      _HandleOKButton();
      break;
    }
    case M_PREVIOUS_FIELD: {
      // This message is received from the text filter in order to
      // use the Enter key to change from one entry field to another but in the
      // reverse order from M_NEXT_FIELD
      if (fDate->TextView()->IsFocus()) {
        fDate->Validate(false);
        fOK->MakeFocus(true);
      } else if (fAmount->TextView()->IsFocus()) {
        fAmount->Validate(false);
        fDate->MakeFocus(true);
      }
      _HandleOKButton();
      break;
    }
    case M_NEXT_FIELD: {
      // This message is received from the text filter in order to
      // use the Enter key to change from one entry field to another
      if (fDate->TextView()->IsFocus()) {
        fDate->Validate(false);
        fAmount->MakeFocus(true);
      } else if (fAmount->TextView()->IsFocus()) {
        fAmount->Validate(false);
        fMemo->MakeFocus(true);
      }
      _HandleOKButton();
      break;
    }
    case M_CREATE_TRANSFER: {
      if (!fDate->Validate()) {
        break;
      }

      if (!fAmount->Validate()) {
        break;
      }

      AccountListItem* sitem = (AccountListItem*)fSourceList->ItemAt(
          fSourceList->CurrentSelection());
      if (!sitem) {
        break;
      }

      AccountListItem* ditem =
          (AccountListItem*)fDestList->ItemAt(fDestList->CurrentSelection());
      if (!ditem) {
        break;
      }

      Fixed amount;
      gCurrentLocale.StringToCurrency(std::string(fAmount->Text()).c_str(),
                                      amount);
      if (amount == 0) {
        ShowAlert(
            B_TRANSLATE("Not transferring any money"),
            B_TRANSLATE("If you intend to transfer money, it will need to "
                        "be an amount that is not zero."));
        break;
      }

      (void)fMessage.AddPointer("from", sitem->GetAccount());
      (void)fMessage.AddPointer("to", ditem->GetAccount());
      (void)fMessage.AddString("amount", fAmount->Text());
      (void)fMessage.AddString("memo", fMemo->Text());
      (void)fMessage.AddString("date", fDate->Text());
      (void)fMessenger.SendMessage(fMessage);
      fMessage.MakeEmpty();

      (void)PostMessage(kQuitRequested);
      break;
    }
    default: {
      BWindow::MessageReceived(msg);
      break;
    }
  }
}

void TransferWindow::_HandleOKButton() {
  if (fSourceList->CurrentSelection() >= 0) {
    AccountListItem* item =
        (AccountListItem*)fDestList->ItemAt(fDestList->CurrentSelection());
    if (item && item->IsEnabled()) {
      fOK->SetEnabled(true);
      return;
    }
  }

  if (fOK->IsEnabled()) {
    fOK->SetEnabled(false);
  }
}
