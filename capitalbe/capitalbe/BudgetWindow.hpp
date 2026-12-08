/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *	darkwyrm (Jon Yoder)
 *	dospuntos (Johan Wagenheim)
 */
#ifndef BUDGETWIN_H
#define BUDGETWIN_H

#include <ngui/Box.h>
#include <ngui/Button.h>
#include <ngui/ColumnListView.h>
#include <ngui/MenuBar.h>
#include <ngui/RadioButton.h>
#include <ngui/StringView.h>
#include <ngui/Window.h>
#include <time.h>

#include <memory>
#include <string>

#include <capitalbe/Budget.hpp>
#include <capitalbe/ReportGrid.hpp>

class CurrencyBox;

class BudgetWindow : public ngui::BWindow {
public:
	BudgetWindow(const ngui::gfx::Rect& frame);
	~BudgetWindow();
	void MessageReceived(ngui::BMessage* msg) override;

private:
	void _BuildStatsAndEditor();
	void _BuildBudgetSummary();
	void _BuildCategoryList();

	void _RefreshCategories();
	void _RefreshBudgetSummary();
	void _RefreshBudgetGrid();

	void _GenerateBudget(const bool& zero);
	void _CalcStats(const char* cat, Fixed& high, Fixed& low, Fixed& avg);
	void _HandleCategorySelection();
	void _SetPeriod(const BudgetPeriod& period);

	// NewGUI port: the views are made by the _Build methods and owned here
	// until the constructor puts them into the layout
	std::unique_ptr<ngui::BMenuBar> fBarOwner;
	std::unique_ptr<ngui::BColumnListView> fCategoryListOwner, fBudgetSummaryOwner, fCatStatOwner;
	std::unique_ptr<ngui::BBox> fCatBoxOwner;
	std::unique_ptr<ngui::BView> fAmountLabelOwner, fAmountBoxOwner, fMonthlyOwner, fWeeklyOwner,
		fQuarterlyOwner, fAnnuallyOwner;

	ngui::BMenuBar* fBar;

	ngui::BColumnListView* fCategoryList;
	ngui::BRow *fIncomeRow, *fExpensesRow;

	ngui::BColumnListView* fBudgetSummary;
	ngui::BRow *fSummaryIncomeRow, *fSummaryExpensesRow, *fSummaryTotalRow;

	ngui::BBox* fCatBox;
	CurrencyBox* fAmountBox;
	ngui::BStringView* fAmountLabel;
	ngui::BRadioButton *fMonthly, *fWeekly, *fQuarterly, *fAnnually;

	ngui::BColumnListView* fCatStat;
	ngui::BRow *fStatAverageRow, *fStatHighestRow, *fStatLowestRow;

	ReportGrid fIncomeGrid, fExpensesGrid;
	std::string fDecimalSymbol;
};

#endif	// BUDGETWIN_H
