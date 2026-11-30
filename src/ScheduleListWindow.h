/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *	darkwyrm (Jon Yoder)
 *	humdinger (Joachim Seemer)
 */
#ifndef SCHEDULELIST_WINDOW
#define SCHEDULELIST_WINDOW

#include <ngui/Button.h>
#include <ngui/ColumnListView.h>
#include <ngui/Messenger.h>
#include <ngui/PopUpMenu.h>
#include <ngui/View.h>
#include <ngui/Window.h>

#include <memory>
#include <vector>

class ScheduledTransData;

// clang-format off
enum {
	M_REMOVE_ITEM = 'rmit',
	M_SELECTION,
	M_CLOSE_CONTEXT
};
// clang-format on

class ScheduleContext : public ngui::BPopUpMenu {
public:
	ScheduleContext(const char* name, ngui::BMessenger target);
	virtual ~ScheduleContext();

private:
	ngui::BMessenger fTarget;
};


class ScheduleListView : public ngui::BView {
public:
	ScheduleListView(const char* name, ngui::BViewFlags flags);
	~ScheduleListView();

	void AttachedToWindow() override;
	void MessageReceived(ngui::BMessage* msg) override;

private:
	// This is a float so we can get the maximum string width for payees.
	float _RefreshScheduleList();
	void _ShowPopUpMenu(ngui::gfx::Point screen);

	ngui::BColumnListView* fListView;
	bool fShowingPopUpMenu;

	ngui::BButton* fRemoveButton;
	std::vector<std::unique_ptr<ScheduledTransData>> fTransList;

	float fBestWidth;
};

class ScheduleListWindow : public ngui::BWindow {
public:
	ScheduleListWindow(const ngui::gfx::Rect& frame);
};

#endif	// SCHEDULELIST_WINDOW
