/*
 * Copyright 2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *	humdinger (Joachim Seemer)
 */
#ifndef CATEGORYBUTTON_H
#define CATEGORYBUTTON_H

#include <ngui/Button.h>
#include <ngui/Messenger.h>
#include <ngui/PopUpMenu.h>

#include <capitalbe/CategoryBox.hpp>


class CategoryButton : public ngui::BButton {
public:
	CategoryButton(CategoryBox* box);

	void AttachedToWindow() override;
	virtual void MessageReceived(ngui::BMessage* message) override;
	// NewGUI port: draws the button and the icon over it (Haiku: an icon bitmap)
	virtual void Draw(ngui::DrawContext& context) override;

private:
	void _DrawIcon(ngui::DrawContext& context, ngui::gfx::Rect rect);
	void _ShowPopUpMenu();

	CategoryBox* fCategoryBox;
	bool fShowingPopUpMenu;
};


class CategoryPopUp : public ngui::BPopUpMenu {
public:
	CategoryPopUp(const char* name, ngui::BMessenger target);
	virtual ~CategoryPopUp();

private:
	ngui::BMessenger fTarget;
};

#endif	// CATEGORYBUTTON_H
