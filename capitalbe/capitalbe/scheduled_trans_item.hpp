/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <capitalbe/scheduled_trans_data.hpp>

#include <libngui/ControlLook.hpp>
#include <libngui/ListItem.hpp>

#include <ctime>
#include <string>

namespace capitalbe_app {

class Account;

// void InitTransactionItemLayout(BView *owner);

class ScheduledTransItem : public ngui::BListItem {
 public:
  ScheduledTransItem(const ScheduledTransData& data);

  void DrawItem(ngui::BView* owner, ngui::DrawContext& context,
                ngui::gfx::Rect frame, const ngui::gfx::Color& text_color,
                bool complete = false) override;
  void Update(ngui::BView* owner, const ngui::TextSystem& text,
              const ngui::BFont* finfo) override;

  [[nodiscard]] uint32 get_id() const { return id_; }
  [[nodiscard]] const char* get_date() const { return date_.c_str(); }
  [[nodiscard]] const char* get_payee() const { return payee_.c_str(); }
  void set_data(const TransactionData& trans);

 private:
  Account* account_;
  std::string type_;
  std::string payee_;
  std::string amount_;
  std::string category_;
  std::string memo_;
  std::string date_;
  std::string count_;
  uint32 id_;
};

}  // namespace capitalbe_app
