/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  dospuntos (Johan Wagenheim)
 *  humdinger (Joachim Seemer)
 *  raefaldhia (Raefaldhi Amartya Junior)
 */
#pragma once

#include <ngui/ListView.h>
#include <ngui/Messenger.h>
#include <ngui/PopUpMenu.h>
#include <ngui/ScrollView.h>
#include <ngui/StringView.h>
#include <ngui/View.h>

#include <string>

#include <capitalbe/account.hpp>
#include <capitalbe/notifier.hpp>
#include <capitalbe/transaction_data.hpp>

#define M_TRANSACTION_SELECTED 'trsl'
#define M_TRANSACTION_INVOKED 'trin'

class TransactionItem;

class TransactionList : public ngui::BListView {
 public:
  TransactionList();
  ~TransactionList();

  virtual void MessageReceived(ngui::BMessage* message) override;
  void MouseDown(ngui::gfx::Point position) override;

 private:
  void _ShowPopUpMenu(ngui::gfx::Point screen);
  bool fShowingPopUpMenu;
};

class TransactionContext : public ngui::BPopUpMenu {
 public:
  TransactionContext(const char* name, ngui::BMessenger target);
  virtual ~TransactionContext();

 private:
  ngui::BMessenger fTarget;
};

class TransactionView : public ngui::BView, public Observer {
 public:
  TransactionView();
  ~TransactionView();

  void AttachedToWindow() override;
  void DetachedFromWindow() override;

  void SetAccount(Account* acc, ngui::BMessage* msg = NULL);
  TransactionItem* AddTransaction(const TransactionData& trans,
                                  const int32& index = -1);
  void DeleteTransaction(const int32& index);
  void EditTransaction();

  void Draw(ngui::DrawContext& context) override;
  void MessageReceived(ngui::BMessage* message) override;

  void HandleNotify(const uint64& value, const ngui::BMessage* msg) override;
  void FrameResized(float width, float height) override;

  bool SelectNext();
  bool SelectPrevious();
  bool SelectFirst();
  bool SelectLast();

 private:
  int32 _FindItemForID(const uint32& id);
  int32 _FindIndexForDate(const time_t& time, const char* payee);
  void _CalculatePeriod(int32 period, time_t& start, time_t& end);
  std::string _GenerateQueryCommand(int32 accountID,
                                    ngui::BMessage* message = NULL);

  // NewGUI port: the list owns its items; the original's second, owning
  // list of them (fItemList) is gone
  TransactionList* fListView;
  ngui::BScrollView* fScrollView;
};
