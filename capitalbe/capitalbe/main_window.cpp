/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  bitigchi (Emir Sari)
 *  dospuntos (Johan Wagenheim)
 *  humdinger (Joachim Seemer)
 *  n0toose (Panagiotis Vasilopoulos)
 *  raefaldhia (Raefaldhi Amartya Junior)
 *
 * NewGUI port: the other windows run on their own threads (ShowWindow());
 * alerts answer through messages; the settings Haiku kept in attributes of
 * the ledger file (window frame, zoom, selected account, the lock) are in
 * the preferences and in a lock file beside the ledger; the recent ledgers
 * are an own submenu (no BRecentFilesList).
 */
#include <capitalbe/main_window.hpp>

#include <ngui/Alert.h>
#include <ngui/AppDefs.h>
#include <ngui/Catalog.h>
#include <ngui/Invoker.h>
#include <ngui/LayoutBuilder.h>
#include <ngui/LayoutUtils.h>
#include <ngui/ListView.h>
#include <ngui/Looper.h>
#include <ngui/MenuBar.h>
#include <ngui/Messenger.h>

#include <array>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <system_error>

#include <capitalbe/account_settings_window.hpp>
#include <capitalbe/budget_window.hpp>
#include <capitalbe/category_window.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/filter_view.hpp>
#include <capitalbe/help.hpp>
#include <capitalbe/icon_menu_item.hpp>
#include <capitalbe/pref_window.hpp>
#include <capitalbe/preferences.hpp>
#include <capitalbe/reconcile_window.hpp>
#include <capitalbe/register_view.hpp>
#include <capitalbe/report_window.hpp>
#include <capitalbe/schedule_add_window.hpp>
#include <capitalbe/schedule_list_window.hpp>
#include <capitalbe/scheduled_executor.hpp>
#include <capitalbe/transaction_edit_window.hpp>
#include <capitalbe/transfer_window.hpp>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "MainWindow"

using namespace ngui;

// #define TEST
// #define NOSAVE

namespace {

// Shows \a window centered in \a frame on its own thread (Haiku:
// new Window(); window->CenterIn(frame); window->Show()).
void ShowCentered(std::unique_ptr<BWindow> window, const gfx::Rect& frame) {
  window->CenterIn(frame);
  window->Show();
  (void)BLooper::Run(std::move(window));
}

// Shows \a window where it is.
void ShowWindow(std::unique_ptr<BWindow> window) {
  window->Show();
  (void)BLooper::Run(std::move(window));
}

std::string PathString(const std::filesystem::path& path) {
  const std::u8string utf8 = path.u8string();
  return std::string(utf8.begin(), utf8.end());
}

std::filesystem::path PathFromString(std::string_view string) {
  return std::filesystem::path(std::u8string(string.begin(), string.end()));
}

// The settings of a ledger (Haiku: attributes of the file) are fields of the
// preferences, named after the setting and the ledger's path.
std::string LedgerKey(const char* setting,
                      const std::filesystem::path& ledger) {
  return std::string(setting) + ":" + PathString(ledger);
}

const int32 kMaxRecentLedgers = 9;

}  // namespace

bool LedgerFileFilter::IsValid(const std::filesystem::path& path) const {
  std::error_code error;
  if (!std::filesystem::is_regular_file(path, error)) {
    return false;
  }

  // allow the fixed filename of old CapitalBe versions, just in case...
  if (path.filename() == "MyAccountData") {
    return true;
  }

  // a ledger is an SQLite 3 database
  static const char kSQLiteHeader[] = "SQLite format 3";
  std::array<char, sizeof(kSQLiteHeader)> header{};
  std::ifstream file(path, std::ios::binary);
  if (!file.read(header.data(), header.size())) {
    return false;
  }
  return std::memcmp(header.data(), kSQLiteHeader, sizeof(kSQLiteHeader)) == 0;
}

std::filesystem::path LedgerLockPath(const std::filesystem::path& ledger) {
  std::filesystem::path lock = ledger;
  lock += ".lock";
  return lock;
}

bool IsLedgerLocked(const std::filesystem::path& ledger) {
  std::error_code error;
  return std::filesystem::exists(LedgerLockPath(ledger), error);
}

