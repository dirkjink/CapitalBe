/*
 * Copyright 2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *	humdinger (Joachim Seemer)
 */
#ifndef ACCOUNTLISTITEM_H
#define ACCOUNTLISTITEM_H

#include <capitalbe/PortSupport.hpp>

#include <ngui/ListItem.h>
#include <ngui/ListView.h>
#include <ngui/Messenger.h>
#include <ngui/PopUpMenu.h>

class Account;


class AccountList : public ngui::BListView {
public:
	AccountList();
	~AccountList();

	virtual void MessageReceived(ngui::BMessage* message) override;
	void MouseDown(ngui::gfx::Point position) override;

private:
	void _ShowPopUpMenu(ngui::gfx::Point screen);
	bool fShowingPopUpMenu;
};


class AccountContext : public ngui::BPopUpMenu {
public:
	AccountContext(const char* name, ngui::BMessenger target);
	virtual ~AccountContext();

private:
	ngui::BMessenger fTarget;
};


class AccountListItem : public ngui::BListItem {
public:
	AccountListItem(Account* acc);
	void SetEnabled(bool enabled) override;

	bool IsEnabled() const { return fEnabled; }

	void DrawItem(ngui::BView* owner, ngui::DrawContext& context, ngui::gfx::Rect frame,
		const ngui::gfx::Color& textColor, bool complete = false) override;
	void Update(ngui::BView* owner, const ngui::TextSystem& text, const ngui::BFont* font) override;

	Account* GetAccount() const { return fAccount; }

private:
	Account* fAccount;
	bool fEnabled;
};

#endif	// ACCOUNTLISTITEM_H
