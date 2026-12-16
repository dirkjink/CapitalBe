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

#include <capitalbe/account.hpp>
#include <capitalbe/account_settings_window.hpp>
#include <capitalbe/budget_window.hpp>
#include <capitalbe/category_window.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/filter_view.hpp>
#include <capitalbe/help.hpp>
#include <capitalbe/icon_menu_item.hpp>
#include <capitalbe/notifier.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/pref_window.hpp>
#include <capitalbe/preferences.hpp>
#include <capitalbe/reconcile_window.hpp>
#include <capitalbe/register_view.hpp>
#include <capitalbe/report_window.hpp>
#include <capitalbe/schedule_add_window.hpp>
#include <capitalbe/schedule_list_window.hpp>
#include <capitalbe/scheduled_executor.hpp>
#include <capitalbe/transaction.hpp>
#include <capitalbe/transaction_edit_window.hpp>
#include <capitalbe/transfer_window.hpp>

#include <libngui/Alert.hpp>
#include <libngui/AppDefs.hpp>
#include <libngui/Application.hpp>
#include <libngui/Catalog.hpp>
#include <libngui/FilePanel.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/Invoker.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/LayoutUtils.hpp>
#include <libngui/ListView.hpp>
#include <libngui/Looper.hpp>
#include <libngui/Menu.hpp>
#include <libngui/MenuBar.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Point.hpp>
#include <libngui/gfx/Rect.hpp>

#include <array>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <ios>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "MainWindow"

using namespace ngui;

