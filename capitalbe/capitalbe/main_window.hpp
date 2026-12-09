/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  dospuntos (Johan Wagenheim)
 *  humdinger (Joachim Seemer)
 *  n0toose (Panagiotis Vasilopoulos)
 */
#pragma once

#include <capitalbe/database.hpp>
#include <capitalbe/notifier.hpp>

#include <ngui/Application.h>
#include <ngui/FilePanel.h>
#include <ngui/Menu.h>
#include <ngui/MenuItem.h>
#include <ngui/Message.h>
#include <ngui/MessageRunner.h>
#include <ngui/Window.h>

#include <filesystem>
#include <memory>
#include <string>

namespace capitalbe_app {

class RegisterView;

static const char application_signature[] = "application/x-vnd.wgp-CapitalBe";
static const char ledger_mime_type[] = "application/x-vnd.wgp-CapitalBe-ledger";
static const char issues_url[] =
    "https://github.com/HaikuArchives/CapitalBe/issues/";

enum {
  m_file_new = 1000,
  m_file_open,
  m_file_backup,

  m_report_bug,
  m_focus_filter,

  m_show_new_account,
  m_import_account,
  m_show_import_panel,
  m_show_export_panel,
  m_export_account,
  m_delete_account,
  m_hide_account,
  m_show_reconcile_window,
  m_show_budget_window,
  m_show_category_window,
  m_reconcile_account,
  m_previous_account,
  m_next_account,
  m_close_account,

  m_previous_transaction,
  m_next_transaction,
  m_first_transaction,
  m_last_transaction,

  m_split_transaction,
  m_edit_transaction,
  m_delete_transaction,
  m_schedule_transaction,
  m_enter_transfer,
  m_context_close,
  m_use_for_filter,
  m_use_transaction,

  m_show_reports_window,
  m_show_options_window,
  m_show_scheduled_window,
  m_run_scheduled_transactions,
  m_filter = 'filt',
  m_set_filter,

  // NewGUI port: App closes the ledger of the main window (and waits for
  // the reply) before it opens another one
  m_close_ledger = 'clld',
  // the answer of the asynchronous "Really delete account?" alert
  m_delete_account_confirmed = 'dacc',
  // a ledger of the "Open recent" menu, in "paths"
  m_open_recent = 'orec',
};

// NewGUI port: the system's file dialogs have no BRefFilter, and other
// systems no MIME type attribute; a ledger is recognized by its content, an
// SQLite 3 database (and the panels filter by the extension).
class LedgerFileFilter {
 public:
  [[nodiscard]] bool is_valid(const std::filesystem::path& path) const;
};

// NewGUI port: the lock that Haiku kept in the attribute "filelock" of the
// ledger is a file beside it, <ledger>.lock, as other systems have no
// attributes everywhere.
std::filesystem::path ledger_lock_path(const std::filesystem::path& ledger);
bool is_ledger_locked(const std::filesystem::path& ledger);

class MainWindow : public ngui::BWindow, public Observer {
 public:
  MainWindow(ngui::gfx::Rect frame, const std::filesystem::path& last_file);
  ~MainWindow() override;

  bool QuitRequested() override;
  void MessageReceived(ngui::BMessage* msg) override;
  void Zoom(ngui::gfx::Point origin, float width, float height) override;

  void handle_notify(const uint64& value, const ngui::BMessage* msg) override;
  void open_about();

 private:
  std::string generate_file_name();
  void get_file_settings(ngui::gfx::Rect* win_frame, int32* select_acc);
  void set_file_settings();

  void load_data();
  void set_file_lock(bool state);
  void close_ledger();
  std::unique_ptr<ngui::BMenu> recent_ledgers_menu();
  void add_recent_ledger();

  void create_transfer(ngui::BMessage* msg);

  RegisterView* register_view_;
  std::unique_ptr<ngui::BFilePanel> new_panel_, open_panel_, import_panel_,
      export_panel_;

  std::filesystem::path last_file_;
  ngui::BMenuItem* account_closed_item_;
  std::unique_ptr<ngui::BMessageRunner> runner_;

  ngui::gfx::Rect frame_before_zoom_;
  bool is_zoomed_{false};
  bool ledger_closed_{false};
};

}  // namespace capitalbe_app
