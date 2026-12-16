/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <libngui/Window.hpp>

namespace capitalbe_app {

class CategoryWindow : public ngui::BWindow {
 public:
  CategoryWindow(const ngui::gfx::Rect& frame);
};

}  // namespace capitalbe_app
