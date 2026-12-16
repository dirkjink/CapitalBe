/*
 * Copyright 2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  humdinger (Joachim Seemer)
 */
#pragma once

#include <capitalbe/category_box.hpp>

#include <libngui/Button.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/PopUpMenu.hpp>

namespace capitalbe_app {

class CategoryButton : public ngui::BButton {
 public:
  CategoryButton(CategoryBox* box);

  void AttachedToWindow() override;
  void MessageReceived(ngui::BMessage* msg) override;
  // NewGUI port: draws the button and the icon over it (Haiku: an icon bitmap)
  void Draw(ngui::DrawContext& context) override;

 private:
  static void draw_icon(ngui::DrawContext& context, ngui::gfx::Rect rect);
  void show_pop_up_menu();

  CategoryBox* category_box_;
  bool showing_pop_up_menu_{false};
};

class CategoryPopUp : public ngui::BPopUpMenu {
 public:
  CategoryPopUp(const char* name, ngui::BMessenger target);
  ~CategoryPopUp() override;
  CategoryPopUp(const CategoryPopUp&) = delete;
  CategoryPopUp(CategoryPopUp&&) = delete;
  CategoryPopUp& operator=(const CategoryPopUp&) = delete;
  CategoryPopUp& operator=(CategoryPopUp&&) = delete;

 private:
  ngui::BMessenger target_;
};

}  // namespace capitalbe_app
