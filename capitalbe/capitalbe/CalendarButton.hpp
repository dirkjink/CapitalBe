/*
 * Copyright 2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *	humdinger (Joachim Seemer)
 */
#ifndef CALENDARBUTTON_H
#define CALENDARBUTTON_H


#include <ngui/Button.h>
#include <ngui/Messenger.h>

#include <string>

#include <capitalbe/DateBox.hpp>


class CalendarButton : public ngui::BButton {
public:
	CalendarButton(DateBox* box);

	void AttachedToWindow() override;
	virtual void MessageReceived(ngui::BMessage* message) override;
	// NewGUI port: draws the button and the icon over it (Haiku: an icon bitmap)
	virtual void Draw(ngui::DrawContext& context) override;

private:
	void _ShowPopUpCalendar();
	void _UpdateIcon();
	void _DrawIcon(ngui::DrawContext& context, ngui::gfx::Rect rect);

	DateBox* fDateBox;
	ngui::BMessenger fCalendarWindow;
	std::string fDay;
};

#endif	// CALENDARBUTTON_H
