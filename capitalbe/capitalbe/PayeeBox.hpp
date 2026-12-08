/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *	darkwyrm (Jon Yoder)
 *	raefaldhia (Raefaldhi Amartya Junior)
 */
#ifndef PAYEEBOX_H
#define PAYEEBOX_H

#include <capitalbe/AutoTextControl.hpp>

// clang-format off
enum {
	M_PAYEE_AUTOCOMPLETE = 'acpy'
};
// clang-format on

class PayeeBox;

class PayeeBoxFilter : public AutoTextControlFilter {
public:
	PayeeBoxFilter(PayeeBox* box);
	ngui::BFilterResult KeyFilter(const int32& key, const int32& mod) override;
};

class PayeeBox : public AutoTextControl {
public:
	PayeeBox(const char* name, const char* label, const char* text,
		std::unique_ptr<ngui::BMessage> msg,
		ngui::BViewFlags flags = ngui::BViewFlag::WillDraw | ngui::BViewFlag::Navigable);

	bool Validate(const bool& showalert = true);

private:
	friend PayeeBoxFilter;
};

#endif	// PAYEEBOX_H
