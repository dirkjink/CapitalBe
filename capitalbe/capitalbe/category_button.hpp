/*
 * Copyright 2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  humdinger (Joachim Seemer)
 */
#pragma once

#include <capitalbe/category_box.hpp>

#include <libngui/messenger.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/pop_up_menu.hpp>

namespace capitalbe_app {

class CategoryButton : public ngui::widgets::Button {
 public:
  CategoryButton(CategoryBox* box);

  void attached_to_window() override;
  void message_received(ngui::Message* msg) override;
  // NewGUI port: draws the button and the icon over it (Haiku: an icon bitmap)
  void draw(ngui::look::DrawContext& context) override;

 private:
  static void draw_icon(ngui::look::DrawContext& context, ngui::gfx::Rect rect);
  void show_pop_up_menu();

  CategoryBox* category_box_;
  bool showing_pop_up_menu_{false};
};

class CategoryPopUp : public ngui::widgets::PopUpMenu {
 public:
  CategoryPopUp(const char* name, ngui::Messenger target);
  ~CategoryPopUp() override;
  CategoryPopUp(const CategoryPopUp&) = delete;
  CategoryPopUp(CategoryPopUp&&) = delete;
  CategoryPopUp& operator=(const CategoryPopUp&) = delete;
  CategoryPopUp& operator=(CategoryPopUp&&) = delete;

 private:
  ngui::Messenger target_;
};

}  // namespace capitalbe_app
