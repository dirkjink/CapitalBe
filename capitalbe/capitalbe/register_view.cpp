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

#include <ngui/Catalog.h>
#include <ngui/Font.h>
#include <ngui/LayoutBuilder.h>
#include <ngui/ScrollView.h>
#include <ngui/StringView.h>
#include <ngui/TextView.h>
#include <ngui/Window.h>

#include <memory>
#include <string>

#include <capitalbe/account.hpp>
#include <capitalbe/account_list_view.hpp>
#include <capitalbe/check_view.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/filter_view.hpp>
#include <capitalbe/main_window.hpp>
#include <capitalbe/preferences.hpp>
#include <capitalbe/quick_tracker_item.hpp>
#include <capitalbe/time_support.hpp>

using namespace ngui;

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "RegisterView"

RegisterView::RegisterView(const char* name, int32 select)
    : BView(name, BViewFlag::WillDraw | BViewFlag::FrameEvents),
      fSelectedAcc(select) {
  SetViewUIColor(BColorWhich::PanelBackground);

  // Accounts
  auto accountLabel =
      std::make_unique<BStringView>("accountlabel", B_TRANSLATE("Accounts"));
  accountLabel->SetFont(BFont::Bold());
  accountLabel->SetExplicitMaxSize(gfx::Size{kSizeUnlimited, kSizeUnset});

  //  fAccountView = new DragListView(r,"accountview");
  auto accountView = std::make_unique<AccountList>();
  fAccountView = accountView.get();
  fAccountView->SetSelectionMessage(
      std::make_unique<BMessage>(M_SELECT_ACCOUNT));
  fAccountView->SetInvocationMessage(
      std::make_unique<BMessage>(M_SHOW_ACCOUNT_SETTINGS));

  auto accountScroller = std::make_unique<BScrollView>(
      "accountscroll", std::move(accountView), BViewFlags(), false, true);
  fAccountScroller = accountScroller.get();
  fAccountScroller->SetViewColor(ViewColor());

  // Checkview
  auto checkView =
      std::make_unique<CheckView>("checkview", BViewFlag::WillDraw);
  fCheckView = checkView.get();
  gDatabase.AddObserver(fCheckView);

  for (int32 i = 0; i < gDatabase.CountAccounts(); i++) {
    Account* acc = gDatabase.AccountAt(i);
    fAccountView->AddItem(std::make_unique<AccountListItem>(acc));
    acc->AddObserver(this);
  }

  // Transactions list
  auto transactionLabel = std::make_unique<BStringView>(
      "transactionlabel", B_TRANSLATE("Transactions"));
  fTransactionlabel = transactionLabel.get();
  fTransactionlabel->SetFont(BFont::Bold());
  fTransactionlabel->SetExplicitMaxSize(gfx::Size{kSizeUnlimited, kSizeUnset});

  auto transactionView = std::make_unique<TransactionView>();
  fTransactionView = transactionView.get();
  gDatabase.AddObserver(fTransactionView);
  gDatabase.AddObserver(this);

  // Filter
  auto filterBox = std::make_unique<BBox>("filterbox");
  filterBox->SetLabel(B_TRANSLATE("Filter"));
  auto filterView =
      std::make_unique<FilterView>("filterview", BViewFlag::WillDraw);
  fFilterView = filterView.get();

  // QuickTracker
  auto qtBox = std::make_unique<BBox>("qtbox");
  qtBox->SetLabel(B_TRANSLATE("QuickTracker"));
  auto qtItem = std::make_unique<QTNetWorthItem>("networth");

  BLayoutBuilder::Group<>(filterBox.get(), BOrientation::Vertical, 0)
      .SetInsets(kUseDefaultSpacing, kUseBigSpacing, kUseDefaultSpacing,
                 kUseDefaultSpacing)
      .Add(std::move(filterView));

  BLayoutBuilder::Group<>(qtBox.get(), BOrientation::Vertical, 0)
      .SetInsets(kUseDefaultSpacing, kUseBigSpacing, kUseDefaultSpacing,
                 kUseDefaultSpacing)
      .Add(std::move(qtItem))
      .AddGlue(10);

  BLayoutBuilder::Group<>(this, BOrientation::Vertical, 0)
      .SetInsets(kUseDefaultSpacing, 0, kUseDefaultSpacing, kUseDefaultSpacing)
      .AddGroup(BOrientation::Horizontal)
      .AddGroup(BOrientation::Vertical, 0)
      .Add(std::move(accountLabel))
      .Add(std::move(accountScroller), 2)
      .AddStrut(kUseDefaultSpacing)
      .Add(std::move(filterBox))
      .AddStrut(kUseDefaultSpacing)
      .Add(std::move(qtBox))
      .End()
      .AddGroup(BOrientation::Vertical, 0)
      .Add(std::move(transactionLabel))
      .Add(std::move(transactionView))
      .Add(std::move(checkView))
      .End()
      .End();
}

