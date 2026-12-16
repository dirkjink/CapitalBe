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

#include <libngui/app_defs.hpp>
#include <libngui/application.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/invoker.hpp>
#include <libngui/locale/catalog.hpp>
#include <libngui/looper.hpp>
#include <libngui/messenger.hpp>
#include <libngui/widgets/alert.hpp>
#include <libngui/widgets/file_panel.hpp>

#include <cstdio>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <system_error>
#include <tuple>
#include <utility>

// The context of LIBNGUI_TRANSLATE() in this file.
constexpr const char* translation_context = "App";

using namespace ngui;

namespace capitalbe_app {

App::App(int argc, char** argv)
    : Application(application_signature, argc, argv) {
  open_panel_ = std::make_unique<widgets::FilePanel>(
      widgets::FilePanelMode::open, Messenger(this), std::string_view(),
      widgets::NodeFlavor::file, false, std::make_unique<Message>(m_file_open));
  open_panel_->add_filter(LIBNGUI_TRANSLATE("CapitalBe ledger"), "*");
  new_panel_ = std::make_unique<widgets::FilePanel>(
      widgets::FilePanelMode::save, Messenger(this), std::string_view(),
      widgets::NodeFlavor::file, false, std::make_unique<Message>(m_file_new));
}

App::~App() { save_preferences(); }

void App::about_requested() {
  // NewGUI has no BAboutWindow (no "app parts"): an alert with the same text
  std::string text = "CapitalBe ";
  text += CAPITALBE_VERSION;
  text += "\n\n";
  text += LIBNGUI_TRANSLATE(
      "CapitalBe is a simple application to keep track of your personal "
      "finances.");
  text += "\n\nCopyright 2009 DarkWyrm\n";
  text += LIBNGUI_TRANSLATE("Distributed under the terms of the MIT License.");
  text += "\nhttps://github.com/HaikuArchives/CapitalBe\n\n";
  text += LIBNGUI_TRANSLATE("Written by:");
  text +=
      "\nDarkWyrm, Humdinger, Johan Wagenheim, Raefaldhi Amartya Junior, "
      "waddlesplash\n\n";
  text += LIBNGUI_TRANSLATE("Special thanks:");
  text +=
      "\nDavidmp (Catalan translation)\n"
      "tmtfx (Friaulian translation)\n"
      "Humdinger (German and Australian/British/Canadian translation)\n"
      "Johan Wagenheim (Norwegian translation)\n"
      "Tanausú Gómez, Pintaio and cafeina (Spanish translation)\n"
      "Emir Sarı (Turkish translation)";
  std::ignore = widgets::Alert::go(std::make_unique<widgets::Alert>(
      LIBNGUI_TRANSLATE("About CapitalBe"), text, LIBNGUI_TRANSLATE("OK"),
      std::string_view(), std::string_view(), ButtonWidth::as_usual,
      widgets::AlertType::info));
}

void App::refs_received(Message* msg) {
  if (auto path = msg->find_string("paths"); path.has_value()) {
    file_ = std::filesystem::path(std::u8string(path->begin(), path->end()));
    // If we're launching ready_to_run() is executed
    if (!is_launching()) {
      show_main_window(file_);
    }
  }
}

void App::argv_received(std::span<const std::string> arguments) {
  if (arguments.empty()) {
    return;
  }
  const std::string& first = arguments.front();
  file_ = std::filesystem::path(std::u8string(first.begin(), first.end()));
  if (!is_launching()) {
    show_main_window(file_);
  }
}

void App::message_received(Message* msg) {
  switch (msg->what) {
    case m_quit_now: {
      quit();
    } break;
    case m_file_new: {
      auto directory = msg->find_string("directory");
      auto name = msg->find_string("name");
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
    case msg_simple_data:
    case m_file_open: {
      if (auto found = msg->find_string("paths"); found.has_value()) {
        const std::filesystem::path path(
            std::u8string(found->begin(), found->end()));
        if (!LedgerFileFilter::is_valid(path)) {
          std::string text(LIBNGUI_TRANSLATE(
              "The file '%filename%' appears not to be a CapitalBe ledger.\n"
              "Or it doesn't have the 'CapitalBe ledger' filetype.\n"));
          replace_all(text, "%filename%", path.filename().string());
          std::ignore = widgets::Alert::go(std::make_unique<widgets::Alert>(
              LIBNGUI_TRANSLATE("CapitalBe"), text, LIBNGUI_TRANSLATE("OK"),
              std::string_view(), std::string_view(), ButtonWidth::as_usual,
              widgets::ButtonSpacing::offset, widgets::AlertType::info));
          return;
        }
        show_main_window(path);
      }
    } break;
    case m_welcome_answer: {
      switch (msg->get_int32("which", 0)) {
        case 0: {
          std::ignore = post_message(msg_quit_requested);
        } break;
        case 1: {
          open_panel_->set_title(LIBNGUI_TRANSLATE("CapitalBe: Open ledger"));
          std::ignore = open_panel_->show();
        } break;
        case 2: {
          new_panel_->set_title(
              LIBNGUI_TRANSLATE("CapitalBe: Create new ledger"));
          std::ignore = new_panel_->show();
        } break;
        default:
          break;
      }
    } break;
    case m_locked_answer: {
      if (msg->get_int32("which", 0) == 0) {
        std::ignore = post_message(msg_quit_requested);
        return;
      }
      show_main_window(pending_file_, true);
    } break;
    default:
      Application::message_received(msg);
  }
}

void App::ready_to_run() {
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
  if (auto last_file = preferences().find_string("lastfile");
      last_file.has_value()) {
    const std::filesystem::path last(
        std::u8string(last_file->begin(), last_file->end()));
    if (std::filesystem::exists(last, error)) {
      show_main_window(last);
    } else {
      alert_text = LIBNGUI_TRANSLATE(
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
      alert_text = LIBNGUI_TRANSLATE(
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
  auto alert = std::make_unique<widgets::Alert>(
      LIBNGUI_TRANSLATE("CapitalBe"), text, LIBNGUI_TRANSLATE("Cancel"),
      LIBNGUI_TRANSLATE("Open ledger"), LIBNGUI_TRANSLATE("Create new ledger"),
      ButtonWidth::as_usual, widgets::ButtonSpacing::offset,
      widgets::AlertType::info);
  alert->set_shortcut(0, keys::escape);
  std::ignore = widgets::Alert::go(
      std::move(alert),
      std::make_unique<Invoker>(std::make_unique<Message>(m_welcome_answer),
                                Messenger(this)));
}

void App::show_main_window(const std::filesystem::path& path,
                           bool lock_checked) {
  if (!lock_checked && is_file_locked(path)) {
    std::string text(LIBNGUI_TRANSLATE(
        "The ledger '%filename%' appears to be already open.\n"
        "Entering data into the same ledger in parallel will "
        "probably lead to data loss.\n"));
    replace_all(text, "%filename%", path.filename().string());
    auto alert = std::make_unique<widgets::Alert>(
        LIBNGUI_TRANSLATE("CapitalBe"), text, LIBNGUI_TRANSLATE("Cancel"),
        LIBNGUI_TRANSLATE("Open ledger"), std::string_view(),
        ButtonWidth::as_usual, widgets::ButtonSpacing::offset,
        widgets::AlertType::warning);
    alert->set_shortcut(0, keys::escape);
    pending_file_ = path;
    std::ignore = widgets::Alert::go(
        std::move(alert),
        std::make_unique<Invoker>(std::make_unique<Message>(m_locked_answer),
                                  Messenger(this)));
    return;
  }

  if (main_window_.is_valid()) {
    // Haiku locked the old window and quit it; NewGUI's windows are told
    // through their messenger. Waiting for the reply keeps the order of
    // the original: the old window has closed its ledger before the new
    // one opens it. (Not msg_quit_requested: the window would ask the
    // application to quit as well.)
    Message reply;
    std::ignore = main_window_.send_message(Message(m_close_ledger), &reply);
    main_window_ = Messenger();
  }

  const gfx::Rect win_frame =
      preferences().get_rect("mainframe", gfx::Rect{100, 100, 721, 661});

  auto window = std::make_unique<MainWindow>(win_frame, path);
  window->move_on_screen();
  window->show();
  if (auto messenger = Looper::run(std::move(window)); messenger.has_value()) {
    main_window_ = *messenger;
  }
}

}  // namespace capitalbe_app
