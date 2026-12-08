/*
 * Copyight 2017 Akshay Agarwal, agarwal.akshay.akshay8@gmail.com
 * Copyright 2008 Karsten Heimrich, host.haiku@gmx.de. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef _CALENDAR_MENU_WINDOW_H_
#define _CALENDAR_MENU_WINDOW_H_


#include <capitalbe/PortSupport.hpp>

#include <ngui/Messenger.h>
#include <ngui/Window.h>

#include <memory>

#include <time.h>


namespace ngui {
class BButton;
class BMessage;
class BStringView;
}  // namespace ngui

class CalendarView;


/*!	NewGUI port: a window of its own thread (BLooper::Run()); the date the
	user chose goes to \a handler (a messenger to it is made in the
	constructor, on \a handler's thread) as the invocation message with
	"day", "month" and "year".
*/
class CalendarMenuWindow : public ngui::BWindow {
public:
	CalendarMenuWindow(ngui::BHandler* handler, ngui::gfx::Point where);
	virtual ~CalendarMenuWindow();

	// NewGUI port: hides BWindow::Show(), which is not virtual
	void Show();
	virtual void WindowActivated(bool active) override;
	virtual void MessageReceived(ngui::BMessage* message) override;
	void SetDate(time_t date);
	void SetInvocationMessage(std::unique_ptr<ngui::BMessage> message);

private:
	void _UpdateDate(int32 year, int32 month, int32 day);
	std::unique_ptr<ngui::BButton> _SetupButton(const char* label, uint32 what, float height);

private:
	static constexpr int kInvokationMessage = 1000;
	static const int kMonthDownMessage = 1001;
	static const int kMonthUpMessage = 1002;
	static const int kYearDownMessage = 1003;
	static const int kYearUpMessage = 1004;

	ngui::BStringView* fYearLabel;
	ngui::BStringView* fMonthLabel;
	CalendarView* fCalendarView;
	ngui::BMessenger fHandler;
	std::unique_ptr<ngui::BMessage> fInvocationMessage;
	bool fSuppressFirstClose;
};


#endif /* _CALENDAR_MENU_WINDOW_H_ */
