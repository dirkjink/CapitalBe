/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <capitalbe/split_view.hpp>

#include <libngui/MessageFilter.hpp>

#include <string>
#include <string_view>

namespace capitalbe_app {

// NewGUI port: a common filter of the window, which owns it while the view is
// in the window. NewGUI's key messages go to the window, which gives them to
// its focus view: the filter looks at Window()->CurrentFocus() (Haiku: the
// target, the focus view).
class SplitViewFilter : public ngui::BMessageFilter {
 public:
  SplitViewFilter(SplitView* checkview);

  ngui::BFilterResult Filter(ngui::BMessage* msg,
                             ngui::BHandler** target) override;

 private:
  ngui::BFilterResult handle_enter(const ngui::BTextControl* text,
                                   const ngui::BButton* button);
  ngui::BFilterResult handle_split_key(ngui::BTextControl* text, int32 rawchar,
                                       std::string_view bytes);
  void send_edit_key(const ngui::BTextControl* text);

  SplitView* view_;
  std::string payee_text_;
};

}  // namespace capitalbe_app
