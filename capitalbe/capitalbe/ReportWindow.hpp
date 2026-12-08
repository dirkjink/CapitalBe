/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *	darkwyrm (Jon Yoder)
 *	waddlesplash (Augustin Cavalier)
 */
#ifndef REPORTWINDOW_H
#define REPORTWINDOW_H

#include <capitalbe/Account.hpp>
#include <capitalbe/Notifier.hpp>

#include <ngui/ColumnListView.h>
#include <ngui/Font.h>
#include <ngui/ListItem.h>
#include <ngui/ListView.h>
#include <ngui/Menu.h>
#include <ngui/MenuField.h>
#include <ngui/MenuItem.h>
#include <ngui/ScrollView.h>
#include <ngui/StringItem.h>
#include <ngui/TextControl.h>
#include <ngui/Window.h>

#include <string>

#include <time.h>

class StickyDrawButton;
class DateBox;

// This is ordered from smallest interval to largest for a reason. :^)
// Note that if this is changed, you need to also change the BUDGET_ enum in
// Budget.h. The BudgetReport code depends on them having the same values
// clang-format off
enum {
	SUBTOTAL_WEEK = 0,
	SUBTOTAL_MONTH,
	SUBTOTAL_QUARTER,
	SUBTOTAL_YEAR,
	SUBTOTAL_NONE
};

enum {
	REPORT_CASH_FLOW = 0,
	REPORT_NET_WORTH,
	REPORT_TRANSACTIONS,
	REPORT_BUDGET
};
// clang-format on

// NewGUI port: FrameResized() and _FixGridScrollbar() are gone. They set the
// scroll ranges of the category list and the grid by hand; NewGUI's
// BListView (with frame events) and BColumnListView keep their scroll bars
// right themselves.
class ReportWindow : public ngui::BWindow, public Observer {
public:
	ReportWindow(ngui::gfx::Rect frame);

	void MessageReceived(ngui::BMessage* msg) override;
	bool QuitRequested() override;

	void HandleNotify(const uint64& value, const ngui::BMessage* msg) override;

private:
	void _AddAccount(Account* acc);
	ngui::BRow* _AddRow();
	void _RenderReport();

	void _ComputeCashFlow();
	void _ComputeNetWorth();
	void _ComputeTransactions();
	void _ComputeBudget();

	void _CalcCategoryString();

	ngui::BMenuField* fReportField;
	ngui::BMenuField* fSubtotalField;
	ngui::BListView* fAccountList;
	ngui::BListView* fCategoryList;
	ngui::BColumnListView* fGridView;
	ngui::BView* fGraphView;
	ngui::BScrollView* fCategoryScroller;
	DateBox *fStartDateBox, *fEndDateBox;
	StickyDrawButton* fGraphButton;

	uint8 fSubtotalMode;
	uint8 fReportMode;
	time_t fStartDate, fEndDate;

	ngui::BFont fTitleFont, fHeaderFont;
	std::string fAccountString, fCategoryString;
};

class AccountItem : public ngui::BStringItem {
public:
	AccountItem(Account* acc)
		: ngui::BStringItem("")
	{
		if (acc)
			SetText(acc->Name());
		account = acc;
	}

	Account* account;
};


#endif	// REPORTWINDOW_H
