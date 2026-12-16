/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <capitalbe/scheduled_trans_data.hpp>

#include <libngui/look/control_look.hpp>
#include <libngui/widgets/list_item.hpp>

#include <ctime>
#include <string>

namespace capitalbe_app {

class Account;

// void InitTransactionItemLayout(BView *owner);

class ScheduledTransItem : public ngui::widgets::ListItem {
 public:
  ScheduledTransItem(const ScheduledTransData& data);

  void draw_item(ngui::View* owner, ngui::look::DrawContext& context,
                 ngui::gfx::Rect frame, const ngui::gfx::Color& text_color,
                 bool complete = false) override;
  void update(ngui::View* owner, const ngui::text::TextSystem& text,
              const ngui::text::Font* finfo) override;

  [[nodiscard]] std::uint32_t get_id() const { return id_; }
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
  std::uint32_t id_;
};

}  // namespace capitalbe_app
