/*
 * Copyright 2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  humdinger (Joachim Seemer)
 */
#pragma once

#include <capitalbe/port_support.hpp>

#include <libngui/ListItem.hpp>
#include <libngui/ListView.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/PopUpMenu.hpp>

namespace capitalbe_app {

class Account;

class AccountList : public ngui::BListView {
 public:
  AccountList();

  void MessageReceived(ngui::BMessage* message) override;
  void MouseDown(ngui::gfx::Point position) override;

 private:
  void show_pop_up_menu(ngui::gfx::Point position);
  bool showing_pop_up_menu_{false};
};

class AccountContext : public ngui::BPopUpMenu {
 public:
  AccountContext(const char* name, ngui::BMessenger target);
  ~AccountContext() override;
  AccountContext(const AccountContext&) = delete;
  AccountContext(AccountContext&&) = delete;
  AccountContext& operator=(const AccountContext&) = delete;
  AccountContext& operator=(AccountContext&&) = delete;

 private:
  ngui::BMessenger target_;
};

class AccountListItem : public ngui::BListItem {
 public:
  AccountListItem(Account* acc);
  void SetEnabled(bool enabled) override;

  [[nodiscard]] bool IsEnabled() const { return enabled_; }

  void DrawItem(ngui::BView* owner, ngui::DrawContext& context,
                ngui::gfx::Rect frame, const ngui::gfx::Color& text_color,
                bool complete = false) override;
  void Update(ngui::BView* owner, const ngui::TextSystem& text,
              const ngui::BFont* font) override;

  [[nodiscard]] Account* get_account() const { return account_; }

 private:
  Account* account_;
  bool enabled_{true};
};

}  // namespace capitalbe_app
