/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  humdinger (Joachim Seemer)
 *  raefaldhia (Raefaldhi Amartya Junior)
 */
#pragma once

#include <ngui/Button.h>
#include <ngui/CheckBox.h>
#include <ngui/ListView.h>
#include <ngui/Messenger.h>
#include <ngui/ScrollView.h>
#include <ngui/StringView.h>
#include <ngui/TextControl.h>
#include <ngui/View.h>

#include <memory>

#include <capitalbe/category_button.hpp>
#include <capitalbe/fixed.hpp>
#include <capitalbe/notifier.hpp>
#include <capitalbe/transaction_data.hpp>

enum {
  M_ADD_SPLIT = 'mads',
  M_REMOVE_SPLIT,
  M_ENTER_TRANSACTION = 'metr',
  M_EXPANDER_CHANGED,
  M_SELECT_SPLIT,
  M_SPLIT_CATEGORY_CHANGED,
  M_SPLIT_AMOUNT_CHANGED,
  M_SPLIT_MEMO_CHANGED,
  M_EDIT_KEY,
  M_NEXT_SPLIT,
  M_PREVIOUS_SPLIT,
  M_SHOW_CALENDER,
  M_SET_DATE
};

class SplitViewFilter;
class Category;
class DateBox;
class PayeeBox;
class CurrencyBox;
class CategoryBox;
class NavTextBox;
class HelpButton;
class SplitTotalView;

class SplitView : public ngui::BView, public Observer {
 public:
  SplitView(const char* name, const TransactionData& trans,
            const ngui::BViewFlags& flags);
  ~SplitView();

  void AttachedToWindow() override;
  void AllAttached() override;
  void DetachedFromWindow() override;
  void MessageReceived(ngui::BMessage* msg) override;

  void SetFields(const char* date, const char* type, const char* payee,
                 const char* amount, const char* category, const char* memo);

  void HandleNotify(const uint64& value, const ngui::BMessage* msg) override;
  void MakeEmpty();
  void MakeFocus(bool value = true) override;
  void FrameResized(float width, float height) override;

  bool IsSplitHidden() const { return fSplitContainer->IsHidden(); }
  void ToggleSplit();

 private:
  friend SplitViewFilter;
  bool _ValidateAllFields();
  //  bool ValidateDateField();
  //  bool ValidateAmountField();
  bool _ValidateSplitAmountField();
  //  bool ValidateCategoryField();
  bool _ValidateSplitItems();
  Fixed _CalculateTotal();
  std::unique_ptr<Category> _MakeCategory();

  DateBox* fDate;
  PayeeBox* fPayee;
  CurrencyBox* fAmount;
  CategoryBox* fCategory;
  CategoryButton* fCategoryButton;
  NavTextBox* fMemo;
  // NewGUI port: the window owns the filter while the view is attached
  SplitViewFilter* fKeyFilter;
  ngui::BMessenger fMessenger;
  ngui::BButton* fEnter;

  ngui::BCheckBox* fSplit;

  ngui::BView* fSplitContainer;
  CategoryBox* fSplitCategory;
  ngui::BTextControl *fSplitAmount, *fSplitMemo;
  ngui::BListView* fSplitItems;
  ngui::BScrollView* fSplitScroller;
  ngui::BButton *fAddSplit, *fRemoveSplit;
  SplitTotalView* fSplitTotal;
  ngui::BCheckBox* fReconciled;

  time_t fCurrentDate;
  bool fStartExpanded;
  TransactionData fTransaction;
};
