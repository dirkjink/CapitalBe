/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <capitalbe/split_view.hpp>

#include <libngui/message_filter.hpp>

#include <string>
#include <string_view>

namespace capitalbe_app {

// NewGUI port: a common filter of the window, which owns it while the view is
// in the window. NewGUI's key messages go to the window, which gives them to
// its focus view: the filter looks at window()->current_focus() (Haiku: the
// target, the focus view).
class SplitViewFilter : public ngui::MessageFilter {
 public:
  SplitViewFilter(SplitView* checkview);

  ngui::FilterResult filter(ngui::Message* msg,
                            ngui::Handler** target) override;

 private:
  ngui::FilterResult handle_enter(const ngui::widgets::TextField* text,
                                  const ngui::widgets::Button* button);
  ngui::FilterResult handle_split_key(ngui::widgets::TextField* text,
                                      std::int32_t rawchar,
                                      std::string_view bytes);
  void send_edit_key(const ngui::widgets::TextField* text);

  SplitView* view_;
  std::string payee_text_;
};

}  // namespace capitalbe_app
