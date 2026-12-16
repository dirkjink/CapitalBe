/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  humdinger (Joachim Seemer)
 *  dospuntos (Johan Wagenheim)
 *
 * NewGUI port: the alerts are asynchronous (their answers come back as
 * messages), the main window runs on its own thread and is reached through a
 * messenger, files are std::filesystem paths, and the about window is an
 * alert (NewGUI has no BAboutWindow). There is no MIME type to install:
 * ledgers are recognized by their content (LedgerFileFilter).
 */
#include <capitalbe/app.hpp>

#include <capitalbe/main_window.hpp>
#include <capitalbe/msg_defs.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/preferences.hpp>

#include <libngui/Alert.hpp>
#include <libngui/AppDefs.hpp>
#include <libngui/Application.hpp>
#include <libngui/Catalog.hpp>
#include <libngui/FilePanel.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/Invoker.hpp>
#include <libngui/Looper.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/gfx/Rect.hpp>

#include <cstdio>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <system_error>
#include <tuple>
#include <utility>

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "App"

using namespace ngui;

namespace capitalbe_app {

App::App(int argc, char** argv)
    : BApplication(application_signature, argc, argv) {
  open_panel_ = std::make_unique<BFilePanel>(
      BFilePanelMode::Open, BMessenger(this), std::string_view(),
      BNodeFlavor::File, false, std::make_unique<BMessage>(m_file_open));
  open_panel_->AddFilter(B_TRANSLATE("CapitalBe ledger"), "*");
  new_panel_ = std::make_unique<BFilePanel>(
      BFilePanelMode::Save, BMessenger(this), std::string_view(),
      BNodeFlavor::File, false, std::make_unique<BMessage>(m_file_new));
}

App::~App() { save_preferences(); }

void App::AboutRequested() {
  // NewGUI has no BAboutWindow (no "app parts"): an alert with the same text
  std::string text = "CapitalBe ";
  text += CAPITALBE_VERSION;
  text += "\n\n";
  text += B_TRANSLATE(
      "CapitalBe is a simple application to keep track of your personal "
      "finances.");
  text += "\n\nCopyright 2009 DarkWyrm\n";
  text += B_TRANSLATE("Distributed under the terms of the MIT License.");
  text += "\nhttps://github.com/HaikuArchives/CapitalBe\n\n";
  text += B_TRANSLATE("Written by:");
  text +=
      "\nDarkWyrm, Humdinger, Johan Wagenheim, Raefaldhi Amartya Junior, "
      "waddlesplash\n\n";
  text += B_TRANSLATE("Special thanks:");
  text +=
      "\nDavidmp (Catalan translation)\n"
      "tmtfx (Friaulian translation)\n"
      "Humdinger (German and Australian/British/Canadian translation)\n"
      "Johan Wagenheim (Norwegian translation)\n"
      "Tanausú Gómez, Pintaio and cafeina (Spanish translation)\n"
      "Emir Sarı (Turkish translation)";
  std::ignore = BAlert::Go(std::make_unique<BAlert>(
      B_TRANSLATE("About CapitalBe"), text, B_TRANSLATE("OK"),
      std::string_view(), std::string_view(), BButtonWidth::AsUsual,
      BAlertType::Info));
}

void App::RefsReceived(BMessage* msg) {
  if (auto path = msg->FindString("paths"); path.has_value()) {
    file_ = std::filesystem::path(std::u8string(path->begin(), path->end()));
    // If we're launching ReadyToRun() is executed
    if (!IsLaunching()) {
      show_main_window(file_);
    }
  }
}

void App::ArgvReceived(std::span<const std::string> arguments) {
  if (arguments.empty()) {
    return;
  }
  const std::string& first = arguments.front();
  file_ = std::filesystem::path(std::u8string(first.begin(), first.end()));
  if (!IsLaunching()) {
    show_main_window(file_);
  }
}

void App::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case m_quit_now: {
      Quit();
    } break;
    case m_file_new: {
      auto directory = msg->FindString("directory");
      auto name = msg->FindString("name");
      if (directory.has_value() && name.has_value()) {
        const std::filesystem::path path =
            std::filesystem::path(
                std::u8string(directory->begin(), directory->end())) /
            std::filesystem::path(std::u8string(name->begin(), name->end()));
        std::error_code error;
        if (std::filesystem::exists(path, error)) {
          std::filesystem::remove(path, error);
        }
        show_main_window(path);
      }
    } break;
    case kSimpleData:
    case m_file_open: {
      if (auto found = msg->FindString("paths"); found.has_value()) {
        const std::filesystem::path path(
            std::u8string(found->begin(), found->end()));
        if (!LedgerFileFilter::is_valid(path)) {
          std::string text(B_TRANSLATE(
              "The file '%filename%' appears not to be a CapitalBe ledger.\n"
              "Or it doesn't have the 'CapitalBe ledger' filetype.\n"));
          replace_all(text, "%filename%", path.filename().string());
          std::ignore = BAlert::Go(std::make_unique<BAlert>(
              B_TRANSLATE("CapitalBe"), text, B_TRANSLATE("OK"),
              std::string_view(), std::string_view(), BButtonWidth::AsUsual,
              BButtonSpacing::Offset, BAlertType::Info));
          return;
        }
        show_main_window(path);
      }
    } break;
    case m_welcome_answer: {
      switch (msg->GetInt32("which", 0)) {
        case 0: {
          std::ignore = PostMessage(kQuitRequested);
        } break;
        case 1: {
          open_panel_->SetTitle(B_TRANSLATE("CapitalBe: Open ledger"));
          std::ignore = open_panel_->Show();
        } break;
        case 2: {
          new_panel_->SetTitle(B_TRANSLATE("CapitalBe: Create new ledger"));
          std::ignore = new_panel_->Show();
        } break;
        default:
          break;
      }
    } break;
    case m_locked_answer: {
      if (msg->GetInt32("which", 0) == 0) {
        std::ignore = PostMessage(kQuitRequested);
        return;
      }
      show_main_window(pending_file_, true);
    } break;
    default:
      BApplication::MessageReceived(msg);
  }
}

