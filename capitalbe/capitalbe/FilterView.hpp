/*
 * Copyright 2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *	humdinger (Joachim Seemer)
 *	dospuntos (Johan Wagenheim)
 */
#ifndef FILTERVIEW_H
#define FILTERVIEW_H

#include <capitalbe/NumBox.hpp>

#include <ngui/Button.h>
#include <ngui/Menu.h>
#include <ngui/Messenger.h>
#include <ngui/TextControl.h>
#include <ngui/View.h>

// clang-format off
enum {
	M_FILTER_CHANGED = 'flch',
	M_CLEAR_FILTER = 'clar',
	M_START_FILTER = 'strt',
};
// clang-format on

class FilterView : public ngui::BView {
public:
	FilterView(const char* name, ngui::BViewFlags flags);
	~FilterView();

	void AttachedToWindow() override;
	void MessageReceived(ngui::BMessage* msg) override;

	void SetMessenger(ngui::BMessenger msgr) { fMessenger = std::move(msgr); }
	bool IsEmpty();

private:
	void _MakeEmpty();
	void _SendFilterMessage();

	ngui::BMenu* fPeriodMenu;
	ngui::BMenu* fCompareMenu;

	ngui::BTextControl* fPayee;
	ngui::BTextControl* fCategory;
	ngui::BTextControl* fMemo;
	NumBox* fAmount;

	ngui::BButton* fClear;
	ngui::BButton* fFilter;

	ngui::BMessenger fMessenger;
};


#endif	// FILTERVIEW_H