MainWindow::MainWindow(gfx::Rect frame, const std::filesystem::path& lastFile)
    : BWindow(frame, std::string_view(), BWindowLook::Document,
              BWindowFlag::AutoUpdateSizeLimits),
      fLastFile(lastFile),
      fFrameBeforeZoom(frame),
      fIsZoomed(false),
      fLedgerClosed(false) {
  std::string title = B_TRANSLATE("CapitalBe");
  title += ": ";
  title += PathString(lastFile.filename());
  SetTitle(title);

  gNegativeColor = gPreferences.GetColor("negativecolor", FailureColor());

  int32 selectAcc = 0;
  _GetFileSettings(&fFrameBeforeZoom, &selectAcc);

  AddShortcut(keys::kHome, BModifier::Command,
              std::make_unique<BMessage>(M_FIRST_TRANSACTION));
  AddShortcut(keys::kEnd, BModifier::Command,
              std::make_unique<BMessage>(M_LAST_TRANSACTION));

  SetSizeLimits(520, 30000, 290, 30000);
  if (frame.Width() < 520) {
    ResizeBy(520 - frame.Width(), 0);
  }
  if (frame.Height() < 260) {
    ResizeBy(0, 260 - frame.Height());
  }

  auto bar = std::make_unique<BMenuBar>("keybar");

  auto menu = std::make_unique<BMenu>(B_TRANSLATE("CapitalBe"));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Settings" B_UTF8_ELLIPSIS),
      std::make_unique<BMessage>(M_SHOW_OPTIONS_WINDOW), ','));
  menu->AddSeparatorItem();
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Go to filter"), std::make_unique<BMessage>(M_FOCUS_FILTER),
      'F'));
  auto clearFilterItem = std::make_unique<BMenuItem>(
      B_TRANSLATE("Clear filter"), std::make_unique<BMessage>(M_CLEAR_FILTER),
      'L');
  BMenuItem* clearFilter = clearFilterItem.get();
  menu->AddItem(std::move(clearFilterItem));
  menu->AddSeparatorItem();
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Help" B_UTF8_ELLIPSIS), std::make_unique<BMessage>(M_HELP)));
  menu->AddItem(
      std::make_unique<BMenuItem>(B_TRANSLATE("Report a bug" B_UTF8_ELLIPSIS),
                                  std::make_unique<BMessage>(M_REPORT_BUG)));
  auto item =
      std::make_unique<BMenuItem>(B_TRANSLATE("About CapitalBe"),
                                  std::make_unique<BMessage>(kAboutRequested));
  item->SetTarget(AppMessenger());
  menu->AddItem(std::move(item));
  menu->AddSeparatorItem();
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Quit"), std::make_unique<BMessage>(kQuitRequested), 'Q'));

  // Haiku showed the application's icon as the title of this menu
  // (IconMenuItem with the app signature); NewGUI has no app icons, so it
  // is titled with the name.
  bar->AddItem(std::make_unique<BMenuItem>(std::move(menu)));

  menu = std::make_unique<BMenu>(B_TRANSLATE("Ledger"));

  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Categories" B_UTF8_ELLIPSIS),
      std::make_unique<BMessage>(M_SHOW_CATEGORY_WINDOW)));
  menu->AddSeparatorItem();
  menu->AddItem(
      std::make_unique<BMenuItem>(B_TRANSLATE("New ledger" B_UTF8_ELLIPSIS),
                                  std::make_unique<BMessage>(M_FILE_NEW)));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Open" B_UTF8_ELLIPSIS),
      std::make_unique<BMessage>(M_FILE_OPEN), 'O'));
  // Haiku: BRecentFilesList; here the last ledgers from the preferences
  menu->AddItem(std::make_unique<BMenuItem>(_RecentLedgersMenu()));
  menu->AddSeparatorItem();

  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Import from QIF file" B_UTF8_ELLIPSIS),
      std::make_unique<BMessage>(M_SHOW_IMPORT_PANEL)));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Export to QIF file" B_UTF8_ELLIPSIS),
      std::make_unique<BMessage>(M_SHOW_EXPORT_PANEL)));
  bar->AddItem(std::make_unique<BMenuItem>(std::move(menu)));

  menu = std::make_unique<BMenu>(B_TRANSLATE("Account"));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Reconcile" B_UTF8_ELLIPSIS),
      std::make_unique<BMessage>(M_SHOW_RECONCILE_WINDOW), 'R'));
  menu->AddSeparatorItem();
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("New" B_UTF8_ELLIPSIS),
      std::make_unique<BMessage>(M_SHOW_NEW_ACCOUNT)));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Delete" B_UTF8_ELLIPSIS),
      std::make_unique<BMessage>(M_DELETE_ACCOUNT)));
  auto closedItem = std::make_unique<BMenuItem>(
      B_TRANSLATE("Close"), std::make_unique<BMessage>(M_CLOSE_ACCOUNT));
  fAccountClosedItem = closedItem.get();
  menu->AddItem(std::move(closedItem));
  menu->AddSeparatorItem();
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Settings" B_UTF8_ELLIPSIS),
      std::make_unique<BMessage>(M_SHOW_ACCOUNT_SETTINGS)));
  menu->AddSeparatorItem();
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Previous"), std::make_unique<BMessage>(M_PREVIOUS_ACCOUNT),
      keys::kUpArrow, BModifier::Command | BModifier::Shift));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Next"), std::make_unique<BMessage>(M_NEXT_ACCOUNT),
      keys::kDownArrow, BModifier::Command | BModifier::Shift));
  bar->AddItem(std::make_unique<BMenuItem>(std::move(menu)));

  menu = std::make_unique<BMenu>(B_TRANSLATE("Transaction"));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Edit" B_UTF8_ELLIPSIS),
      std::make_unique<BMessage>(M_EDIT_TRANSACTION), 'E'));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Use as filter"),
      std::make_unique<BMessage>(M_USE_FOR_FILTER), 'U'));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Use as new transaction"),
      std::make_unique<BMessage>(M_USE_TRANSACTION), 'N'));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Enter a transfer" B_UTF8_ELLIPSIS),
      std::make_unique<BMessage>(M_ENTER_TRANSFER), 'T'));
  menu->AddSeparatorItem();
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Delete"), std::make_unique<BMessage>(M_DELETE_TRANSACTION)));
  menu->AddSeparatorItem();
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Schedule this transaction" B_UTF8_ELLIPSIS),
      std::make_unique<BMessage>(M_SCHEDULE_TRANSACTION)));
  menu->AddSeparatorItem();
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Previous"),
      std::make_unique<BMessage>(M_PREVIOUS_TRANSACTION), keys::kUpArrow));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Next"), std::make_unique<BMessage>(M_NEXT_TRANSACTION),
      keys::kDownArrow));
  bar->AddItem(std::make_unique<BMenuItem>(std::move(menu)));

  menu = std::make_unique<BMenu>(B_TRANSLATE("Tools"));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Budget"), std::make_unique<BMessage>(M_SHOW_BUDGET_WINDOW)));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Reports"),
      std::make_unique<BMessage>(M_SHOW_REPORTS_WINDOW)));
  menu->AddSeparatorItem();
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Scheduled transactions"),
      std::make_unique<BMessage>(M_SHOW_SCHEDULED_WINDOW)));
  bar->AddItem(std::make_unique<BMenuItem>(std::move(menu)));

  // Help icon menu
  auto helpBar = std::make_unique<BMenuBar>("helpbar");
  {
    auto helpIcon = getHelpIcon();
    helpBar->AddItem(std::make_unique<IconMenuItem>(
        "", std::make_unique<BMessage>(M_HELP), helpIcon.get(), kMiniIconSize));
  }

  // We load the financial data before we create any of the views because the
  // notifications are not sent and startup time is *significantly* reduced
  _LoadData();
  _AddRecentLedger();

  auto registerView = std::make_unique<RegisterView>("registerview", selectAcc);
  fRegisterView = registerView.get();

  // File panels: the system's dialogs, with titles and start folders
  std::string temp = B_TRANSLATE("CapitalBe");
  temp += ": ";
  const std::string directory = PathString(fLastFile.parent_path());

  fNewPanel = std::make_unique<BFilePanel>(
      BFilePanelMode::Save, AppMessenger(), directory, BNodeFlavor::File, false,
      std::make_unique<BMessage>(M_FILE_NEW));
  fNewPanel->SetTitle(temp + B_TRANSLATE("New ledger"));

  fOpenPanel = std::make_unique<BFilePanel>(
      BFilePanelMode::Open, AppMessenger(), directory, BNodeFlavor::File, false,
      std::make_unique<BMessage>(M_FILE_OPEN));
  fOpenPanel->SetTitle(temp + B_TRANSLATE("Open ledger"));

  fImportPanel = std::make_unique<BFilePanel>(
      BFilePanelMode::Open, BMessenger(this), std::string_view(),
      BNodeFlavor::File, false, std::make_unique<BMessage>(M_IMPORT_ACCOUNT));
  fImportPanel->SetTitle(temp + B_TRANSLATE("Import"));
  fImportPanel->AddFilter("QIF", "qif");
  fImportPanel->AddFilter(B_TRANSLATE("All files"), "*");

  fExportPanel = std::make_unique<BFilePanel>(
      BFilePanelMode::Save, BMessenger(this), std::string_view(),
      BNodeFlavor::File, false, std::make_unique<BMessage>(M_EXPORT_ACCOUNT));
  fExportPanel->SetTitle(temp + B_TRANSLATE("Export"));

  SetNotifyTarget(this);
  gDatabase.AddObserver(this);

  BLayoutBuilder::Group<>(this, BOrientation::Vertical, kUseSmallSpacing)
      .SetInsets(0)
      .AddGroup(BOrientation::Horizontal, 0.0f)
      .Add(std::move(bar), 1.0f)
      .Add(std::move(helpBar), 0.0f)
      .End()
      .Add(std::move(registerView));

  clearFilter->SetTarget(
      BMessenger(FindView("registerview")->FindView("filterview")));

  MoveTo(fFrameBeforeZoom.LeftTop());
  ResizeTo(fFrameBeforeZoom.Width(), fFrameBeforeZoom.Height());

  // If file was zoomed when closing last, zoom it again at launch
  if (fIsZoomed) {
    fIsZoomed = false;
    BWindow::Zoom();
  }

  HandleScheduledTransactions();
  BMessage message(M_RUN_SCHEDULED_TRANSACTIONS);
  fRunner = std::make_unique<BMessageRunner>(
      BMessenger(this), message, std::chrono::seconds(30));  // Every 30 seconds
}

