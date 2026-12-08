/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *	darkwyrm (Jon Yoder)
 */
#ifndef RECONCILE_ITEM_H
#define RECONCILE_ITEM_H

#include <capitalbe/TransactionData.hpp>

#include <ngui/ControlLook.h>
#include <ngui/StringItem.h>


class ReconcileItem : public ngui::BStringItem {
public:
	ReconcileItem(const TransactionData& trans);
	~ReconcileItem();

	void DrawItem(ngui::BView* owner, ngui::DrawContext& context, ngui::gfx::Rect frame,
		const ngui::gfx::Color& textColor, bool complete = false) override;

	TransactionData* GetTransaction() { return &fTransaction; }

	void SetReconciled(bool value);
	bool IsReconciled() const;

	void SyncToTransaction();
	void RevertTransaction() { fTransaction.SetStatus(TRANS_OPEN); }

private:
	TransactionData fTransaction;
	uint8 fValue;
};

#endif	// RECONCILE_ITEM_H