namespace capitalbe_app {

namespace {

// Shows \a window centered in \a frame on its own thread (Haiku:
// new Window(); window->CenterIn(frame); window->Show()).
void show_centered(std::unique_ptr<BWindow> window, const gfx::Rect& frame) {
  window->CenterIn(frame);
  window->Show();
  std::ignore = BLooper::Run(std::move(window));
}

// Shows \a window where it is.
void show_window(std::unique_ptr<BWindow> window) {
  window->Show();
  std::ignore = BLooper::Run(std::move(window));
}

std::string path_string(const std::filesystem::path& path) {
  const std::u8string utf8 = path.u8string();
  return {utf8.begin(), utf8.end()};
}

std::filesystem::path path_from_string(std::string_view string) {
  return {std::u8string(string.begin(), string.end())};
}

// The settings of a ledger (Haiku: attributes of the file) are fields of the
// preferences, named after the setting and the ledger's path.
std::string ledger_key(const char* setting,
                       const std::filesystem::path& ledger) {
  return std::string(setting) + ":" + path_string(ledger);
}

const int32 max_recent_ledgers = 9;

// The answer of the "Really delete account?" alert: removes \a acc and
// selects another account.
void handle_delete_account_confirmed(const BMessage* msg, Account* acc) {
  if (msg->GetInt32("which", 1) != 0 || (acc == nullptr)) {
    return;
  }

  const int32 index = database().index_of(acc);

  if (database().count_accounts() < 2) {  // deleting the last account
    database().set_current_account(-1);
    if (database().current_account() != nullptr) {
      database().current_account()->set_current_transaction(
          static_cast<uint32>(-1));
    }
  } else if (index == 0) {
    database().set_current_account(1);
  } else if (index > 0) {
    database().set_current_account(index - 1);
  }

  database().remove_account(acc);
}

void handle_import_account(const BMessage* msg) {
  auto found = msg->FindString("paths");
  if (!found.has_value()) {
    return;
  }
  const std::filesystem::path path = path_from_string(*found);

  if (!database().import_file(path)) {
    std::string errmsg(
        B_TRANSLATE("Could not import the data in the file '%%FILENAME%%'"));
    replace_all(errmsg, "%%FILENAME%%", path_string(path.filename()));
    show_alert(
        errmsg.c_str(),
        B_TRANSLATE("This happens when the kind of file is not "
                    "supported, when the file's data is damaged, or when you "
                    "feed it a recipe for quiche."));
  }
}

void handle_export_account(const BMessage* msg) {
  auto dir = msg->FindString("directory");
  auto name = msg->FindString("name");
  if (!dir.has_value() || !name.has_value()) {
    return;
  }

  const std::filesystem::path path =
      path_from_string(*dir) / path_from_string(*name);

  if (!Database::export_file(path)) {
    std::string errmsg(B_TRANSLATE(
        "Could not export your financial data to the file '%%FILENAME%%'"));
    replace_all(errmsg, "%%FILENAME%%", path_string(path.filename()));
    show_alert(errmsg.c_str(),
               B_TRANSLATE("This really shouldn't happen, so you probably "
                           "should report a bug for this."));
  }
}

void handle_close_account(Account* acc) {
  if (acc == nullptr) {
    return;
  }

  if (acc->is_closed()) {
    database().reopen_account(acc);
  } else {
    database().close_account(acc);
  }
}

}  // namespace

bool LedgerFileFilter::is_valid(const std::filesystem::path& path) {
  std::error_code error;
  if (!std::filesystem::is_regular_file(path, error)) {
    return false;
  }

  // allow the fixed filename of old CapitalBe versions, just in case...
  if (path.filename() == "MyAccountData") {
    return true;
  }

  // a ledger is an SQLite 3 database
  // with its terminating NUL, as in the file
  constexpr std::string_view sqlite_header("SQLite format 3\0", 16);
  std::array<char, sqlite_header.size()> header{};
  std::ifstream file(path, std::ios::binary);
  if (!file.read(header.data(), header.size())) {
    return false;
  }
  return std::string_view(header.data(), header.size()) == sqlite_header;
}

std::filesystem::path ledger_lock_path(const std::filesystem::path& ledger) {
  std::filesystem::path lock = ledger;
  lock += ".lock";
  return lock;
}

bool is_ledger_locked(const std::filesystem::path& ledger) {
  std::error_code error;
  return std::filesystem::exists(ledger_lock_path(ledger), error);
}

MainWindow::MainWindow(gfx::Rect frame, const std::filesystem::path& last_file)
    : BWindow(frame, std::string_view(), BWindowLook::Document,
              BWindowFlag::AutoUpdateSizeLimits),
      last_file_(last_file),
      frame_before_zoom_(frame) {
  std::string title = B_TRANSLATE("CapitalBe");
  title += ": ";
  title += path_string(last_file.filename());
  SetTitle(title);

  negative_color() = preferences().GetColor("negativecolor", failure_color());

  int32 select_acc = 0;
  get_file_settings(&frame_before_zoom_, &select_acc);

  AddShortcut(keys::kHome, BModifier::Command,
              std::make_unique<BMessage>(m_first_transaction));
  AddShortcut(keys::kEnd, BModifier::Command,
              std::make_unique<BMessage>(m_last_transaction));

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
      B_TRANSLATE("Settings…"),
      std::make_unique<BMessage>(m_show_options_window), ','));
  menu->AddSeparatorItem();
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Go to filter"), std::make_unique<BMessage>(m_focus_filter),
      'F'));
  auto clear_filter_item = std::make_unique<BMenuItem>(
      B_TRANSLATE("Clear filter"), std::make_unique<BMessage>(m_clear_filter),
      'L');
  BMenuItem* clear_filter = clear_filter_item.get();
  menu->AddItem(std::move(clear_filter_item));
  menu->AddSeparatorItem();
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Help…"), std::make_unique<BMessage>(m_help)));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Report a bug…"), std::make_unique<BMessage>(m_report_bug)));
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
      B_TRANSLATE("Categories…"),
      std::make_unique<BMessage>(m_show_category_window)));
  menu->AddSeparatorItem();
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("New ledger…"), std::make_unique<BMessage>(m_file_new)));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Open…"), std::make_unique<BMessage>(m_file_open), 'O'));
  // Haiku: BRecentFilesList; here the last ledgers from the preferences
  menu->AddItem(std::make_unique<BMenuItem>(recent_ledgers_menu()));
  menu->AddSeparatorItem();

  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Import from QIF file…"),
      std::make_unique<BMessage>(m_show_import_panel)));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Export to QIF file…"),
      std::make_unique<BMessage>(m_show_export_panel)));
  bar->AddItem(std::make_unique<BMenuItem>(std::move(menu)));

  menu = std::make_unique<BMenu>(B_TRANSLATE("Account"));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Reconcile…"),
      std::make_unique<BMessage>(m_show_reconcile_window), 'R'));
  menu->AddSeparatorItem();
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("New…"), std::make_unique<BMessage>(m_show_new_account)));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Delete…"), std::make_unique<BMessage>(m_delete_account)));
  auto closed_item = std::make_unique<BMenuItem>(
      B_TRANSLATE("Close"), std::make_unique<BMessage>(m_close_account));
  account_closed_item_ = closed_item.get();
  menu->AddItem(std::move(closed_item));
  menu->AddSeparatorItem();
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Settings…"),
      std::make_unique<BMessage>(m_show_account_settings)));
  menu->AddSeparatorItem();
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Previous"), std::make_unique<BMessage>(m_previous_account),
      keys::kUpArrow, BModifier::Command | BModifier::Shift));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Next"), std::make_unique<BMessage>(m_next_account),
      keys::kDownArrow, BModifier::Command | BModifier::Shift));
  bar->AddItem(std::make_unique<BMenuItem>(std::move(menu)));

  menu = std::make_unique<BMenu>(B_TRANSLATE("Transaction"));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Edit…"), std::make_unique<BMessage>(m_edit_transaction),
      'E'));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Use as filter"),
      std::make_unique<BMessage>(m_use_for_filter), 'U'));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Use as new transaction"),
      std::make_unique<BMessage>(m_use_transaction), 'N'));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Enter a transfer…"),
      std::make_unique<BMessage>(m_enter_transfer), 'T'));
  menu->AddSeparatorItem();
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Delete"), std::make_unique<BMessage>(m_delete_transaction)));
  menu->AddSeparatorItem();
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Schedule this transaction…"),
      std::make_unique<BMessage>(m_schedule_transaction)));
  menu->AddSeparatorItem();
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Previous"),
      std::make_unique<BMessage>(m_previous_transaction), keys::kUpArrow));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Next"), std::make_unique<BMessage>(m_next_transaction),
      keys::kDownArrow));
  bar->AddItem(std::make_unique<BMenuItem>(std::move(menu)));

  menu = std::make_unique<BMenu>(B_TRANSLATE("Tools"));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Budget"), std::make_unique<BMessage>(m_show_budget_window)));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Reports"),
      std::make_unique<BMessage>(m_show_reports_window)));
  menu->AddSeparatorItem();
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Scheduled transactions"),
      std::make_unique<BMessage>(m_show_scheduled_window)));
  bar->AddItem(std::make_unique<BMenuItem>(std::move(menu)));

  // Help icon menu
  auto help_bar = std::make_unique<BMenuBar>("helpbar");
  {
    auto help_icon = get_help_icon();
    help_bar->AddItem(
        std::make_unique<IconMenuItem>("", std::make_unique<BMessage>(m_help),
                                       help_icon.get(), mini_icon_size));
  }

  // We load the financial data before we create any of the views because the
  // notifications are not sent and startup time is *significantly* reduced
  load_data();
  add_recent_ledger();

  auto register_view =
      std::make_unique<RegisterView>("registerview", select_acc);
  register_view_ = register_view.get();

  // File panels: the system's dialogs, with titles and start folders
  std::string temp = B_TRANSLATE("CapitalBe");
  temp += ": ";
  const std::string directory = path_string(last_file_.parent_path());

  new_panel_ = std::make_unique<BFilePanel>(
      BFilePanelMode::Save, AppMessenger(), directory, BNodeFlavor::File, false,
      std::make_unique<BMessage>(m_file_new));
  new_panel_->SetTitle(temp + B_TRANSLATE("New ledger"));

  open_panel_ = std::make_unique<BFilePanel>(
      BFilePanelMode::Open, AppMessenger(), directory, BNodeFlavor::File, false,
      std::make_unique<BMessage>(m_file_open));
  open_panel_->SetTitle(temp + B_TRANSLATE("Open ledger"));

  import_panel_ = std::make_unique<BFilePanel>(
      BFilePanelMode::Open, BMessenger(this), std::string_view(),
      BNodeFlavor::File, false, std::make_unique<BMessage>(m_import_account));
  import_panel_->SetTitle(temp + B_TRANSLATE("Import"));
  import_panel_->AddFilter("QIF", "qif");
  import_panel_->AddFilter(B_TRANSLATE("All files"), "*");

  export_panel_ = std::make_unique<BFilePanel>(
      BFilePanelMode::Save, BMessenger(this), std::string_view(),
      BNodeFlavor::File, false, std::make_unique<BMessage>(m_export_account));
  export_panel_->SetTitle(temp + B_TRANSLATE("Export"));

  set_notify_target(this);
  database().add_observer(this);

  BLayoutBuilder::Group<>(this, BOrientation::Vertical, kUseSmallSpacing)
      .SetInsets(0)
      .AddGroup(BOrientation::Horizontal, 0.0F)
      .Add(std::move(bar), 1.0F)
      .Add(std::move(help_bar), 0.0F)
      .End()
      .Add(std::move(register_view));

  clear_filter->SetTarget(
      BMessenger(FindView("registerview")->FindView("filterview")));

  MoveTo(frame_before_zoom_.LeftTop());
  ResizeTo(frame_before_zoom_.Width(), frame_before_zoom_.Height());

  // If file was zoomed when closing last, zoom it again at launch
  if (is_zoomed_) {
    is_zoomed_ = false;
    BWindow::Zoom();
  }

  handle_scheduled_transactions();
  const BMessage message(m_run_scheduled_transactions);
  runner_ = std::make_unique<BMessageRunner>(
      BMessenger(this), message, std::chrono::seconds(30));  // Every 30 seconds
}

