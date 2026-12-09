/*
 * Copyright 2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  humdinger (Joachim Seemer)
 */
#pragma once

#include <ngui/Button.h>
#include <ngui/Messenger.h>
#include <ngui/PopUpMenu.h>

#include <capitalbe/category_box.hpp>

class CategoryButton : public ngui::BButton {
 public:
  CategoryButton(CategoryBox* box);

  void AttachedToWindow() override;
  virtual void MessageReceived(ngui::BMessage* message) override;
  // NewGUI port: draws the button and the icon over it (Haiku: an icon bitmap)
  virtual void Draw(ngui::DrawContext& context) override;

 private:
  void draw_icon(ngui::DrawContext& context, ngui::gfx::Rect rect);
  void show_pop_up_menu();

  CategoryBox* category_box_;
  bool showing_pop_up_menu_;
};

class CategoryPopUp : public ngui::BPopUpMenu {
 public:
  CategoryPopUp(const char* name, ngui::BMessenger target);
  virtual ~CategoryPopUp();

 private:
  ngui::BMessenger target_;
};
