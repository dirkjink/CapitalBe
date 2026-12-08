/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *	darkwyrm (Jon Yoder)
 *	humdinger (Joachim Seemer)
 */
#ifndef TRANSFERWINDOW_H
#define TRANSFERWINDOW_H

#include <capitalbe/Account.hpp>
#include <capitalbe/AccountListView.hpp>
#include <capitalbe/Fixed.hpp>

#include <ngui/Button.h>
#include <ngui/ListView.h>
#include <ngui/Message.h>
#include <ngui/Messenger.h>
#include <ngui/StringView.h>
#include <ngui/TextControl.h>
#include <ngui/View.h>
#include <ngui/Window.h>

#include <time.h>

#define M_CREATE_TRANSFER 'crtn'
#define M_EDIT_TRANSFER 'edtn'

class DateBox;
class CurrencyBox;


// NewGUI port: the window reports to a messenger (was a BHandler*), as it
// runs on its own thread.
class TransferWindow : public ngui::BWindow {
public:
	TransferWindow(ngui::BMessenger target);
	TransferWindow(ngui::BMessenger target, Account* src, Account* dest, const Fixed& amount);
	void MessageReceived(ngui::BMessage* msg) override;

	void SetMessage(ngui::BMessage msg);

private:
	friend class TransferFilter;

	void _InitObject(Account* src, Account* dest, const Fixed& amount);
	void _HandleOKButton();

	ngui::BTextControl* fMemo;
	DateBox* fDate;
	CurrencyBox* fAmount;

	ngui::BButton *fCancel, *fOK;

	ngui::BStringView *fFromLabel, *fToLabel;
	ngui::BListView *fSourceList, *fDestList;

	ngui::BMessenger fMessenger;
	ngui::BMessage fMessage;
};

#endif	// TRANSFERWINDOW_H