MainWindow::~MainWindow() { _CloseLedger(); }

void MainWindow::_CloseLedger() {
  if (fLedgerClosed) {
    return;
  }
  fLedgerClosed = true;

  _SetFileSettings();
  _SetFileLock(false);

  gDatabase.RemoveObserver(this);
}

bool MainWindow::QuitRequested() {
  prefsLock.Lock();
  (void)gPreferences.RemoveName("mainframe");
  (void)gPreferences.AddRect("mainframe", Frame());
  (void)gPreferences.RemoveName("lastfile");
  (void)gPreferences.AddString("lastfile", PathString(fLastFile));
  prefsLock.Unlock();

  (void)AppMessenger().SendMessage(kQuitRequested);
  return true;
}

void MainWindow::MessageReceived(BMessage* msg) {
  if (DispatchNotification(msg)) {
    return;
  }

  Account* acc = gDatabase.CurrentAccount();

  switch (msg->what) {
    case M_CLOSE_LEDGER: {
      // App opens another ledger: close this one before answering, so
      // that the app knows it is done, then quit without asking the
      // app to quit as well (QuitRequested() does that)
      _CloseLedger();
      (void)msg->SendReply(kReply);
      Quit();
      break;
    }
    case M_DELETE_ACCOUNT_CONFIRMED: {
      if (msg->GetInt32("which", 1) != 0 || !acc) {
        break;
      }

      int32 index = gDatabase.IndexOf(acc);

      if (gDatabase.CountAccounts() < 2) {  // deleting the last account
        gDatabase.SetCurrentAccount(-1);
        if (gDatabase.CurrentAccount() != NULL) {
          gDatabase.CurrentAccount()->SetCurrentTransaction(
              static_cast<uint32>(-1));
        }
      } else if (index == 0) {
        gDatabase.SetCurrentAccount(1);
      } else if (index > 0) {
        gDatabase.SetCurrentAccount(index - 1);
      }

      gDatabase.RemoveAccount(acc);
      break;
    }
    case M_FOCUS_FILTER: {
      BView* target =
          FindView("registerview")->FindView("filterview")->FindView("payee");
      target->MakeFocus(true);
      break;
    }
    case M_HELP: {
      openDocumentation("start.html", NULL);
      break;
    }
    case M_REPORT_BUG: {
      // Open issue tracker in browser
      OpenUrl(kIssuesURL);
      break;
    }
    case M_SHOW_NEW_ACCOUNT: {
      ShowCentered(std::make_unique<AccountSettingsWindow>(nullptr), Frame());
      break;
    }
    case M_SHOW_ACCOUNT_SETTINGS: {
      if (!acc) {
        break;
      }

      if (acc->IsClosed()) {
        ShowAlert(
            B_TRANSLATE("Closed account"),
            B_TRANSLATE("This account is closed, and the settings cannot be "
                        "edited. Please "
                        "reopen the account if you need to make changes."),
            BAlertType::Warning);
        break;
      }

      ShowCentered(std::make_unique<AccountSettingsWindow>(acc), Frame());
      break;
    }
    case M_DELETE_ACCOUNT: {
      if (!acc) {
        break;
      }

      uint32 scheduledTransactions =
          gDatabase.CountScheduledTransactions(static_cast<int>(acc->GetID()));
      std::string text;
      if (scheduledTransactions > 0) {
        // Haiku: BStringFormat with an ICU plural pattern
        text = Format(B_TRANSLATE_PLURAL("This account has %d scheduled "
                                         "transaction that will be removed.",
                                         "This account has %d scheduled "
                                         "transactions that will be removed.",
                                         scheduledTransactions),
                      static_cast<int>(scheduledTransactions));
        text += "\n\n";
      }

      text += B_TRANSLATE(
          "Once deleted, you will not be able to get back any data on this "
          "account.");

      // the answer comes as M_DELETE_ACCOUNT_CONFIRMED (Go() is asynchronous)
      (void)BAlert::Go(
          std::make_unique<BAlert>(B_TRANSLATE("Really delete account?"), text,
                                   B_TRANSLATE("Delete"), B_TRANSLATE("Cancel"),
                                   std::string_view(), BButtonWidth::AsUsual,
                                   BAlertType::Stop),
          std::make_unique<BInvoker>(
              std::make_unique<BMessage>(M_DELETE_ACCOUNT_CONFIRMED),
              BMessenger(this)));
      break;
    }
    case M_PREVIOUS_ACCOUNT: {
      if (gDatabase.CountAccounts() < 2) {
        break;
      }

      int32 index = gDatabase.IndexOf(acc);
      if (index < 1 || index > gDatabase.CountAccounts() - 1) {
        break;
      }

      // Because there is no way to call BListView::Select without generating a
      // selection notification firing, we have to hack a method to manually do
      // the selecting which then generates the proper notification instead of
      // tweaking the database via SetCurrentAccount. Man, I hate hacks
      // sometimes. :/
      fRegisterView->SelectAccount(index - 1);
      break;
    }
    case M_NEXT_ACCOUNT: {
      if (gDatabase.CountAccounts() < 2) {
        break;
      }

      int32 index = gDatabase.IndexOf(acc);
      if (index < 0 || index >= gDatabase.CountAccounts() - 1) {
        break;
      }

      // Because there is no way to call BListView::Select without generating a
      // selection notification firing, we have to hack a method to manually do
      // the selecting which then generates the proper notification instead of
      // tweaking the database via SetCurrentAccount. Man, I hate hacks
      // sometimes. :/
      fRegisterView->SelectAccount(index + 1);
      break;
    }
    case kSimpleData: {
      (void)AppMessenger().SendMessage(*msg);
      break;
    }
    case M_FILE_NEW: {
      (void)fNewPanel->Show();
      break;
    }
    case M_FILE_OPEN: {
      (void)fOpenPanel->Show();
      break;
    }
    case M_OPEN_RECENT: {
      // a ledger of the recent menu: the app opens it as from the panel
      BMessage open(M_FILE_OPEN);
      (void)open.AddString("paths",
                           msg->GetString("paths", std::string_view()));
      (void)AppMessenger().SendMessage(open);
      break;
    }
    case M_SHOW_IMPORT_PANEL: {
      (void)fImportPanel->Show();
      break;
    }
    case M_IMPORT_ACCOUNT: {
      auto found = msg->FindString("paths");
      if (!found.has_value()) {
        break;
      }
      const std::filesystem::path path = PathFromString(*found);

      if (!gDatabase.ImportFile(path)) {
        std::string errmsg(B_TRANSLATE(
            "Could not import the data in the file '%%FILENAME%%'"));
        ReplaceAll(errmsg, "%%FILENAME%%", PathString(path.filename()));
        ShowAlert(
            errmsg.c_str(),
            B_TRANSLATE(
                "This happens when the kind of file is not "
                "supported, when the file's data is damaged, or when you feed "
                "it a recipe for quiche."));
      }
      break;
    }
    case M_SHOW_EXPORT_PANEL: {
      fExportPanel->SetSaveText(_GenerateFileName());
      (void)fExportPanel->Show();
      break;
    }
    case M_EXPORT_ACCOUNT: {
      auto dir = msg->FindString("directory");
      auto name = msg->FindString("name");
      if (!dir.has_value() || !name.has_value()) {
        break;
      }

      const std::filesystem::path path =
          PathFromString(*dir) / PathFromString(*name);

      if (!gDatabase.ExportFile(path)) {
        std::string errmsg(B_TRANSLATE(
            "Could not export your financial data to the file '%%FILENAME%%'"));
        ReplaceAll(errmsg, "%%FILENAME%%", PathString(path.filename()));
        ShowAlert(errmsg.c_str(),
                  B_TRANSLATE("This really shouldn't happen, so you probably "
                              "should report a bug for this."));
      }
      break;
    }
    case M_CLOSE_ACCOUNT: {
      if (!acc) {
        break;
      }

      if (acc->IsClosed()) {
        gDatabase.ReopenAccount(acc);
      } else {
        gDatabase.CloseAccount(acc);
      }
      break;
    }
    case M_PREVIOUS_TRANSACTION: {
      fRegisterView->SelectPreviousTransaction();
      break;
    }
    case M_NEXT_TRANSACTION: {
      fRegisterView->SelectNextTransaction();
      break;
    }
    case M_FIRST_TRANSACTION: {
      fRegisterView->SelectFirstTransaction();
      break;
    }
    case M_LAST_TRANSACTION: {
      fRegisterView->SelectLastTransaction();
      break;
    }
    case M_DELETE_TRANSACTION: {
      if (!acc) {
        break;
      }

      uint32 count = acc->CountTransactions();
      if (!count) {
        break;
      }

      uint32 item = acc->CurrentTransaction();

      if (!fRegisterView->SelectPreviousTransaction()) {
        fRegisterView->SelectNextTransaction();
      }
      gDatabase.RemoveTransaction(item);
      break;
    }
    case M_ENTER_TRANSFER: {
      if (gDatabase.CountAccounts() < 2) {
        ShowAlert(
            B_TRANSLATE("Not enough accounts for a transfer"),
            B_TRANSLATE(
                "You need to have at least 2 accounts to perform a transfer."));
        break;
      }

      ShowCentered(std::make_unique<TransferWindow>(BMessenger(this)), Frame());
      break;
    }
    case M_EDIT_TRANSACTION: {
      if (!acc) {
        break;
      }

      if (!acc->CurrentTransaction()) {
        if (!acc->CountTransactions()) {
          break;
        }
      }

      if (acc->IsClosed()) {
        ShowAlert(
            B_TRANSLATE("Closed account"),
            B_TRANSLATE(
                "This transaction belongs to a closed account and cannot be "
                "edited. Please reopen the account if you need to make "
                "changes."),
            BAlertType::Warning);
        break;
      }

      TransactionData data;
      gDatabase.GetTransaction(acc->CurrentTransaction(), acc->GetID(), data);

      // If category is empty it's the initial balance transaction.
      // Edit in account settings.
      std::string category = data.NameAt(0);
      if (category == B_TRANSLATE("Opening balance")) {
        ShowCentered(std::make_unique<AccountSettingsWindow>(acc), Frame());
        break;
      }

      ShowCentered(std::make_unique<TransactionEditWindow>(data), Frame());
      break;
    }
    case M_USE_TRANSACTION: {
      if (!acc) {
        break;
      }

      if (!acc->CurrentTransaction()) {
        if (!acc->CountTransactions()) {
          break;
        }
      }

      TransactionData data;
      gDatabase.GetTransaction(acc->CurrentTransaction(), acc->GetID(), data);
      fRegisterView->SetCheckFields(data);
      break;
    }
    case M_USE_FOR_FILTER: {
      BMessage message(M_SET_FILTER);
      BView* target = fRegisterView->FindView("filterview");
      if (target != NULL) {
        target->MessageReceived(&message);
      }
      break;
    }
    case M_SCHEDULE_TRANSACTION: {
      if (!acc) {
        break;
      }

      if (!acc->CurrentTransaction()) {
        if (!acc->CountTransactions()) {
          break;
        }
      }

      if (acc->IsClosed()) {
        ShowAlert(B_TRANSLATE("Closed account"),
                  B_TRANSLATE(
                      "You cannot schedule transactions on a closed account."),
                  BAlertType::Warning);
        break;
      }

      TransactionData data;
      gDatabase.GetTransaction(acc->CurrentTransaction(), acc->GetID(), data);

      if (data.Type().TypeCode() == TRANS_XFER) {
        int32 destAccount = -1;
        destAccount =
            gDatabase.GetTransferDestination(data.GetID(), acc->GetID());
        if (destAccount < 0) {
          ShowAlert(B_TRANSLATE("Scheduling error"),
                    B_TRANSLATE("Transfers generated by scheduling cannot be "
                                "scheduled themselves."));
          break;
        }

        // Scheduling from destination, get the corresponding transaction before
        // scheduling
        if (data.Amount().IsPositive()) {
          gDatabase.GetTransaction(acc->CurrentTransaction(),
                                   static_cast<uint32>(destAccount), data);
        }
      }

      gfx::Rect r(Frame());
      r.x1 = r.x0 + 401;
      r.y1 = r.y0 + 301;

      ShowCentered(std::make_unique<ScheduleAddWindow>(r, data), Frame());
      break;
    }
    case M_RUN_SCHEDULED_TRANSACTIONS: {
      HandleScheduledTransactions();
      break;
    }
    case M_CREATE_TRANSFER: {
      _CreateTransfer(msg);
      break;
    }
    case M_SHOW_OPTIONS_WINDOW: {
      ShowWindow(std::make_unique<PrefWindow>(Frame(), BMessenger(this)));
      break;
    }
    case M_SHOW_REPORTS_WINDOW: {
      // While it seems kind of silly to show the reports window if
      // there is no data, it seems more like a bug to not bother showing it

      ShowWindow(std::make_unique<ReportWindow>(Frame()));
      break;
    }
    case M_SHOW_RECONCILE_WINDOW: {
      if (!acc) {
        if (gDatabase.CountAccounts() < 1) {
          ShowAlert(B_TRANSLATE("Oops!"),
                    B_TRANSLATE("You need to have an account created in order "
                                "to reconcile it."));
        } else {
          ShowAlert(
              B_TRANSLATE("Oops!"),
              B_TRANSLATE(
                  "You need to select an account in order to reconcile it."));
        }
        break;
      }

      ShowCentered(
          std::make_unique<ReconcileWindow>(gfx::Rect{0, 0, 701, 551}, acc),
          Frame());
      break;
    }
    case M_SHOW_SCHEDULED_WINDOW: {
      ShowCentered(
          std::make_unique<ScheduleListWindow>(gfx::Rect{100, 100, 601, 426}),
          Frame());
      break;
    }
    case M_SHOW_BUDGET_WINDOW: {
      ShowWindow(std::make_unique<BudgetWindow>(Frame()));
      break;
    }
    case M_SHOW_CATEGORY_WINDOW: {
      ShowCentered(
          std::make_unique<CategoryWindow>(gfx::Rect{100, 100, 601, 426}),
          Frame());
      break;
    }
    case M_NEG_COLOR_CHANGED: {
      BView* view = fRegisterView->FindView("transactionview");
      if (view != NULL) {
        // the list is named "TransactionList" (master looked for
        // "RegisterList", which does not exist, so it never repainted)
        view = view->FindView("TransactionList");
        if (view != NULL) {
          view->Invalidate();
        }
      }
      break;
    }
    default: {
      BWindow::MessageReceived(msg);
      break;
    }
  }
}

