/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <ngui/Application.h>
#include <ngui/FilePanel.h>
#include <ngui/Message.h>
#include <ngui/Messenger.h>

#include <filesystem>
#include <memory>
#include <span>
#include <string>

#include <capitalbe/main_window.hpp>

#define M_QUIT_NOW 'qnow'

class App : public ngui::BApplication {
 public:
  App(int argc = 0, char** argv = nullptr);
  ~App();

  void AboutRequested() override;
  void MessageReceived(ngui::BMessage* msg) override;
  void ReadyToRun() override;
  void RefsReceived(ngui::BMessage* msg) override;
  // NewGUI port: a ledger named on the command line (Haiku passed it as
  // refs when the app was launched with a file)
  void ArgvReceived(std::span<const std::string> arguments) override;

 private:
  // The answers of the asynchronous alerts (NewGUI's Go() returns at once).
  enum { M_WELCOME_ANSWER = 'wlca', M_LOCKED_ANSWER = 'lcka' };

  bool _IsFileLocked(const std::filesystem::path& path);
  void _ShowAlert(const std::string& text);
  void _ShowMainWindow(const std::filesystem::path& path,
                       bool lockChecked = false);

  std::unique_ptr<ngui::BFilePanel> fNewPanel, fOpenPanel;
  ngui::BMessenger fMainWindow;
  std::filesystem::path fFile;
  // the ledger waiting for the answer to "already open"
  std::filesystem::path fPendingFile;
};
