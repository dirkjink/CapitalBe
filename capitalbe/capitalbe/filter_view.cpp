/*
 * Copyright 2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  humdinger (Joachim Seemer)
 *  dospuntos (Johan Wagenheim)
 */
#include <ngui/Catalog.h>
#include <ngui/ControlLook.h>
#include <ngui/GridLayout.h>
#include <ngui/LayoutBuilder.h>
#include <ngui/MenuField.h>
#include <ngui/MenuItem.h>
#include <ngui/Messenger.h>
#include <ngui/StringView.h>
#include <ngui/TextView.h>
#include <ngui/Window.h>

#include <algorithm>
#include <memory>
#include <string>

#include <stdlib.h>

#include <capitalbe/filter_view.hpp>
#include <capitalbe/main_window.hpp>
#include <capitalbe/register_view.hpp>

using namespace ngui;

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "FilterView"

FilterView::FilterView(const char* name, BViewFlags flags)
    : BView(name, flags | BViewFlag::FrameEvents) {
  auto periodMenu = std::make_unique<BMenu>("timeperiod");
  fPeriodMenu = periodMenu.get();
  // Important: keep the order according to filter_period_field in
  // RegisterView.h
  fPeriodMenu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("All transactions"),
      std::make_unique<BMessage>(M_FILTER_CHANGED)));
  fPeriodMenu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("This month"), std::make_unique<BMessage>(M_FILTER_CHANGED)));
  fPeriodMenu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Last month"), std::make_unique<BMessage>(M_FILTER_CHANGED)));
  fPeriodMenu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("This quarter"),
      std::make_unique<BMessage>(M_FILTER_CHANGED)));
  fPeriodMenu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Last quarter"),
      std::make_unique<BMessage>(M_FILTER_CHANGED)));
  fPeriodMenu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("This year"), std::make_unique<BMessage>(M_FILTER_CHANGED)));
  fPeriodMenu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Last year"), std::make_unique<BMessage>(M_FILTER_CHANGED)));

  fPeriodMenu->SetLabelFromMarked(true);
  fPeriodMenu->SetRadioMode(true);
  fPeriodMenu->ItemAt(0)->SetMarked(true);

  auto periodField = std::make_unique<BMenuField>(
      "periodfield", B_TRANSLATE("Period:"), std::move(periodMenu));

  float maxwidth = 0;
  for (int32 i = 0; i < fPeriodMenu->CountItems(); i++) {
    BMenuItem* item = fPeriodMenu->ItemAt(i);
    float labelwidth = StringWidth(item->Label());
    maxwidth = std::max(labelwidth, maxwidth);
  }
  maxwidth += StringWidth("XXXXXXX");

  std::string label(B_TRANSLATE_CONTEXT("Payee", "CommonTerms"));
  label += ":";
  auto payee = std::make_unique<BTextControl>(
      "payee", label, "", std::make_unique<BMessage>(M_FILTER_CHANGED));
  fPayee = payee.get();

  label = B_TRANSLATE_CONTEXT("Category", "CommonTerms");
  label += ":";
  auto category = std::make_unique<BTextControl>(
      "category", label, "", std::make_unique<BMessage>(M_FILTER_CHANGED));
  fCategory = category.get();

  label = B_TRANSLATE_CONTEXT("Memo", "CommonTerms");
  label += ":";
  auto memo = std::make_unique<BTextControl>(
      "memo", label, "", std::make_unique<BMessage>(M_FILTER_CHANGED));
  fMemo = memo.get();

  auto compareMenu = std::make_unique<BMenu>("");
  fCompareMenu = compareMenu.get();
  fCompareMenu->AddItem(std::make_unique<BMenuItem>(
      "≦", std::make_unique<BMessage>(M_FILTER_CHANGED)));
  fCompareMenu->AddItem(std::make_unique<BMenuItem>(
      "＝", std::make_unique<BMessage>(M_FILTER_CHANGED)));
  fCompareMenu->AddItem(std::make_unique<BMenuItem>(
      "≧", std::make_unique<BMessage>(M_FILTER_CHANGED)));

  fCompareMenu->SetLabelFromMarked(true);
  fCompareMenu->SetRadioMode(true);
  fCompareMenu->ItemAt(0)->SetMarked(true);

  auto compareField =
      std::make_unique<BMenuField>("compareField", "", std::move(compareMenu));
  compareField->SetExplicitSize(gfx::Size{StringWidth("≦") * 2, kSizeUnset});

  label = B_TRANSLATE_CONTEXT("Amount", "CommonTerms");
  label += ":";
  auto amount =
      std::make_unique<NumBox>("amount", label.c_str(), nullptr,
                               std::make_unique<BMessage>(M_FILTER_CHANGED));
  fAmount = amount.get();
  fAmount->UseTabFiltering(false);
  fAmount->AllowNegatives(false);

  auto clear =
      std::make_unique<BButton>("clearbutton", B_TRANSLATE("Clear"),
                                std::make_unique<BMessage>(M_CLEAR_FILTER));
  fClear = clear.get();
  auto filter =
      std::make_unique<BButton>("startbutton", B_TRANSLATE("Filter"),
                                std::make_unique<BMessage>(M_START_FILTER));
  fFilter = filter.get();

  // NewGUI port: the layout item of the amount's text view takes the
  // control (TakeView()), as only that item is in the layout
  auto amountItem = fAmount->CreateTextViewLayoutItem();
  (void)amountItem->TakeView(std::move(amount));

  auto amountWidget =
      std::make_unique<BView>("amountWidget", BViewFlag::WillDraw);
  BLayoutBuilder::Group<>(amountWidget.get(), BOrientation::Horizontal, -2)
      .Add(std::move(compareField))
      .Add(std::move(amountItem));

  BGridLayout* filterGrid = NULL;
  BLayoutBuilder::Group<>(this, BOrientation::Vertical, 0)
      .SetInsets(0)
      .AddGrid(0.0f, kUseSmallSpacing)
      .GetLayout(&filterGrid)
      .AddMenuField(std::move(periodField), 0, 0)
      .AddTextControl(std::move(payee), 0, 1)
      .AddTextControl(std::move(category), 0, 2)
      .AddTextControl(std::move(memo), 0, 3)
      .Add(std::make_unique<BStringView>("amountlabel", label), 0, 4)
      .Add(std::move(amountWidget), 1, 4)
      .End()
      .AddStrut(kUseBigSpacing)
      .AddGroup(BOrientation::Horizontal)
      .Add(std::move(clear))
      .Add(std::move(filter))
      .End();

  filterGrid->SetMinColumnWidth(1, maxwidth);
}

