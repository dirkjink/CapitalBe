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

class RegisterView;

static const char kApplicationSignature[] = "application/x-vnd.wgp-CapitalBe";
static const char kLedgerMimeType[] = "application/x-vnd.wgp-CapitalBe-ledger";
static const char kIssuesURL[] =
    "https://github.com/HaikuArchives/CapitalBe/issues/";

enum {
  M_FILE_NEW = 1000,
  M_FILE_OPEN,
  M_FILE_BACKUP,

  M_REPORT_BUG,
  M_FOCUS_FILTER,

  M_SHOW_NEW_ACCOUNT,
  M_IMPORT_ACCOUNT,
  M_SHOW_IMPORT_PANEL,
  M_SHOW_EXPORT_PANEL,
  M_EXPORT_ACCOUNT,
  M_DELETE_ACCOUNT,
  M_HIDE_ACCOUNT,
  M_SHOW_RECONCILE_WINDOW,
  M_SHOW_BUDGET_WINDOW,
  M_SHOW_CATEGORY_WINDOW,
  M_RECONCILE_ACCOUNT,
  M_PREVIOUS_ACCOUNT,
  M_NEXT_ACCOUNT,
  M_CLOSE_ACCOUNT,

  M_PREVIOUS_TRANSACTION,
  M_NEXT_TRANSACTION,
  M_FIRST_TRANSACTION,
  M_LAST_TRANSACTION,

  M_SPLIT_TRANSACTION,
  M_EDIT_TRANSACTION,
  M_DELETE_TRANSACTION,
  M_SCHEDULE_TRANSACTION,
  M_ENTER_TRANSFER,
  M_CONTEXT_CLOSE,
  M_USE_FOR_FILTER,
  M_USE_TRANSACTION,

  M_SHOW_REPORTS_WINDOW,
  M_SHOW_OPTIONS_WINDOW,
  M_SHOW_SCHEDULED_WINDOW,
  M_RUN_SCHEDULED_TRANSACTIONS,
  M_FILTER = 'filt',
  M_SET_FILTER,

  // NewGUI port: App closes the ledger of the main window (and waits for
  // the reply) before it opens another one
  M_CLOSE_LEDGER = 'clld',
  // the answer of the asynchronous "Really delete account?" alert
  M_DELETE_ACCOUNT_CONFIRMED = 'dacc',
  // a ledger of the "Open recent" menu, in "paths"
  M_OPEN_RECENT = 'orec',
};

// NewGUI port: the system's file dialogs have no BRefFilter, and other
// systems no MIME type attribute; a ledger is recognized by its content, an
// SQLite 3 database (and the panels filter by the extension).
class LedgerFileFilter {
 public:
  bool IsValid(const std::filesystem::path& path) const;
};

// NewGUI port: the lock that Haiku kept in the attribute "filelock" of the
// ledger is a file beside it, <ledger>.lock, as other systems have no
// attributes everywhere.
std::filesystem::path LedgerLockPath(const std::filesystem::path& ledger);
bool IsLedgerLocked(const std::filesystem::path& ledger);

class MainWindow : public ngui::BWindow, public Observer {
 public:
  MainWindow(ngui::gfx::Rect frame, const std::filesystem::path& lastFile);
  ~MainWindow();

  bool QuitRequested() override;
  void MessageReceived(ngui::BMessage* msg) override;
  void Zoom(ngui::gfx::Point origin, float width, float height) override;

  void HandleNotify(const uint64& value, const ngui::BMessage* msg) override;
  void OpenAbout();

 private:
  std::string _GenerateFileName();
  void _GetFileSettings(ngui::gfx::Rect* winFrame, int32* selectAcc);
  void _SetFileSettings();

  void _LoadData();
  void _SetFileLock(bool state);
  void _CloseLedger();
  std::unique_ptr<ngui::BMenu> _RecentLedgersMenu();
  void _AddRecentLedger();

  void _CreateTransfer(ngui::BMessage* msg);

  RegisterView* fRegisterView;
  std::unique_ptr<ngui::BFilePanel> fNewPanel, fOpenPanel, fImportPanel,
      fExportPanel;

  std::filesystem::path fLastFile;
  ngui::BMenuItem* fAccountClosedItem;
  std::unique_ptr<ngui::BMessageRunner> fRunner;

  ngui::gfx::Rect fFrameBeforeZoom;
  bool fIsZoomed;
  bool fLedgerClosed;
};