MainWindow::~MainWindow() { close_ledger(); }

void MainWindow::close_ledger() {
  if (ledger_closed_) {
    return;
  }
  ledger_closed_ = true;

  set_file_settings();
  set_file_lock(false);

  database().remove_observer(this);
}

bool MainWindow::QuitRequested() {
  prefs_lock().Lock();
  std::ignore = preferences().RemoveName("mainframe");
  std::ignore = preferences().AddRect("mainframe", Frame());
  std::ignore = preferences().RemoveName("lastfile");
  std::ignore = preferences().AddString("lastfile", path_string(last_file_));
  prefs_lock().Unlock();

  std::ignore = AppMessenger().SendMessage(kQuitRequested);
  return true;
}

void MainWindow::MessageReceived(BMessage* msg) {
  if (dispatch_notification(msg)) {
    return;
  }

  Account* acc = database().current_account();

  switch (msg->what) {
    case m_close_ledger: {
      // App opens another ledger: close this one before answering, so
      // that the app knows it is done, then quit without asking the
      // app to quit as well (QuitRequested() does that)
      close_ledger();
      std::ignore = msg->SendReply(kReply);
      Quit();
      break;
    }
    case m_delete_account_confirmed: {
      handle_delete_account_confirmed(msg, acc);
      break;
    }
    case m_focus_filter: {
      BView* target =
          FindView("registerview")->FindView("filterview")->FindView("payee");
      target->MakeFocus(true);
      break;
    }
    case m_help: {
      open_documentation("start.html", nullptr);
      break;
    }
    case m_report_bug: {
      // Open issue tracker in browser
      open_url(issues_url);
      break;
    }
    case m_show_new_account: {
      show_centered(std::make_unique<AccountSettingsWindow>(nullptr), Frame());
      break;
    }
    case m_show_account_settings: {
      handle_show_account_settings(acc);
      break;
    }
    case m_delete_account: {
      handle_delete_account(acc);
      break;
    }
    case m_previous_account: {
      handle_previous_account(acc);
      break;
    }
    case m_next_account: {
      handle_next_account(acc);
      break;
    }
    case kSimpleData: {
      std::ignore = AppMessenger().SendMessage(*msg);
      break;
    }
    case m_file_new: {
      std::ignore = new_panel_->Show();
      break;
    }
    case m_file_open: {
      std::ignore = open_panel_->Show();
      break;
    }
    case m_open_recent: {
      // a ledger of the recent menu: the app opens it as from the panel
      BMessage open(m_file_open);
      std::ignore =
          open.AddString("paths", msg->GetString("paths", std::string_view()));
      std::ignore = AppMessenger().SendMessage(open);
      break;
    }
    case m_show_import_panel: {
      std::ignore = import_panel_->Show();
      break;
    }
    case m_import_account: {
      handle_import_account(msg);
      break;
    }
    case m_show_export_panel: {
      export_panel_->SetSaveText(generate_file_name());
      std::ignore = export_panel_->Show();
      break;
    }
    case m_export_account: {
      handle_export_account(msg);
      break;
    }
    case m_close_account: {
      handle_close_account(acc);
      break;
    }
    case m_previous_transaction: {
      register_view_->select_previous_transaction();
      break;
    }
    case m_next_transaction: {
      register_view_->select_next_transaction();
      break;
    }
    case m_first_transaction: {
      register_view_->select_first_transaction();
      break;
    }
    case m_last_transaction: {
      register_view_->select_last_transaction();
      break;
    }
    case m_delete_transaction: {
      handle_delete_transaction(acc);
      break;
    }
    case m_enter_transfer: {
      handle_enter_transfer();
      break;
    }
    case m_edit_transaction: {
      handle_edit_transaction(acc);
      break;
    }
    case m_use_transaction: {
      handle_use_transaction(acc);
      break;
    }
    case m_use_for_filter: {
      BMessage message(m_set_filter);
      BView* target = register_view_->FindView("filterview");
      if (target != nullptr) {
        target->MessageReceived(&message);
      }
      break;
    }
    case m_schedule_transaction: {
      handle_schedule_transaction(acc);
      break;
    }
    case m_run_scheduled_transactions: {
      handle_scheduled_transactions();
      break;
    }
    case m_create_transfer: {
      create_transfer(msg);
      break;
    }
    case m_show_options_window: {
      show_window(std::make_unique<PrefWindow>(Frame(), BMessenger(this)));
      break;
    }
    case m_show_reports_window: {
      // While it seems kind of silly to show the reports window if
      // there is no data, it seems more like a bug to not bother showing it

      show_window(std::make_unique<ReportWindow>(Frame()));
      break;
    }
    case m_show_reconcile_window: {
      handle_show_reconcile_window(acc);
      break;
    }
    case m_show_scheduled_window: {
      show_centered(std::make_unique<ScheduleListWindow>(
                        gfx::Rect{.x0 = 100, .y0 = 100, .x1 = 601, .y1 = 426}),
                    Frame());
      break;
    }
    case m_show_budget_window: {
      show_window(std::make_unique<BudgetWindow>(Frame()));
      break;
    }
    case m_show_category_window: {
      show_centered(std::make_unique<CategoryWindow>(
                        gfx::Rect{.x0 = 100, .y0 = 100, .x1 = 601, .y1 = 426}),
                    Frame());
      break;
    }
    case m_neg_color_changed: {
      handle_neg_color_changed();
      break;
    }
    default: {
      BWindow::MessageReceived(msg);
      break;
    }
  }
}

