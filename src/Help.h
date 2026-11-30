/*
 * Copyright 2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *	humdinger (Joachim Seemer)
 */
#ifndef HELP_H
#define HELP_H

#include <ngui/Bitmap.h>
#include <ngui/Button.h>

#include <memory>
#include <string>

#define M_HELP 'help'


class HelpButton : public ngui::BButton {
public:
	HelpButton(const char* helpfilename, const char* anchor);
	~HelpButton();

	virtual void AttachedToWindow() override;
	virtual void MessageReceived(ngui::BMessage* msg) override;

private:
	std::string fHelpfile;
	std::string fAnchor;
};

// Opens documentation/<language>/<helpfilename> beside the executable (in the
// user's language, else English) at \a anchor ("#section", or NULL) in the
// system's browser.
void openDocumentation(const char* helpfilename, const char* anchor);
// The help icon at the size of a mini icon; nullptr without a vector icon
// renderer (NewGUI's BIconUtils draws SVG only with one).
std::unique_ptr<ngui::BBitmap> getHelpIcon();

#endif	// HELP_H
