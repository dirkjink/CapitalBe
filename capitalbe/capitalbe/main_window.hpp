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

#include <libngui/application.hpp>
#include <libngui/message.hpp>
#include <libngui/message_runner.hpp>
#include <libngui/widgets/file_panel.hpp>
#include <libngui/widgets/menu.hpp>
#include <libngui/widgets/menu_item.hpp>
#include <libngui/window.hpp>

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

namespace capitalbe_app {

class Account;
class RegisterView;

inline constexpr std::string_view application_signature =
    "application/x-vnd.wgp-CapitalBe";
inline constexpr const char* issues_url =
    "https://github.com/HaikuArchives/CapitalBe/issues/";

// NewGUI port: App closes the ledger of the main window (and waits for
// the reply) before it opens another one
// the answer of the asynchronous "Really delete account?" alert
// a ledger of the "Open recent" menu, in "paths"
inline constexpr std::uint32_t m_file_new = 1000;
inline constexpr std::uint32_t m_file_open = m_file_new + 1;
inline constexpr std::uint32_t m_file_backup = m_file_open + 1;
inline constexpr std::uint32_t m_report_bug = m_file_backup + 1;
inline constexpr std::uint32_t m_focus_filter = m_report_bug + 1;
inline constexpr std::uint32_t m_show_new_account = m_focus_filter + 1;
inline constexpr std::uint32_t m_import_account = m_show_new_account + 1;
inline constexpr std::uint32_t m_show_import_panel = m_import_account + 1;
inline constexpr std::uint32_t m_show_export_panel = m_show_import_panel + 1;
inline constexpr std::uint32_t m_export_account = m_show_export_panel + 1;
inline constexpr std::uint32_t m_delete_account = m_export_account + 1;
inline constexpr std::uint32_t m_hide_account = m_delete_account + 1;
inline constexpr std::uint32_t m_show_reconcile_window = m_hide_account + 1;
inline constexpr std::uint32_t m_show_budget_window =
    m_show_reconcile_window + 1;
inline constexpr std::uint32_t m_show_category_window =
    m_show_budget_window + 1;
inline constexpr std::uint32_t m_reconcile_account = m_show_category_window + 1;
inline constexpr std::uint32_t m_previous_account = m_reconcile_account + 1;
inline constexpr std::uint32_t m_next_account = m_previous_account + 1;
inline constexpr std::uint32_t m_close_account = m_next_account + 1;
inline constexpr std::uint32_t m_previous_transaction = m_close_account + 1;
inline constexpr std::uint32_t m_next_transaction = m_previous_transaction + 1;
inline constexpr std::uint32_t m_first_transaction = m_next_transaction + 1;
inline constexpr std::uint32_t m_last_transaction = m_first_transaction + 1;
inline constexpr std::uint32_t m_split_transaction = m_last_transaction + 1;
inline constexpr std::uint32_t m_edit_transaction = m_split_transaction + 1;
inline constexpr std::uint32_t m_delete_transaction = m_edit_transaction + 1;
inline constexpr std::uint32_t m_schedule_transaction =
    m_delete_transaction + 1;
inline constexpr std::uint32_t m_enter_transfer = m_schedule_transaction + 1;
inline constexpr std::uint32_t m_context_close = m_enter_transfer + 1;
inline constexpr std::uint32_t m_use_for_filter = m_context_close + 1;
inline constexpr std::uint32_t m_use_transaction = m_use_for_filter + 1;
inline constexpr std::uint32_t m_show_reports_window = m_use_transaction + 1;
inline constexpr std::uint32_t m_show_options_window =
    m_show_reports_window + 1;
inline constexpr std::uint32_t m_show_scheduled_window =
    m_show_options_window + 1;
inline constexpr std::uint32_t m_run_scheduled_transactions =
    m_show_scheduled_window + 1;
inline constexpr std::uint32_t m_filter = ngui::four_char_code("filt");
inline constexpr std::uint32_t m_set_filter = m_filter + 1;
inline constexpr std::uint32_t m_close_ledger = ngui::four_char_code("clld");
inline constexpr std::uint32_t m_delete_account_confirmed =
    ngui::four_char_code("dacc");
inline constexpr std::uint32_t m_open_recent = ngui::four_char_code("orec");

// NewGUI port: the system's file dialogs have no BRefFilter, and other
// systems no MIME type attribute; a ledger is recognized by its content, an
// SQLite 3 database (and the panels filter by the extension).
class LedgerFileFilter {
 public:
  [[nodiscard]] static bool is_valid(const std::filesystem::path& path);
};

// NewGUI port: the lock that Haiku kept in the attribute "filelock" of the
// ledger is a file beside it, <ledger>.lock, as other systems have no
// attributes everywhere.
std::filesystem::path ledger_lock_path(const std::filesystem::path& ledger);
bool is_ledger_locked(const std::filesystem::path& ledger);

class MainWindow : public ngui::Window, public Observer {
 public:
  MainWindow(ngui::gfx::Rect frame, const std::filesystem::path& last_file);
  ~MainWindow() override;
  MainWindow(const MainWindow&) = delete;
  MainWindow(MainWindow&&) = delete;
  MainWindow& operator=(const MainWindow&) = delete;
  MainWindow& operator=(MainWindow&&) = delete;

  bool quit_requested() override;
  void message_received(ngui::Message* msg) override;
  void zoom(ngui::gfx::Point origin, float width, float height) override;

  void handle_notify(const std::uint64_t& value,
                     const ngui::Message* msg) override;
  void open_about();

 private:
  std::string generate_file_name();
  void get_file_settings(ngui::gfx::Rect* win_frame, std::int32_t* select_acc);
  void set_file_settings();

  void load_data();
  void set_file_lock(bool state);
  void close_ledger();
  static std::unique_ptr<ngui::widgets::Menu> recent_ledgers_menu();
  void add_recent_ledger();

  static void create_transfer(ngui::Message* msg);

  // message_received() cases
  void handle_show_account_settings(Account* acc);
  void handle_delete_account(const Account* acc);
  void handle_previous_account(Account* acc);
  void handle_next_account(Account* acc);
  void handle_delete_transaction(const Account* acc);
  void handle_enter_transfer();
  void handle_edit_transaction(Account* acc);
  void handle_use_transaction(const Account* acc);
  void handle_schedule_transaction(const Account* acc);
  void handle_show_reconcile_window(Account* acc);
  void handle_neg_color_changed();

  RegisterView* register_view_;
  std::unique_ptr<ngui::widgets::FilePanel> new_panel_, open_panel_,
      import_panel_, export_panel_;

  std::filesystem::path last_file_;
  ngui::widgets::MenuItem* account_closed_item_;
  std::unique_ptr<ngui::MessageRunner> runner_;

  ngui::gfx::Rect frame_before_zoom_;
  bool is_zoomed_{false};
  bool ledger_closed_{false};
};

}  // namespace capitalbe_app