void MainWindow::handle_show_account_settings(Account* acc) {
  if (acc == nullptr) {
    return;
  }

  if (acc->is_closed()) {
    show_alert(B_TRANSLATE("Closed account"),
               B_TRANSLATE("This account is closed, and the settings cannot be "
                           "edited. Please "
                           "reopen the account if you need to make changes."),
               BAlertType::Warning);
    return;
  }

  show_centered(std::make_unique<AccountSettingsWindow>(acc), Frame());
}

void MainWindow::handle_delete_account(const Account* acc) {
  if (acc == nullptr) {
    return;
  }

  const uint32 scheduled_transactions =
      database().count_scheduled_transactions(static_cast<int>(acc->get_id()));
  std::string text;
  if (scheduled_transactions > 0) {
    // Haiku: BStringFormat with an ICU plural pattern
    text =
        replace_first(B_TRANSLATE_PLURAL("This account has %d scheduled "
                                         "transaction that will be removed.",
                                         "This account has %d scheduled "
                                         "transactions that will be removed.",
                                         scheduled_transactions),
                      "%d", std::to_string(scheduled_transactions));
    text += "\n\n";
  }

  text += B_TRANSLATE(
      "Once deleted, you will not be able to get back any data on this "
      "account.");

  // the answer comes as M_DELETE_ACCOUNT_CONFIRMED (Go() is asynchronous)
  std::ignore = BAlert::Go(
      std::make_unique<BAlert>(B_TRANSLATE("Really delete account?"), text,
                               B_TRANSLATE("Delete"), B_TRANSLATE("Cancel"),
                               std::string_view(), BButtonWidth::AsUsual,
                               BAlertType::Stop),
      std::make_unique<BInvoker>(
          std::make_unique<BMessage>(m_delete_account_confirmed),
          BMessenger(this)));
}