void MainWindow::Zoom(gfx::Point /*origin*/, float /*width*/,
                      float /*height*/) {
  gfx::Rect frame = Frame();
  if (!fIsZoomed) {
    fIsZoomed = true;
    fFrameBeforeZoom = frame;
    // Haiku: the height of BScreen's frame; NewGUI's windows have no
    // BScreen, MoveOnScreen() fits a large height into the usable area
    MoveTo(gfx::Point{fFrameBeforeZoom.x0, 0});
    ResizeTo(fFrameBeforeZoom.Width(), 30000);
    MoveOnScreen(BMoveOnScreenFlag::MoveIfPartiallyOffscreen);
  } else {
    fIsZoomed = false;
    MoveTo(gfx::Point{frame.x0, fFrameBeforeZoom.y0});
    ResizeTo(frame.Width(), fFrameBeforeZoom.Height());
  }
}

std::string MainWindow::_GenerateFileName() {
  std::string filename("%ledgerName%.qif");
  ReplaceAll(filename, "%ledgerName%", PathString(fLastFile.filename()));
  return filename;
}

std::unique_ptr<BMenu> MainWindow::_RecentLedgersMenu() {
  auto menu = std::make_unique<BMenu>(B_TRANSLATE("Open recent"));
  auto recent = gPreferences.FindStrings("recentledgers");
  if (recent.has_value()) {
    for (const std::string& ledger : *recent) {
      auto message = std::make_unique<BMessage>(M_OPEN_RECENT);
      (void)message->AddString("paths", ledger);
      menu->AddItem(std::make_unique<BMenuItem>(
          PathString(PathFromString(ledger).filename()), std::move(message)));
    }
  }
  return menu;
}

