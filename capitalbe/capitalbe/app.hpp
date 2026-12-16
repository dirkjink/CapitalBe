/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <capitalbe/main_window.hpp>
#include <capitalbe/msg_defs.hpp>

#include <libngui/application.hpp>
#include <libngui/message.hpp>
#include <libngui/messenger.hpp>
#include <libngui/widgets/file_panel.hpp>

#include <filesystem>
#include <memory>
#include <span>
#include <string>

namespace capitalbe_app {

class App : public ngui::Application {
 public:
  App(int argc = 0, char** argv = nullptr);
  ~App() override;
  App(const App&) = delete;
  App(App&&) = delete;
  App& operator=(const App&) = delete;
  App& operator=(App&&) = delete;

  void about_requested() override;
  void message_received(ngui::Message* msg) override;
  void ready_to_run() override;
  void refs_received(ngui::Message* msg) override;
  // NewGUI port: a ledger named on the command line (Haiku passed it as
  // refs when the app was launched with a file)
  void argv_received(std::span<const std::string> arguments) override;

 private:
  // The answers of the asynchronous alerts (NewGUI's go() returns at once).
  static constexpr std::uint32_t m_welcome_answer =
      ngui::four_char_code("wlca");
  static constexpr std::uint32_t m_locked_answer = ngui::four_char_code("lcka");

  static bool is_file_locked(const std::filesystem::path& path);
  void show_alert(const std::string& text);
  void show_main_window(const std::filesystem::path& path,
                        bool lock_checked = false);

  std::unique_ptr<ngui::widgets::FilePanel> new_panel_, open_panel_;
  ngui::Messenger main_window_;
  std::filesystem::path file_;
  // the ledger waiting for the answer to "already open"
  std::filesystem::path pending_file_;
};

}  // namespace capitalbe_app
