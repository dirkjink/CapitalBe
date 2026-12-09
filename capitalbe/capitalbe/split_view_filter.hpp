/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <ngui/MessageFilter.h>

#include <string>

#include <capitalbe/split_view.hpp>

namespace capitalbe_app {

// NewGUI port: a common filter of the window, which owns it while the view is
// in the window. NewGUI's key messages go to the window, which gives them to
// its focus view: the filter looks at Window()->CurrentFocus() (Haiku: the
// target, the focus view).
class SplitViewFilter : public ngui::BMessageFilter {
 public:
  SplitViewFilter(SplitView* checkview);
  ~SplitViewFilter() override;

  ngui::BFilterResult Filter(ngui::BMessage* msg,
                             ngui::BHandler** target) override;

 private:
  SplitView* view_;
  std::string payee_text_;
};

}  // namespace capitalbe_app
