/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *	darkwyrm (Jon Yoder)
 */
#ifndef SPLITVIEWFILTER_H
#define SPLITVIEWFILTER_H

#include <ngui/MessageFilter.h>

#include <string>

#include <capitalbe/SplitView.hpp>

// NewGUI port: a common filter of the window, which owns it while the view is
// in the window. NewGUI's key messages go to the window, which gives them to
// its focus view: the filter looks at Window()->CurrentFocus() (Haiku: the
// target, the focus view).
class SplitViewFilter : public ngui::BMessageFilter {
public:
	SplitViewFilter(SplitView* checkview);
	~SplitViewFilter();

	virtual ngui::BFilterResult Filter(ngui::BMessage* msg, ngui::BHandler** target) override;

private:
	SplitView* fView;
	std::string fPayeeText;
};

#endif	// SPLITVIEWFILTER_H
