/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *	darkwyrm (Jon Yoder)
 */
#ifndef TRANSACTION_ITEM_H
#define TRANSACTION_ITEM_H

#include <capitalbe/TransactionData.hpp>

#include <ngui/ListItem.h>

#include <string>


void InitTransactionItemLayout(ngui::BView* owner);

class TransactionItem : public ngui::BListItem {
public:
	TransactionItem(const TransactionData& trans);

	void DrawItem(ngui::BView* owner, ngui::DrawContext& context, ngui::gfx::Rect frame,
		const ngui::gfx::Color& textColor, bool complete = false) override;
	void Update(ngui::BView* owner, const ngui::TextSystem& text, const ngui::BFont* font) override;

	uint32 GetID() const { return fID; }
	time_t GetDate() const { return fDate; }
	const char* GetPayee() const { return fPayee.c_str(); }

	void SetData(const TransactionData& trans);

private:
	Account* fAccount;
	std::string fCategory;
	std::string fMemo;
	std::string fPayee;
	std::string fType;
	Fixed fAmount;

	bigtime_t fTimeStamp;
	time_t fDate;
	uint8 fStatus;
	uint32 fID;
};

#endif	// TRANSACTION_ITEM_H
