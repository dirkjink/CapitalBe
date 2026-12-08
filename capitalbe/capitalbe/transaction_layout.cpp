/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *	darkwyrm (Jon Yoder)
 */
#include <capitalbe/transaction_layout.hpp>

using namespace ngui;


static uint8 sLeftPadding = 5;
static uint8 sRowHeight = 0;
static uint8 sNumWidth = 0;
static uint8 sDateWidth = 0;
static uint8 sAmountWidth = 0;


void
InitTransactionItemLayout(BView* owner)
{
	FontHeight fh;
	owner->GetFontHeight(&fh);
	float fontheight = fh.ascent + fh.descent + fh.leading;
	sRowHeight = (uint8)fontheight + 2;

	sNumWidth = (uint8)owner->StringWidth("000000");
	sDateWidth = (uint8)owner->StringWidth("0000000000");
	sAmountWidth = (uint8)owner->StringWidth("00,000,000.00");
}


float
TLeftPadding()
{
	return sLeftPadding;
}


float
TRowHeight()
{
	return sRowHeight;
}


float
TNumWidth()
{
	return sNumWidth;
}


float
TDateWidth()
{
	return sDateWidth;
}


float
TAmountWidth()
{
	return sAmountWidth;
}
