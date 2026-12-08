/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *	darkwyrm (Jon Yoder)
 */
#include <capitalbe/split_item.hpp>
#include <capitalbe/database.hpp>

using namespace ngui;


SplitItem::SplitItem()
	: BStringItem(""),
	  fName(""),
	  fAmount(0L),
	  fMemo("")
{
}


SplitItem::~SplitItem() {}


void
SplitItem::SetCategory(const char* value)
{
	fName = value != NULL ? value : "";
	_UpdateLabel();
}


const char*
SplitItem::GetCategory() const
{
	return fName.c_str();
}


void
SplitItem::SetAmount(const Fixed& fixed)
{
	fAmount = fixed;
	_UpdateLabel();
}


Fixed
SplitItem::GetAmount() const
{
	return fAmount;
}


void
SplitItem::SetMemo(const char* value)
{
	fMemo = value != NULL ? value : "";
	_UpdateLabel();
}


const char*
SplitItem::GetMemo() const
{
	return fMemo.c_str();
}


void
SplitItem::_UpdateLabel()
{
	std::string text = fName;
	std::string amount;
	gCurrentLocale.CurrencyToString(fAmount.AbsoluteValue(), amount);
	text += "    " + amount + "    " + fMemo;
	SetText(text);
}
