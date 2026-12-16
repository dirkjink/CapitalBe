/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#include <capitalbe/transaction_layout.hpp>

#include <libngui/text/text_system.hpp>
#include <libngui/view.hpp>

#include <cstdint>

using namespace ngui;

namespace capitalbe_app {

namespace {

// In whole pixels (init_transaction_item_layout()).
struct Layout {
  float left_padding = 5;
  float row_height = 0;
  float num_width = 0;
  float date_width = 0;
  float amount_width = 0;
};

Layout& layout() {
  static Layout value;
  return value;
}

// A width or height in whole pixels, as the Haiku original kept them
// (std::uint8_t).
float whole_pixels(float value) {
  return static_cast<float>(static_cast<std::uint8_t>(value));
}

}  // namespace

void init_transaction_item_layout(View* owner) {
  text::FontHeight fh{};
  owner->get_font_height(&fh);
  const float fontheight = fh.ascent + fh.descent + fh.leading;
  layout().row_height = whole_pixels(fontheight) + 2;

  layout().num_width = whole_pixels(owner->string_width("000000"));
  layout().date_width = whole_pixels(owner->string_width("0000000000"));
  layout().amount_width = whole_pixels(owner->string_width("00,000,000.00"));
}

float t_left_padding() { return layout().left_padding; }

float t_row_height() { return layout().row_height; }

float t_num_width() { return layout().num_width; }

float t_date_width() { return layout().date_width; }

float t_amount_width() { return layout().amount_width; }

}  // namespace capitalbe_app
