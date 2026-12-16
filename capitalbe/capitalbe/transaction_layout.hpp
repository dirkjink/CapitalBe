/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <capitalbe/port_support.hpp>

#include <libngui/View.hpp>

namespace capitalbe_app {

// In pixels, as float for the coordinates they go into; the values are
// whole pixels (init_transaction_item_layout()).
float t_left_padding();
float t_row_height();
float t_num_width();
float t_date_width();
float t_amount_width();

void init_transaction_item_layout(ngui::BView* owner);

}  // namespace capitalbe_app