FilterView::~FilterView() {}

void FilterView::AttachedToWindow() {
  fPeriodMenu->SetTargetForItems(this);
  fCompareMenu->SetTargetForItems(this);
  fPayee->SetTarget(this);
  fCategory->SetTarget(this);
  fMemo->SetTarget(this);
  fAmount->SetTarget(this);
  fClear->SetTarget(this);
  fFilter->SetTarget(this);
}

void FilterView::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case M_SET_FILTER: {
      Account* acc = gDatabase.CurrentAccount();
      if (acc == NULL) {
        break;
      }
      TransactionData data;
      gDatabase.GetTransaction(acc->CurrentTransaction(), acc->GetID(), data);

      std::string amount;
      gCurrentLocale.CurrencyToString(data.Amount().AbsoluteValue(), amount);
      fPayee->SetText(data.Payee());
      fCategory->SetText(data.NameAt(0));
      fMemo->SetText(data.MemoAt(0));
      fCompareMenu->ItemAt(1)->SetMarked(true);
      fAmount->SetText(amount);

      fPayee->MakeFocus(true);
      fPayee->TextView()->SelectAll();
      _SendFilterMessage();

      break;
    }
    case M_CLEAR_FILTER: {
      _MakeEmpty();
      [[fallthrough]];
    }
    case M_START_FILTER:
    case M_FILTER_CHANGED: {
      _SendFilterMessage();
      break;
    }
    default: {
      BView::MessageReceived(msg);
    }
  }
}

void FilterView::_MakeEmpty() {
  fPeriodMenu->ItemAt(0)->SetMarked(true);
  fPayee->SetText("");
  fCategory->SetText("");
  fMemo->SetText("");
  fCompareMenu->ItemAt(0)->SetMarked(true);
  fAmount->SetText("");
}

bool FilterView::IsEmpty() {
  return fPeriodMenu->FindMarkedIndex() == 0 && fPayee->Text().empty() &&
         fCategory->Text().empty() && fMemo->Text().empty() &&
         fCompareMenu->FindMarkedIndex() == 0 && fAmount->Text().empty();
}

void FilterView::_SendFilterMessage() {
  BMessage filterMsg(M_FILTER);
  (void)filterMsg.AddString("payee", fPayee->Text());
  (void)filterMsg.AddString("category", fCategory->Text());
  (void)filterMsg.AddString("memo", fMemo->Text());
  (void)filterMsg.AddString("amount", fAmount->Text());
  (void)filterMsg.AddInt32("moreless", fCompareMenu->FindMarkedIndex());
  (void)filterMsg.AddInt32("period", fPeriodMenu->FindMarkedIndex());

  (void)fMessenger.SendMessage(filterMsg);
}
