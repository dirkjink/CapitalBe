/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <capitalbe/transaction_data.hpp>

#include <ngui/ListItem.h>

#include <string>

namespace capitalbe_app {

void init_transaction_item_layout(ngui::BView* owner);

class TransactionItem : public ngui::BListItem {
 public:
  TransactionItem(const TransactionData& trans);

  void DrawItem(ngui::BView* owner, ngui::DrawContext& context,
                ngui::gfx::Rect frame, const ngui::gfx::Color& text_color,
                bool complete = false) override;
  void Update(ngui::BView* owner, const ngui::TextSystem& text,
              const ngui::BFont* font) override;

  [[nodiscard]] uint32 get_id() const { return id_; }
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
  uint32 id_;
};

}  // namespace capitalbe_app
