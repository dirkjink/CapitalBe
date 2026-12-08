/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *	darkwyrm (Jon Yoder)
 *	humdinger (Joachim Seemer)
 */
#ifndef TRANSEDITWIN_H
#define TRANSEDITWIN_H

#include <capitalbe/SplitView.hpp>

#include <ngui/Message.h>
#include <ngui/Window.h>

class TransactionData;

class TransactionEditWindow : public ngui::BWindow {
public:
	TransactionEditWindow(const TransactionData& trans);
	void MessageReceived(ngui::BMessage* msg) override;

private:
	SplitView* fSplitView;
};

#endif	// TRANSEDITWIN_H
