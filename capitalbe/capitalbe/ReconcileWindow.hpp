/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *	darkwyrm (Jon Yoder)
 *	dospuntos (Johan Wagenheim)
 *	humdinger (Joachim Seemer)
 */
#ifndef RECONCILEWINDOW_H
#define RECONCILEWINDOW_H

#include <ngui/Button.h>
#include <ngui/ListItem.h>
#include <ngui/ListView.h>
#include <ngui/Message.h>
#include <ngui/ScrollView.h>
#include <ngui/StringView.h>
#include <ngui/TextControl.h>
#include <ngui/View.h>
#include <ngui/Window.h>

#include <memory>

#include <capitalbe/Account.hpp>
#include <capitalbe/Help.hpp>
#include <capitalbe/Notifier.hpp>

class DateBox;
class CurrencyBox;
class ReconcileItem;

void _AddReconcileItems(const TransactionData& data, void* recwin);

class ReconcileWindow : public ngui::BWindow, public Observer {
public:
	ReconcileWindow(const ngui::gfx::Rect frame, Account* account);
	~ReconcileWindow();

	void MessageReceived(ngui::BMessage* msg) override;

	void HandleNotify(const uint64& value, const ngui::BMessage* msg) override;
	bool QuitRequested() override;

private:
	friend class _ReconcileFilter;
	friend void _AddReconcileItems(const TransactionData& data, void* ptr);

	void _ApplyChargesAndInterest();
	bool _AutoReconcile();
	ReconcileItem* _FindItemForID(ngui::BListView* target, const uint32& id);
	void _InsertTransactionItem(ngui::BListView* target, std::unique_ptr<ReconcileItem> item);

	Account* fAccount;

	ngui::BListView *fDepositList, *fChargeList;
	CurrencyBox *fOpening, *fClosing, *fCharges, *fInterest;
	DateBox* fDate;
	ngui::BButton *fReset, *fReconcile, *fCancel, *fAutoReconcile;

	// fTotal is the sum of all of the deposits, checks, and charges
	// The way to tell if we are done is if fDifference + fTotal == 0
	Fixed fDepositTotal, fChargeTotal, fDifference, fTotal;
	ngui::BStringView *fDepLabel, *fChargeLabel, *fTotalLabel, *fDateLabel, *fChargesLabel;
	ngui::BScrollView *fDepScroll, *fChargeScroll;

	HelpButton* fHelpButton;

	float fDateMultiplier, fOpeningMultiplier, fClosingMultiplier;
	time_t fCurrentDate;
};

#endif	// RECONCILEWINDOW_H
