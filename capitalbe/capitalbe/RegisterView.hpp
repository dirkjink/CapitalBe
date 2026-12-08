/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *	darkwyrm (Jon Yoder)
 *	dospuntos (Johan Wagenheim)
 *	humdinger (Joachim Seemer)
 *	raefaldhia (Raefaldhi Amartya Junior)
 */
#ifndef REGSITERVIEW_H
#define REGSITERVIEW_H

#include <ngui/Box.h>
#include <ngui/ListView.h>
#include <ngui/ScrollView.h>
#include <ngui/StringView.h>
#include <ngui/View.h>

#include <capitalbe/AccountListView.hpp>
#include <capitalbe/Notifier.hpp>
#include <capitalbe/TransactionView.hpp>

class CheckView;
class FilterView;

// clang-format off
enum {
	M_SHOW_ACCOUNT_SETTINGS = 'acst',
	M_SELECT_ACCOUNT = 'slac',
	M_SELECT_CURRENT = 'slcu',
};

typedef enum {
	ALL_TRANSACTIONS = 0,
	THIS_MONTH,
	LAST_MONTH,
	THIS_QUARTER,
	LAST_QUARTER,
	THIS_YEAR,
	LAST_YEAR
} filter_period_field;
// clang-format on

class RegisterView : public ngui::BView, public Observer {
public:
	RegisterView(const char* name, int32 select);
	~RegisterView();

	void AttachedToWindow() override;
	void MessageReceived(ngui::BMessage* msg) override;

	void HandleNotify(const uint64& value, const ngui::BMessage* msg) override;
	void SelectAccount(const int32& index);
	void SetCheckFields(const TransactionData& data);

	bool SelectNextTransaction() { return fTransactionView->SelectNext(); }
	bool SelectPreviousTransaction() { return fTransactionView->SelectPrevious(); }
	bool SelectFirstTransaction() { return fTransactionView->SelectFirst(); }
	bool SelectLastTransaction() { return fTransactionView->SelectLast(); }

private:
	CheckView* fCheckView;
	AccountList* fAccountView;
	FilterView* fFilterView;
	ngui::BScrollView* fAccountScroller;
	ngui::BStringView* fTransactionlabel;
	TransactionView* fTransactionView;
	int32 fSelectedAcc;
};

#endif	// REGSITERVIEW_H