void MainWindow::_AddRecentLedger() {
  const std::string ledger = PathString(fLastFile);
  std::vector<std::string> recent;
  prefsLock.Lock();
  if (auto found = gPreferences.FindStrings("recentledgers");
      found.has_value()) {
    recent = *found;
  }
  std::erase(recent, ledger);
  recent.insert(recent.begin(), ledger);
  if (recent.size() > static_cast<size_t>(kMaxRecentLedgers)) {
    recent.resize(kMaxRecentLedgers);
  }
  (void)gPreferences.RemoveName("recentledgers");
  (void)gPreferences.AddStrings("recentledgers", recent);
  prefsLock.Unlock();
}

void MainWindow::_GetFileSettings(gfx::Rect* winFrame, int32* selectAcc) {
  prefsLock.Lock();
  fIsZoomed = gPreferences.GetBool(LedgerKey("window_zoom", fLastFile), false);
  if (auto frame = gPreferences.FindRect(LedgerKey("window_frame", fLastFile));
      frame.has_value()) {
    *winFrame = *frame;
  }
  if (auto select =
          gPreferences.FindInt32(LedgerKey("select_account", fLastFile));
      select.has_value()) {
    *selectAcc = *select;
  }
  prefsLock.Unlock();
}

void MainWindow::_SetFileSettings() {
  int32 select = 0;
  BListView* accList =
      dynamic_cast<BListView*>(fRegisterView->FindView("AccountList"));
  if (accList != NULL) {
    select = accList->CurrentSelection();
  }

  gfx::Rect frame;
  if (fIsZoomed) {
    frame = fFrameBeforeZoom;
  } else {
    frame = Frame();
  }

  prefsLock.Lock();
  (void)gPreferences.SetBool(LedgerKey("window_zoom", fLastFile), fIsZoomed);
  (void)gPreferences.SetRect(LedgerKey("window_frame", fLastFile), frame);
  (void)gPreferences.SetInt32(LedgerKey("select_account", fLastFile), select);
  prefsLock.Unlock();
}