RegisterView::~RegisterView() {
  for (int32 i = 0; i < gDatabase.CountAccounts(); i++) {
    Account* acc = gDatabase.AccountAt(i);
    acc->RemoveObserver(this);
  }
  gDatabase.RemoveObserver(fCheckView);
  gDatabase.RemoveObserver(fTransactionView);
  gDatabase.RemoveObserver(this);
}

void RegisterView::AttachedToWindow() {
  fAccountView->SetTarget(this);
  fFilterView->SetMessenger(BMessenger(this));
  SetNotifyTarget(this);

  if (fSelectedAcc > fAccountView->CountItems() || fSelectedAcc < 0) {
    fSelectedAcc = 0;
  }

  fAccountView->Select(fSelectedAcc);

  fCheckView->MakeFocus(true);
}

void RegisterView::MessageReceived(BMessage* msg) {
  if (DispatchNotification(msg)) {
    return;
  }

  switch (msg->what) {
    case M_SELECT_ACCOUNT: {
      if (fAccountView->CurrentSelection() < 0) {
        break;
      }
      gDatabase.SetCurrentAccount(fAccountView->CurrentSelection());
      fCheckView->SetFieldsEnabled(!gDatabase.CurrentAccount()->IsClosed());

      break;
    }
    case M_FILTER: {
      if (fFilterView->IsEmpty()) {
        fTransactionlabel->SetText(B_TRANSLATE("Transactions"));
      } else {
        fTransactionlabel->SetText(B_TRANSLATE("Transactions (filtered)"));
      }
      fTransactionView->MessageReceived(msg);
      break;
    }
    case M_SHOW_ACCOUNT_SETTINGS: {
      if (Window()) {
        (void)Window()->PostMessage(M_SHOW_ACCOUNT_SETTINGS);
      }
      break;
    }
    default: {
      BView::MessageReceived(msg);
      break;
    }
  }
}

void RegisterView::HandleNotify(const uint64& value, const BMessage* msg) {
  if (value & WATCH_ACCOUNT) {
    if (msg == NULL || !msg->HasPointer("item")) {
      return;
    }
    Account* acc =
        static_cast<Account*>(const_cast<void*>(msg->GetPointer("item", NULL)));
    if (acc == NULL) {
      return;
    }

    if (value & WATCH_CREATE) {
      fAccountView->AddItem(std::make_unique<AccountListItem>(acc));
      if (fAccountView->CountItems() == 1) {
        fAccountView->Select(0);
      }
      acc->AddObserver(this);
    } else if (value & WATCH_DELETE) {
      // NewGUI port: the account has left the database when the
      // notification arrives, so its item is found by the account
      // (Haiku: gDatabase.IndexOf(acc))
      for (int32 i = 0; i < fAccountView->CountItems(); i++) {
        AccountListItem* listitem = (AccountListItem*)fAccountView->ItemAt(i);
        if (listitem && listitem->GetAccount() == acc) {
          fAccountView->RemoveItem(i);
          break;
        }
      }
      fAccountView->Select(0);
    } else if (value & WATCH_CHANGE) {
      for (int32 i = 0; i < fAccountView->CountItems(); i++) {
        AccountListItem* listitem = (AccountListItem*)fAccountView->ItemAt(i);
        if (listitem && listitem->GetAccount() == acc) {
          fAccountView->InvalidateItem(i);
          break;
        }
      }
      fCheckView->SetFieldsEnabled(!acc->IsClosed());
    }
  } else if (value & WATCH_TRANSACTION) {
    if (value & WATCH_CREATE || value & WATCH_DELETE || value & WATCH_CHANGE) {
      fAccountView->Invalidate();
    }
  } else if (value & WATCH_LOCALE) {
    for (int32 i = 0; i < fAccountView->CountItems(); i++) {
      AccountListItem* listitem = (AccountListItem*)fAccountView->ItemAt(i);
      if (listitem) {
        fAccountView->InvalidateItem(i);
      }
    }
  }
}

void RegisterView::SelectAccount(const int32& index) {
  if (index < 0 || index > fAccountView->CountItems() - 1) {
    return;
  }

  fAccountView->Select(index);
}

void RegisterView::SetCheckFields(const TransactionData& data) {
  std::string amount;
  gCurrentLocale.CurrencyToString(data.Amount().AbsoluteValue(), amount);

  std::string date;
  gDefaultLocale.DateToString(GetCurrentDate(), date);

  fCheckView->SetFields(date.c_str(), data.Type().Type(), data.Payee(),
                        amount.c_str(), data.NameAt(0), data.MemoAt(0));

  BTextControl* dateBox = (BTextControl*)fCheckView->FindView("dateentry");
  dateBox->TextView()->MakeFocus(true);
}