void MainWindow::handle_previous_account(Account* acc) {
  if (database().count_accounts() < 2) {
    return;
  }

  const int32 index = database().index_of(acc);
  if (index < 1 || index > database().count_accounts() - 1) {
    return;
  }

  // Because there is no way to call BListView::Select without generating a
  // selection notification firing, we have to hack a method to manually do
  // the selecting which then generates the proper notification instead of
  // tweaking the database via SetCurrentAccount. Man, I hate hacks
  // sometimes. :/
  register_view_->select_account(index - 1);
}

void MainWindow::handle_next_account(Account* acc) {
  if (database().count_accounts() < 2) {
    return;
  }

  const int32 index = database().index_of(acc);
  if (index < 0 || index >= database().count_accounts() - 1) {
    return;
  }

  // Because there is no way to call BListView::Select without generating a
  // selection notification firing, we have to hack a method to manually do
  // the selecting which then generates the proper notification instead of
  // tweaking the database via SetCurrentAccount. Man, I hate hacks
  // sometimes. :/
  register_view_->select_account(index + 1);
}

void MainWindow::handle_delete_transaction(const Account* acc) {
  if (acc == nullptr) {
    return;
  }

  const uint32 count = acc->count_transactions();
  if (count == 0U) {
    return;
  }

  const uint32 item = acc->current_transaction();

  if (!register_view_->select_previous_transaction()) {
    register_view_->select_next_transaction();
  }
  database().remove_transaction(item);
}

