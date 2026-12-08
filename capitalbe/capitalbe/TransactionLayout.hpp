/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *	darkwyrm (Jon Yoder)
 */
#ifndef TRANSACTION_LAYOUT
#define TRANSACTION_LAYOUT

#include <capitalbe/PortSupport.hpp>

#include <ngui/View.h>

// In pixels, as float for the coordinates they go into; the values are
// whole pixels (InitTransactionItemLayout()).
float TLeftPadding();
float TRowHeight();
float TNumWidth();
float TDateWidth();
float TAmountWidth();

void InitTransactionItemLayout(ngui::BView* owner);

#endif	// TRANSACTION_LAYOUT
