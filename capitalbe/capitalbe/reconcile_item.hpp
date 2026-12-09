/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <capitalbe/transaction_data.hpp>

#include <ngui/ControlLook.h>
#include <ngui/StringItem.h>

namespace capitalbe_app {

class ReconcileItem : public ngui::BStringItem {
 public:
  ReconcileItem(const TransactionData& trans);
  ~ReconcileItem() override;

  void DrawItem(ngui::BView* owner, ngui::DrawContext& context,
                ngui::gfx::Rect frame, const ngui::gfx::Color& text_color,
                bool complete = false) override;

  TransactionData* get_transaction() { return &transaction_; }

  void set_reconciled(bool value);
  [[nodiscard]] bool is_reconciled() const;

  void sync_to_transaction();
  void revert_transaction() {
    transaction_.set_status(TransactionStatus::open);
  }

 private:
  TransactionData transaction_;
  TransactionStatus value_;
};

}  // namespace capitalbe_app