void MainWindow::handle_enter_transfer() {
  if (database().count_accounts() < 2) {
    show_alert(
        B_TRANSLATE("Not enough accounts for a transfer"),
        B_TRANSLATE(
            "You need to have at least 2 accounts to perform a transfer."));
    return;
  }

  show_centered(std::make_unique<TransferWindow>(BMessenger(this)), Frame());
}

void MainWindow::handle_edit_transaction(Account* acc) {
  if (acc == nullptr) {
    return;
  }

  if (acc->current_transaction() == 0U) {
    if (acc->count_transactions() == 0U) {
      return;
    }
  }

  if (acc->is_closed()) {
    show_alert(B_TRANSLATE("Closed account"),
               B_TRANSLATE(
                   "This transaction belongs to a closed account and cannot be "
                   "edited. Please reopen the account if you need to make "
                   "changes."),
               BAlertType::Warning);
    return;
  }

  TransactionData data;
  database().get_transaction(acc->current_transaction(), acc->get_id(), data);

  // If category is empty it's the initial balance transaction.
  // Edit in account settings.
  const std::string category = data.name_at(0);
  if (category == B_TRANSLATE("Opening balance")) {
    show_centered(std::make_unique<AccountSettingsWindow>(acc), Frame());
    return;
  }

  show_centered(std::make_unique<TransactionEditWindow>(data), Frame());
}

void MainWindow::handle_use_transaction(const Account* acc) {
  if (acc == nullptr) {
    return;
  }

  if (acc->current_transaction() == 0U) {
    if (acc->count_transactions() == 0U) {
      return;
    }
  }

  TransactionData data;
  database().get_transaction(acc->current_transaction(), acc->get_id(), data);
  register_view_->set_check_fields(data);
}

void MainWindow::handle_schedule_transaction(const Account* acc) {
  if (acc == nullptr) {
    return;
  }

  if (acc->current_transaction() == 0U) {
    if (acc->count_transactions() == 0U) {
      return;
    }
  }

  if (acc->is_closed()) {
    show_alert(
        B_TRANSLATE("Closed account"),
        B_TRANSLATE("You cannot schedule transactions on a closed account."),
        BAlertType::Warning);
    return;
  }

  TransactionData data;
  database().get_transaction(acc->current_transaction(), acc->get_id(), data);

  if (data.type().type_code() == TransactionTypeCode::xfer) {
    int32 dest_account = -1;
    dest_account =
        database().get_transfer_destination(data.get_id(), acc->get_id());
    if (dest_account < 0) {
      show_alert(B_TRANSLATE("Scheduling error"),
                 B_TRANSLATE("Transfers generated by scheduling cannot be "
                             "scheduled themselves."));
      return;
    }

    // Scheduling from destination, get the corresponding transaction before
    // scheduling
    if (data.amount().is_positive()) {
      database().get_transaction(acc->current_transaction(),
                                 static_cast<uint32>(dest_account), data);
    }
  }

  gfx::Rect r(Frame());
  r.x1 = r.x0 + 401;
  r.y1 = r.y0 + 301;

  show_centered(std::make_unique<ScheduleAddWindow>(r, data), Frame());
}

