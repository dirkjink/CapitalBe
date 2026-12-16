/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <capitalbe/transaction_data.hpp>

#include <libngui/widgets/list_item.hpp>

#include <string>

namespace capitalbe_app {

class TransactionItem : public ngui::widgets::ListItem {
 public:
  TransactionItem(const TransactionData& trans);

  void draw_item(ngui::View* owner, ngui::look::DrawContext& context,
                 ngui::gfx::Rect frame, const ngui::gfx::Color& text_color,
                 bool complete = false) override;
  void update(ngui::View* owner, const ngui::text::TextSystem& text,
              const ngui::text::Font* font) override;

  [[nodiscard]] std::uint32_t get_id() const { return id_; }
  [[nodiscard]] time_t get_date() const { return date_; }
  [[nodiscard]] const char* get_payee() const { return payee_.c_str(); }

  void set_data(const TransactionData& trans);

 private:
  Account* account_;
  std::string category_;
  std::string memo_;
  std::string payee_;
  std::string type_;
  Fixed amount_;

  std::int64_t time_stamp_;
  time_t date_;
  TransactionStatus status_;
  std::uint32_t id_;
};

}  // namespace capitalbe_app
