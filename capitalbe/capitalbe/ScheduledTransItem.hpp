/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *	darkwyrm (Jon Yoder)
 */
#ifndef SCHEDULEDTRANS_ITEM_H
#define SCHEDULEDTRANS_ITEM_H

#include <ngui/ControlLook.h>
#include <ngui/ListItem.h>
#include <time.h>
#include <string>
#include <capitalbe/ScheduledTransData.hpp>

class Account;

// void InitTransactionItemLayout(BView *owner);

class ScheduledTransItem : public ngui::BListItem {
public:
	ScheduledTransItem(const ScheduledTransData& data);

	void DrawItem(ngui::BView* owner, ngui::DrawContext& context, ngui::gfx::Rect frame,
		const ngui::gfx::Color& textColor, bool complete = false) override;
	void Update(
		ngui::BView* owner, const ngui::TextSystem& text, const ngui::BFont* finfo) override;

	uint32 GetID() const { return fID; }
	const char* GetDate() const { return fDate.c_str(); }
	const char* GetPayee() const { return fPayee.c_str(); }
	void SetData(const TransactionData& trans);

private:
	Account* fAccount;
	std::string fType;
	std::string fPayee;
	std::string fAmount;
	std::string fCategory;
	std::string fMemo;
	std::string fDate;
	std::string fCount;
	uint32 fID;
};

#endif	// SCHEDULEDTRANS_ITEM_H