void MainWindow::handle_show_reconcile_window(Account* acc) {
  if (acc == nullptr) {
    if (database().count_accounts() < 1) {
      show_alert(B_TRANSLATE("Oops!"),
                 B_TRANSLATE("You need to have an account created in order "
                             "to reconcile it."));
    } else {
      show_alert(
          B_TRANSLATE("Oops!"),
          B_TRANSLATE(
              "You need to select an account in order to reconcile it."));
    }
    return;
  }

  show_centered(std::make_unique<ReconcileWindow>(
                    gfx::Rect{.x0 = 0, .y0 = 0, .x1 = 701, .y1 = 551}, acc),
                Frame());
}

void MainWindow::handle_neg_color_changed() {
  BView* view = register_view_->FindView("transactionview");
  if (view != nullptr) {
    // the list is named "TransactionList" (master looked for
    // "RegisterList", which does not exist, so it never repainted)
    view = view->FindView("TransactionList");
    if (view != nullptr) {
      view->Invalidate();
    }
  }
}

void MainWindow::Zoom(gfx::Point /*origin*/, float /*width*/,
                      float /*height*/) {
  const gfx::Rect frame = Frame();
  if (!is_zoomed_) {
    is_zoomed_ = true;
    frame_before_zoom_ = frame;
    // Haiku: the height of BScreen's frame; NewGUI's windows have no
    // BScreen, MoveOnScreen() fits a large height into the usable area
    MoveTo(gfx::Point{.x = frame_before_zoom_.x0, .y = 0});
    ResizeTo(frame_before_zoom_.Width(), 30000);
    MoveOnScreen(BMoveOnScreenFlag::MoveIfPartiallyOffscreen);
  } else {
    is_zoomed_ = false;
    MoveTo(gfx::Point{.x = frame.x0, .y = frame_before_zoom_.y0});
    ResizeTo(frame.Width(), frame_before_zoom_.Height());
  }
}

std::string MainWindow::generate_file_name() {
  std::string filename("%ledgerName%.qif");
  replace_all(filename, "%ledgerName%", path_string(last_file_.filename()));
  return filename;
}

std::unique_ptr<BMenu> MainWindow::recent_ledgers_menu() {
  auto menu = std::make_unique<BMenu>(B_TRANSLATE("Open recent"));
  auto recent = preferences().FindStrings("recentledgers");
  if (recent.has_value()) {
    for (const std::string& ledger : *recent) {
      auto message = std::make_unique<BMessage>(m_open_recent);
      std::ignore = message->AddString("paths", ledger);
      menu->AddItem(std::make_unique<BMenuItem>(
          path_string(path_from_string(ledger).filename()),
          std::move(message)));
    }
  }
  return menu;
}

void MainWindow::add_recent_ledger() {
  const std::string ledger = path_string(last_file_);
  std::vector<std::string> recent;
  prefs_lock().Lock();
  if (auto found = preferences().FindStrings("recentledgers");
      found.has_value()) {
    recent = *found;
  }
  std::erase(recent, ledger);
  recent.insert(recent.begin(), ledger);
  if (recent.size() > static_cast<size_t>(max_recent_ledgers)) {
    recent.resize(max_recent_ledgers);
  }
  std::ignore = preferences().RemoveName("recentledgers");
  std::ignore = preferences().AddStrings("recentledgers", recent);
  prefs_lock().Unlock();
}

void MainWindow::get_file_settings(gfx::Rect* win_frame, int32* select_acc) {
  prefs_lock().Lock();
  is_zoomed_ =
      preferences().GetBool(ledger_key("window_zoom", last_file_), false);
  if (auto frame =
          preferences().FindRect(ledger_key("window_frame", last_file_));
      frame.has_value()) {
    *win_frame = *frame;
  }
  if (auto select =
          preferences().FindInt32(ledger_key("select_account", last_file_));
      select.has_value()) {
    *select_acc = *select;
  }
  prefs_lock().Unlock();
}

