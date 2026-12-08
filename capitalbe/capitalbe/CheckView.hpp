/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *	darkwyrm (Jon Yoder)
 */
#ifndef CHECKVIEW_H
#define CHECKVIEW_H

#include <ngui/Button.h>
#include <ngui/MessageFilter.h>
#include <ngui/Messenger.h>
#include <ngui/StringView.h>
#include <ngui/TextControl.h>
#include <ngui/View.h>

#include <time.h>

#include <capitalbe/Account.hpp>
#include <capitalbe/Help.hpp>
#include <capitalbe/Notifier.hpp>

// clang-format off
enum {
	M_DATE_CHANGED = 'dtch',
	M_PAYEE_CHANGED = 'pych',
	M_AMOUNT_CHANGED = 'amch',
	M_CATEGORY_CHANGED = 'ctch',
	M_MEMO_CHANGED = 'mmch'
};
// clang-format on

class CheckViewFilter;
class CategoryBox;
class CurrencyBox;
class DateBox;
class NavTextBox;
class PayeeBox;

class CheckView : public ngui::BView, public Observer {
public:
	CheckView(const char* name, ngui::BViewFlags flags);
	~CheckView();
	void AttachedToWindow() override;
	void AllAttached() override;
	void MessageReceived(ngui::BMessage* msg) override;
	void ClearAllFields();
	void SetFields(const char* date, const char* type, const char* payee, const char* amount,
		const char* category, const char* memo);

	void HandleNotify(const uint64& value, const ngui::BMessage* msg) override;
	void MakeEmpty();
	void MakeFocus(bool value = true) override;
	void FrameResized(float width, float height) override;
	void SetFieldsEnabled(bool enabled);

private:
	void _DoNextField();

	DateBox* fDate;
	PayeeBox* fPayee;
	CurrencyBox* fAmount;
	CategoryBox* fCategory;
	NavTextBox* fMemo;

	ngui::BButton* fEnter;
};

#endif	// CHECKVIEW_H
