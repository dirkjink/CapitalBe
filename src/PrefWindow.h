/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *	darkwyrm (Jon Yoder)
 *	dospuntos (Johan Wagenheim)
 *	humdinger (Joachim Seemer)
 *	raefaldhia (Raefaldhi Amartya Junior)
 *	Thomas Schmidt
 */
#ifndef PREFWIN_H
#define PREFWIN_H

#include <ngui/Box.h>
#include <ngui/Button.h>
#include <ngui/CheckBox.h>
#include <ngui/ColorControl.h>
#include <ngui/Message.h>
#include <ngui/Messenger.h>
#include <ngui/Spinner.h>
#include <ngui/StringView.h>
#include <ngui/TextView.h>
#include <ngui/View.h>
#include <ngui/Window.h>
#include <ngui/gfx/Color.h>

#include "AutoTextControl.h"
#include "CBLocale.h"
#include "Fixed.h"

class DatePrefView;
class CurrencyPrefView;
class NegativeNumberView;

// clang-format off
// PrefWindow
enum {
	M_EDIT_OPTIONS = 'edop',
	M_NEG_COLOR_CHANGED
};

// CurrencyPrefView
enum {
	M_NEW_CURRENCY_SYMBOL,
	M_TOGGLE_PREFIX,
	M_CURRENCY_UPDATED,
	M_CURRENCY_DECIMAL_PLACE
};

// NegativeNumberView
enum {
	M_UPDATE_COLOR
};
// clang-format on

// NewGUI port: M_NEG_COLOR_CHANGED to the target also carries the new color
// in "color".
class PrefWindow : public ngui::BWindow {
public:
	PrefWindow(const ngui::gfx::Rect& frame, ngui::BMessenger target);

	void MessageReceived(ngui::BMessage* msg) override;

private:
	ngui::BMessenger fTarget;
	CurrencyPrefView* fCurrencyPrefView;
	NegativeNumberView* fNegNumberView;
};


class CurrencyPrefView : public ngui::BView {
public:
	CurrencyPrefView(const char* name, Locale* locale = NULL,
		ngui::BViewFlags flags = ngui::BViewFlag::WillDraw);

	void AttachedToWindow() override;
	void MessageReceived(ngui::BMessage* msg) override;

	void GetSettings(Locale& locale);

private:
	void _UpdateCurrencyLabel();

	ngui::BBox* fCurrencyBox;
	AutoTextControl* fCurrencySymbolBox;
	ngui::BCheckBox* fCurrencySymbolPrefix;
	ngui::BSpinner* fDecimalSpinner;
	ngui::BStringView* fCurrencyPreview;
	Locale fLocale;
	Fixed fSampleAmount;
};


class NegativeNumberView : public ngui::BView {
public:
	NegativeNumberView(const char* name, ngui::gfx::Color negColor);

	void AttachedToWindow() override;
	void MessageReceived(ngui::BMessage* msg) override;

	void GetColor(ngui::gfx::Color& color);

private:
	void _UpdateColor(ngui::gfx::Color color);

	ngui::BColorControl* fColorPicker;
	ngui::BTextView *fSelectedPreview, *fUnselectedPreview, *fClosedPreview;
};

#endif	// PREFWIN_H