void MainWindow::_LoadData() {
  if (gDatabase.OpenFile(PathString(fLastFile).c_str()) != B_OK) {
    std::error_code error;
    if (!std::filesystem::exists(fLastFile, error)) {
      gDatabase.CreateFile(PathString(fLastFile).c_str());
      PostMessage(M_SHOW_NEW_ACCOUNT);
    }
  }
  _SetFileLock(true);
}

void MainWindow::_SetFileLock(bool state) {
  std::error_code error;
  const std::filesystem::path lock = LedgerLockPath(fLastFile);
  if (state) {
    std::ofstream file(lock);
    file << "CapitalBe\n";
  } else {
    std::filesystem::remove(lock, error);
  }
}

void MainWindow::_CreateTransfer(BMessage* msg) {
  Fixed fixed;
  time_t date;

  auto fromPointer = msg->FindPointer("from");
  auto toPointer = msg->FindPointer("to");
  auto amount = msg->FindString("amount");
  auto datestr = msg->FindString("date");
  if (!fromPointer.has_value() || !toPointer.has_value() ||
      !amount.has_value() || !datestr.has_value() ||
      gCurrentLocale.StringToCurrency(std::string(*amount).c_str(), fixed) !=
          B_OK ||
      gDefaultLocale.StringToDate(std::string(*datestr).c_str(), date) !=
          B_OK) {
    return;
  }

  Account* from = static_cast<Account*>(const_cast<void*>(*fromPointer));
  Account* to = static_cast<Account*>(const_cast<void*>(*toPointer));
  const std::string memo(msg->GetString("memo", std::string_view()));

  // Now that we've gathered all the data from the message sent to us by
  // TransferWindow, we create the transactions needed for each account.
  std::string payee = B_TRANSLATE("Transfer to '%%PAYEE%%'");
  ReplaceAll(payee, "%%PAYEE%%", to->Name());

  uint32 transid = gDatabase.NextTransactionID();
  TransactionType type("XFER");
  gDatabase.AddTransaction(
      from->GetID(), transid, date, type, payee.c_str(), fixed.InvertAsCopy(),
      B_TRANSLATE_CONTEXT("Transfer", "CommonTerms"), memo.c_str());

  payee = B_TRANSLATE("Transfer from '%%PAYEE%%'");
  ReplaceAll(payee, "%%PAYEE%%", from->Name());
  gDatabase.AddTransaction(
      to->GetID(), transid, date, type, payee.c_str(), fixed,
      B_TRANSLATE_CONTEXT("Transfer", "CommonTerms"), memo.c_str());
}

void MainWindow::HandleNotify(const uint64& value, const BMessage* msg) {
  // NewGUI port: runs on this window's thread (DispatchNotification()), so
  // the window is not locked from outside any more

  if (value & WATCH_ACCOUNT) {
    const void* pointer =
        msg != NULL ? msg->GetPointer("item", nullptr) : nullptr;
    Account* acc = static_cast<Account*>(const_cast<void*>(pointer));
    if (!acc) {
      return;
    }

    if (value & WATCH_SELECT || value & WATCH_CHANGE) {
      BMessage message(M_START_FILTER);
      BView* target = fRegisterView->FindView("filterview");
      if (target != NULL) {
        target->MessageReceived(&message);
      }
      if (acc->IsClosed()) {
        fAccountClosedItem->SetLabel(B_TRANSLATE("Reopen"));
      } else {
        fAccountClosedItem->SetLabel(B_TRANSLATE("Close"));
      }
    }
  }
}