void MainWindow::set_file_settings() {
  int32 select = 0;
  auto* acc_list =
      dynamic_cast<BListView*>(register_view_->FindView("AccountList"));
  if (acc_list != nullptr) {
    select = acc_list->CurrentSelection();
  }

  gfx::Rect frame{};
  if (is_zoomed_) {
    frame = frame_before_zoom_;
  } else {
    frame = Frame();
  }

  prefs_lock().Lock();
  std::ignore =
      preferences().SetBool(ledger_key("window_zoom", last_file_), is_zoomed_);
  std::ignore =
      preferences().SetRect(ledger_key("window_frame", last_file_), frame);
  std::ignore =
      preferences().SetInt32(ledger_key("select_account", last_file_), select);
  prefs_lock().Unlock();
}

void MainWindow::load_data() {
  if (database().open_file(path_string(last_file_).c_str()) != Status::ok) {
    std::error_code error;
    if (!std::filesystem::exists(last_file_, error)) {
      database().create_file(path_string(last_file_).c_str());
      std::ignore = PostMessage(m_show_new_account);
    }
  }
  set_file_lock(true);
}

void MainWindow::set_file_lock(bool state) {
  std::error_code error;
  const std::filesystem::path lock = ledger_lock_path(last_file_);
  if (state) {
    std::ofstream file(lock);
    file << "CapitalBe\n";
  } else {
    std::filesystem::remove(lock, error);
  }
}

void MainWindow::create_transfer(BMessage* msg) {
  Fixed fixed;
  time_t date = 0;

  auto from_pointer = msg->FindPointer("from");
  auto to_pointer = msg->FindPointer("to");
  auto amount = msg->FindString("amount");
  auto datestr = msg->FindString("date");
  if (!from_pointer.has_value() || !to_pointer.has_value() ||
      !amount.has_value() || !datestr.has_value() ||
      current_locale().string_to_currency(std::string(*amount).c_str(),
                                          fixed) != Status::ok ||
      Locale::string_to_date(std::string(*datestr).c_str(), date) !=
          Status::ok) {
    return;
  }

  auto* from = account_from_pointer(*from_pointer);
  auto* to = account_from_pointer(*to_pointer);
  const std::string memo(msg->GetString("memo", std::string_view()));

  // Now that we've gathered all the data from the message sent to us by
  // TransferWindow, we create the transactions needed for each account.
  std::string payee = B_TRANSLATE("Transfer to '%%PAYEE%%'");
  replace_all(payee, "%%PAYEE%%", to->name());

  const uint32 transid = database().next_transaction_id();
  const TransactionType type("XFER");
  database().add_transaction(from->get_id(), transid, date, type, payee.c_str(),
                             fixed.invert_as_copy(),
                             B_TRANSLATE_CONTEXT("Transfer", "CommonTerms"),
                             memo.c_str());

  payee = B_TRANSLATE("Transfer from '%%PAYEE%%'");
  replace_all(payee, "%%PAYEE%%", from->name());
  database().add_transaction(
      to->get_id(), transid, date, type, payee.c_str(), fixed,
      B_TRANSLATE_CONTEXT("Transfer", "CommonTerms"), memo.c_str());
}

void MainWindow::handle_notify(const uint64& value, const BMessage* msg) {
  // NewGUI port: runs on this window's thread (dispatch_notification()), so
  // the window is not locked from outside any more

  if ((value & watch_account) != 0U) {
    const void* pointer =
        msg != nullptr ? msg->GetPointer("item", nullptr) : nullptr;
    auto* acc = account_from_pointer(pointer);
    if (acc == nullptr) {
      return;
    }

    if (((value & watch_select) != 0U) || ((value & watch_change) != 0U)) {
      BMessage message(m_start_filter);
      BView* target = register_view_->FindView("filterview");
      if (target != nullptr) {
        target->MessageReceived(&message);
      }
      if (acc->is_closed()) {
        account_closed_item_->SetLabel(B_TRANSLATE("Reopen"));
      } else {
        account_closed_item_->SetLabel(B_TRANSLATE("Close"));
      }
    }
  }
}

}  // namespace capitalbe_app
