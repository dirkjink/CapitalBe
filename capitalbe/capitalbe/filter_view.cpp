/*
 * Copyright 2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  humdinger (Joachim Seemer)
 *  dospuntos (Johan Wagenheim)
 */
#include <capitalbe/filter_view.hpp>

#include <capitalbe/account.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/main_window.hpp>
#include <capitalbe/num_box.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/register_view.hpp>
#include <capitalbe/transaction_data.hpp>

#include <libngui/Catalog.hpp>
#include <libngui/GridLayout.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/LayoutUtils.hpp>
#include <libngui/MenuField.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Size.hpp>

#include <algorithm>
#include <cstdlib>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

using namespace ngui;

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "FilterView"

namespace capitalbe_app {

FilterView::FilterView(const char* name, BViewFlags flags)
    : BView(name, flags | BViewFlag::FrameEvents) {
  auto period_menu = std::make_unique<BMenu>("timeperiod");
  period_menu_ = period_menu.get();
  // Important: keep the order according to filter_period_field in
  // RegisterView.h
  period_menu_->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("All transactions"),
      std::make_unique<BMessage>(m_filter_changed)));
  period_menu_->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("This month"), std::make_unique<BMessage>(m_filter_changed)));
  period_menu_->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Last month"), std::make_unique<BMessage>(m_filter_changed)));
  period_menu_->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("This quarter"),
      std::make_unique<BMessage>(m_filter_changed)));
  period_menu_->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Last quarter"),
      std::make_unique<BMessage>(m_filter_changed)));
  period_menu_->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("This year"), std::make_unique<BMessage>(m_filter_changed)));
  period_menu_->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Last year"), std::make_unique<BMessage>(m_filter_changed)));

  period_menu_->SetLabelFromMarked(true);
  period_menu_->SetRadioMode(true);
  period_menu_->ItemAt(0)->SetMarked(true);

  auto period_field = std::make_unique<BMenuField>(
      "periodfield", B_TRANSLATE("Period:"), std::move(period_menu));

  float maxwidth = 0;
  for (int32 i = 0; i < period_menu_->CountItems(); i++) {
    BMenuItem* item = period_menu_->ItemAt(i);
    const float labelwidth = StringWidth(item->Label());
    maxwidth = std::max(labelwidth, maxwidth);
  }
  maxwidth += StringWidth("XXXXXXX");

  std::string label(B_TRANSLATE_CONTEXT("Payee", "CommonTerms"));
  label += ":";
  auto payee = std::make_unique<BTextControl>(
      "payee", label, "", std::make_unique<BMessage>(m_filter_changed));
  payee_ = payee.get();

  label = B_TRANSLATE_CONTEXT("Category", "CommonTerms");
  label += ":";
  auto category = std::make_unique<BTextControl>(
      "category", label, "", std::make_unique<BMessage>(m_filter_changed));
  category_ = category.get();

  label = B_TRANSLATE_CONTEXT("Memo", "CommonTerms");
  label += ":";
  auto memo = std::make_unique<BTextControl>(
      "memo", label, "", std::make_unique<BMessage>(m_filter_changed));
  memo_ = memo.get();

  auto compare_menu = std::make_unique<BMenu>("");
  compare_menu_ = compare_menu.get();
  compare_menu_->AddItem(std::make_unique<BMenuItem>(
      "≦", std::make_unique<BMessage>(m_filter_changed)));
  compare_menu_->AddItem(std::make_unique<BMenuItem>(
      "＝", std::make_unique<BMessage>(m_filter_changed)));
  compare_menu_->AddItem(std::make_unique<BMenuItem>(
      "≧", std::make_unique<BMessage>(m_filter_changed)));

  compare_menu_->SetLabelFromMarked(true);
  compare_menu_->SetRadioMode(true);
  compare_menu_->ItemAt(0)->SetMarked(true);

  auto compare_field =
      std::make_unique<BMenuField>("compareField", "", std::move(compare_menu));
  compare_field->SetExplicitSize(
      gfx::Size{.w = StringWidth("≦") * 2, .h = kSizeUnset});

  label = B_TRANSLATE_CONTEXT("Amount", "CommonTerms");
  label += ":";
  auto amount =
      std::make_unique<NumBox>("amount", label.c_str(), nullptr,
                               std::make_unique<BMessage>(m_filter_changed));
  amount_ = amount.get();
  amount_->use_tab_filtering(false);
  amount_->allow_negatives(false);

  auto clear =
      std::make_unique<BButton>("clearbutton", B_TRANSLATE("Clear"),
                                std::make_unique<BMessage>(m_clear_filter));
  clear_ = clear.get();
  auto filter =
      std::make_unique<BButton>("startbutton", B_TRANSLATE("Filter"),
                                std::make_unique<BMessage>(m_start_filter));
  filter_ = filter.get();

  // NewGUI port: the layout item of the amount's text view takes the
  // control (TakeView()), as only that item is in the layout
  auto amount_item = amount_->CreateTextViewLayoutItem();
  std::ignore = amount_item->TakeView(std::move(amount));

  auto amount_widget =
      std::make_unique<BView>("amountWidget", BViewFlag::WillDraw);
  BLayoutBuilder::Group<>(amount_widget.get(), BOrientation::Horizontal, -2)
      .Add(std::move(compare_field))
      .Add(std::move(amount_item));

  BGridLayout* filter_grid = nullptr;
  BLayoutBuilder::Group<>(this, BOrientation::Vertical, 0)
      .SetInsets(0)
      .AddGrid(0.0F, kUseSmallSpacing)
      .GetLayout(&filter_grid)
      .AddMenuField(std::move(period_field), 0, 0)
      .AddTextControl(std::move(payee), 0, 1)
      .AddTextControl(std::move(category), 0, 2)
      .AddTextControl(std::move(memo), 0, 3)
      .Add(std::make_unique<BStringView>("amountlabel", label), 0, 4)
      .Add(std::move(amount_widget), 1, 4)
      .End()
      .AddStrut(kUseBigSpacing)
      .AddGroup(BOrientation::Horizontal)
      .Add(std::move(clear))
      .Add(std::move(filter))
      .End();

  filter_grid->SetMinColumnWidth(1, maxwidth);
}

