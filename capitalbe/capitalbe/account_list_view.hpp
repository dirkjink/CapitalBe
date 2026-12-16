/*
 * Copyright 2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  humdinger (Joachim Seemer)
 */
#pragma once

#include <capitalbe/port_support.hpp>

#include <libngui/messenger.hpp>
#include <libngui/widgets/list_item.hpp>
#include <libngui/widgets/list_view.hpp>
#include <libngui/widgets/pop_up_menu.hpp>

namespace capitalbe_app {

class Account;

class AccountList : public ngui::widgets::ListView {
 public:
  AccountList();

  void message_received(ngui::Message* message) override;
  void mouse_down(ngui::gfx::Point position) override;

 private:
  void show_pop_up_menu(ngui::gfx::Point position);
  bool showing_pop_up_menu_{false};
};

class AccountContext : public ngui::widgets::PopUpMenu {
 public:
  AccountContext(const char* name, ngui::Messenger target);
  ~AccountContext() override;
  AccountContext(const AccountContext&) = delete;
  AccountContext(AccountContext&&) = delete;
  AccountContext& operator=(const AccountContext&) = delete;
  AccountContext& operator=(AccountContext&&) = delete;

 private:
  ngui::Messenger target_;
};

class AccountListItem : public ngui::widgets::ListItem {
 public:
  AccountListItem(Account* acc);
  void set_enabled(bool enabled) override;

  // NewGUI port: hides ListItem::is_enabled(), which is not virtual; the
  // item keeps its own state, as set_enabled() sets it.
  [[nodiscard]] bool is_enabled() const { return enabled_; }

  void draw_item(ngui::View* owner, ngui::look::DrawContext& context,
                 ngui::gfx::Rect frame, const ngui::gfx::Color& text_color,
                 bool complete = false) override;
  void update(ngui::View* owner, const ngui::text::TextSystem& text,
              const ngui::text::Font* font) override;

  [[nodiscard]] Account* get_account() const { return account_; }

 private:
  Account* account_;
  bool enabled_{true};
};

}  // namespace capitalbe_app