void App::ReadyToRun() {
  const std::filesystem::path path = user_settings_directory() / "CapitalBe";
  std::error_code error;
  std::filesystem::create_directories(path, error);

  settings_path() = path;
  load_preferences();

  if (!file_.empty()) {
    show_main_window(file_);
    return;
  }

  std::string alert_text;
  if (auto last_file = preferences().FindString("lastfile");
      last_file.has_value()) {
    const std::filesystem::path last(
        std::u8string(last_file->begin(), last_file->end()));
    if (std::filesystem::exists(last, error)) {
      show_main_window(last);
    } else {
      alert_text = B_TRANSLATE(
          "CapitalBe couldn't find the last open ledger at '%filename%'.\n");
      replace_all(alert_text, "%filename%", std::string(*last_file));
      show_alert(alert_text);
    }
  } else {  // "lastfile" wasn't set in previous CapitalBe versions
    const std::filesystem::path last =
        path / "MyAccountData";  // this file was used back then
    if (std::filesystem::exists(last, error)) {
      show_main_window(last);
    } else {  // looks like it's our first launch
      alert_text = B_TRANSLATE(
          "Welcome to CapitalBe!\n\n"
          "There appears to be no 'ledger' where all your accounts and "
          "transactions "
          "are saved. You can open an existing ledger, or create a new "
          "ledger.\n");
      show_alert(alert_text);
    }
  }
}

bool App::is_file_locked(const std::filesystem::path& path) {
  return is_ledger_locked(path);
}

void App::show_alert(const std::string& text) {
  auto alert = std::make_unique<BAlert>(
      B_TRANSLATE("CapitalBe"), text, B_TRANSLATE("Cancel"),
      B_TRANSLATE("Open ledger"), B_TRANSLATE("Create new ledger"),
      BButtonWidth::AsUsual, BButtonSpacing::Offset, BAlertType::Info);
  alert->SetShortcut(0, keys::kEscape);
  std::ignore = BAlert::Go(
      std::move(alert),
      std::make_unique<BInvoker>(std::make_unique<BMessage>(m_welcome_answer),
                                 BMessenger(this)));
}

void App::show_main_window(const std::filesystem::path& path,
                           bool lock_checked) {
  if (!lock_checked && is_file_locked(path)) {
    std::string text(
        B_TRANSLATE("The ledger '%filename%' appears to be already open.\n"
                    "Entering data into the same ledger in parallel will "
                    "probably lead to data loss.\n"));
    replace_all(text, "%filename%", path.filename().string());
    auto alert = std::make_unique<BAlert>(
        B_TRANSLATE("CapitalBe"), text, B_TRANSLATE("Cancel"),
        B_TRANSLATE("Open ledger"), std::string_view(), BButtonWidth::AsUsual,
        BButtonSpacing::Offset, BAlertType::Warning);
    alert->SetShortcut(0, keys::kEscape);
    pending_file_ = path;
    std::ignore = BAlert::Go(
        std::move(alert),
        std::make_unique<BInvoker>(std::make_unique<BMessage>(m_locked_answer),
                                   BMessenger(this)));
    return;
  }

  if (main_window_.IsValid()) {
    // Haiku locked the old window and quit it; NewGUI's windows are told
    // through their messenger. Waiting for the reply keeps the order of
    // the original: the old window has closed its ledger before the new
    // one opens it. (Not kQuitRequested: the window would ask the
    // application to quit as well.)
    BMessage reply;
    std::ignore = main_window_.SendMessage(BMessage(m_close_ledger), &reply);
    main_window_ = BMessenger();
  }

  const gfx::Rect win_frame = preferences().GetRect(
      "mainframe", gfx::Rect{.x0 = 100, .y0 = 100, .x1 = 721, .y1 = 661});

  auto window = std::make_unique<MainWindow>(win_frame, path);
  window->MoveOnScreen();
  window->Show();
  if (auto messenger = BLooper::Run(std::move(window)); messenger.has_value()) {
    main_window_ = *messenger;
  }
}

}  // namespace capitalbe_app
