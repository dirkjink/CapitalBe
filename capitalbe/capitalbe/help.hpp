/*
 * Copyright 2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  humdinger (Joachim Seemer)
 */
#pragma once

#include <libngui/gfx/bitmap.hpp>
#include <libngui/widgets/button.hpp>

#include <memory>
#include <string>

namespace capitalbe_app {

inline constexpr std::uint32_t m_help = ngui::four_char_code("help");

class HelpButton : public ngui::widgets::Button {
 public:
  HelpButton(const char* helpfilename, const char* anchor);

  void attached_to_window() override;
  void message_received(ngui::Message* msg) override;

 private:
  std::string helpfile_;
  std::string anchor_;
};

// Opens documentation/<language>/<helpfilename> beside the executable (in the
// user's language, else English) at \a anchor ("#section", or NULL) in the
// system's browser.
void open_documentation(const char* helpfilename, const char* anchor);
// The help icon at the size of a mini icon; nullptr without a vector icon
// renderer (NewGUI's IconUtils draws SVG only with one).
std::unique_ptr<ngui::gfx::Bitmap> get_help_icon();

}  // namespace capitalbe_app