void FilterView::AttachedToWindow() {
  period_menu_->SetTargetForItems(this);
  compare_menu_->SetTargetForItems(this);
  payee_->SetTarget(this);
  category_->SetTarget(this);
  memo_->SetTarget(this);
  amount_->SetTarget(this);
  clear_->SetTarget(this);
  filter_->SetTarget(this);
}

void FilterView::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case m_set_filter: {
      Account* acc = database().current_account();
      if (acc == nullptr) {
        break;
      }
      TransactionData data;
      database().get_transaction(acc->current_transaction(), acc->get_id(),
                                 data);

      std::string amount;
      current_locale().currency_to_string(data.amount().absolute_value(),
                                          amount);
      payee_->SetText(data.payee());
      category_->SetText(data.name_at(0));
      memo_->SetText(data.memo_at(0));
      compare_menu_->ItemAt(1)->SetMarked(true);
      amount_->SetText(amount);

      payee_->MakeFocus(true);
      payee_->TextView()->SelectAll();
      send_filter_message();

      break;
    }
    case m_clear_filter: {
      make_empty();
      [[fallthrough]];
    }
    case m_start_filter:
    case m_filter_changed: {
      send_filter_message();
      break;
    }
    default: {
      BView::MessageReceived(msg);
    }
  }
}

void FilterView::make_empty() {
  period_menu_->ItemAt(0)->SetMarked(true);
  payee_->SetText("");
  category_->SetText("");
  memo_->SetText("");
  compare_menu_->ItemAt(0)->SetMarked(true);
  amount_->SetText("");
}

bool FilterView::is_empty() {
  return period_menu_->FindMarkedIndex() == 0 && payee_->Text().empty() &&
         category_->Text().empty() && memo_->Text().empty() &&
         compare_menu_->FindMarkedIndex() == 0 && amount_->Text().empty();
}

void FilterView::send_filter_message() {
  BMessage filter_msg(m_filter);
  std::ignore = filter_msg.AddString("payee", payee_->Text());
  std::ignore = filter_msg.AddString("category", category_->Text());
  std::ignore = filter_msg.AddString("memo", memo_->Text());
  std::ignore = filter_msg.AddString("amount", amount_->Text());
  std::ignore =
      filter_msg.AddInt32("moreless", compare_menu_->FindMarkedIndex());
  std::ignore = filter_msg.AddInt32("period", period_menu_->FindMarkedIndex());

  std::ignore = messenger_.SendMessage(filter_msg);
}

}  // namespace capitalbe_app
