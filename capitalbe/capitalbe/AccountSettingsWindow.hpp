/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *	darkwyrm (Jon Yoder)
 *	humdinger (Joachim Seemer)
 */
#ifndef NEW_ACCOUNT_WINDOW_H
#define NEW_ACCOUNT_WINDOW_H

#include <ngui/Button.h>
#include <ngui/CheckBox.h>
#include <ngui/View.h>
#include <ngui/Window.h>

#include <capitalbe/CurrencyBox.hpp>
#include <capitalbe/DateBox.hpp>
#include <capitalbe/Fixed.hpp>
#include <capitalbe/TransactionData.hpp>

class AutoTextControl;
class CurrencyPrefView;
class Account;

class AccountSettingsWindow : public ngui::BWindow {
public:
	AccountSettingsWindow(Account* name);
	void MessageReceived(ngui::BMessage* msg) override;

private:
	friend class NewAccountFilter;

	bool _GetOpeningTransaction();
	void _UpdateStates();

	bool fOpeningTransactionExists;
	AutoTextControl* fAccountName;
	DateBox* fOpeningDate;
	CurrencyBox* fOpeningAmount;
	ngui::BButton* fNegativeButton;
	ngui::BButton* fOK;
	CurrencyPrefView* fPrefView;
	Account* fAccount;
	TransactionData fOpeningTransaction;
	ngui::BCheckBox* fUseDefault;
};

#endif	// NEW_ACCOUNT_WINDOW_H
