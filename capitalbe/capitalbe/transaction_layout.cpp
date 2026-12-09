/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#include <capitalbe/transaction_layout.hpp>

using namespace ngui;

namespace capitalbe_app {

static uint8 left_padding = 5;
static uint8 row_height = 0;
static uint8 num_width = 0;
static uint8 date_width = 0;
static uint8 amount_width = 0;

void init_transaction_item_layout(BView* owner) {
  FontHeight fh{};
  owner->GetFontHeight(&fh);
  const float fontheight = fh.ascent + fh.descent + fh.leading;
  row_height = (uint8)fontheight + 2;

  num_width = (uint8)owner->StringWidth("000000");
  date_width = (uint8)owner->StringWidth("0000000000");
  amount_width = (uint8)owner->StringWidth("00,000,000.00");
}

float t_left_padding() { return left_padding; }

float t_row_height() { return row_height; }

float t_num_width() { return num_width; }

float t_date_width() { return date_width; }

float t_amount_width() { return amount_width; }

}  // namespace capitalbe_app
