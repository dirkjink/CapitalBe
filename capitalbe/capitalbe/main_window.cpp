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

#include <libngui/app_defs.hpp>
#include <libngui/application.hpp>
#include <libngui/gfx/point.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/invoker.hpp>
#include <libngui/layout/layout_builder.hpp>
#include <libngui/layout/layout_utils.hpp>
#include <libngui/locale/catalog.hpp>
#include <libngui/looper.hpp>
#include <libngui/messenger.hpp>
#include <libngui/widgets/alert.hpp>
#include <libngui/widgets/file_panel.hpp>
#include <libngui/widgets/list_view.hpp>
#include <libngui/widgets/menu.hpp>
#include <libngui/widgets/menu_bar.hpp>
#include <libngui/widgets/menu_item.hpp>
#include <libngui/window.hpp>

#include <array>
#include <chrono>
#include <cstdint>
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

// The context of LIBNGUI_TRANSLATE() in this file.
constexpr const char* translation_context = "MainWindow";

using namespace ngui;

namespace capitalbe_app {

namespace {

// Shows \a window centered in \a frame on its own thread (Haiku:
// new Window(); window->CenterIn(frame); window->Show()).
void show_centered(std::unique_ptr<Window> window, const gfx::Rect& frame) {
  window->center_in(frame);
  window->show();
  std::ignore = Looper::run(std::move(window));
}

// Shows \a window where it is.
void show_window(std::unique_ptr<Window> window) {
  window->show();
  std::ignore = Looper::run(std::move(window));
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

const std::int32_t max_recent_ledgers = 9;

// The answer of the "Really delete account?" alert: removes \a acc and
// selects another account.
void handle_delete_account_confirmed(const Message* msg, Account* acc) {
  if (msg->get_int32("which", 1) != 0 || (acc == nullptr)) {
    return;
  }

  const std::int32_t index = database().index_of(acc);

  if (database().count_accounts() < 2) {  // deleting the last account
    database().set_current_account(-1);
    if (database().current_account() != nullptr) {
      database().current_account()->set_current_transaction(
          static_cast<std::uint32_t>(-1));
    }
  } else if (index == 0) {
    database().set_current_account(1);
  } else if (index > 0) {
    database().set_current_account(index - 1);
  }

  database().remove_account(acc);
}

void handle_import_account(const Message* msg) {
  auto found = msg->find_string("paths");
  if (!found.has_value()) {
    return;
  }
  const std::filesystem::path path = path_from_string(*found);

  if (!database().import_file(path)) {
    std::string errmsg(LIBNGUI_TRANSLATE(
        "Could not import the data in the file '%%FILENAME%%'"));
    replace_all(errmsg, "%%FILENAME%%", path_string(path.filename()));
    show_alert(errmsg.c_str(),
               LIBNGUI_TRANSLATE(
                   "This happens when the kind of file is not "
                   "supported, when the file's data is damaged, or when you "
                   "feed it a recipe for quiche."));
  }
}

void handle_export_account(const Message* msg) {
  auto dir = msg->find_string("directory");
  auto name = msg->find_string("name");
  if (!dir.has_value() || !name.has_value()) {
    return;
  }

  const std::filesystem::path path =
      path_from_string(*dir) / path_from_string(*name);

  if (!Database::export_file(path)) {
    std::string errmsg(LIBNGUI_TRANSLATE(
        "Could not export your financial data to the file '%%FILENAME%%'"));
    replace_all(errmsg, "%%FILENAME%%", path_string(path.filename()));
    show_alert(
        errmsg.c_str(),
        LIBNGUI_TRANSLATE("This really shouldn't happen, so you probably "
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
    : Window(frame, std::string_view(), WindowLook::document,
             WindowFlag::auto_update_size_limits),
      last_file_(last_file),
      frame_before_zoom_(frame) {
  std::string title = LIBNGUI_TRANSLATE("CapitalBe");
  title += ": ";
  title += path_string(last_file.filename());
  set_title(title);

  negative_color() = preferences().get_color("negativecolor", failure_color());

  std::int32_t select_acc = 0;
  get_file_settings(&frame_before_zoom_, &select_acc);

  add_shortcut(keys::home, Modifier::command,
               std::make_unique<Message>(m_first_transaction));
  add_shortcut(keys::end, Modifier::command,
               std::make_unique<Message>(m_last_transaction));

  set_size_limits(520, 30000, 290, 30000);
  if (frame.width() < 520) {
    resize_by(520 - frame.width(), 0);
  }
  if (frame.height() < 260) {
    resize_by(0, 260 - frame.height());
  }

  auto bar = std::make_unique<widgets::MenuBar>("keybar");

  auto menu = std::make_unique<widgets::Menu>(LIBNGUI_TRANSLATE("CapitalBe"));
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Settings…"),
      std::make_unique<Message>(m_show_options_window), ','));
  menu->add_separator_item();
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Go to filter"),
      std::make_unique<Message>(m_focus_filter), 'F'));
  auto clear_filter_item = std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Clear filter"),
      std::make_unique<Message>(m_clear_filter), 'L');
  widgets::MenuItem* clear_filter = clear_filter_item.get();
  menu->add_item(std::move(clear_filter_item));
  menu->add_separator_item();
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Help…"), std::make_unique<Message>(m_help)));
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Report a bug…"),
      std::make_unique<Message>(m_report_bug)));
  auto item = std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("About CapitalBe"),
      std::make_unique<Message>(msg_about_requested));
  item->set_target(app_messenger());
  menu->add_item(std::move(item));
  menu->add_separator_item();
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Quit"), std::make_unique<Message>(msg_quit_requested),
      'Q'));

  // Haiku showed the application's icon as the title of this menu
  // (IconMenuItem with the app signature); NewGUI has no app icons, so it
  // is titled with the name.
  bar->add_item(std::make_unique<widgets::MenuItem>(std::move(menu)));

  menu = std::make_unique<widgets::Menu>(LIBNGUI_TRANSLATE("Ledger"));

  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Categories…"),
      std::make_unique<Message>(m_show_category_window)));
  menu->add_separator_item();
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("New ledger…"), std::make_unique<Message>(m_file_new)));
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Open…"), std::make_unique<Message>(m_file_open), 'O'));
  // Haiku: BRecentFilesList; here the last ledgers from the preferences
  menu->add_item(std::make_unique<widgets::MenuItem>(recent_ledgers_menu()));
  menu->add_separator_item();

  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Import from QIF file…"),
      std::make_unique<Message>(m_show_import_panel)));
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Export to QIF file…"),
      std::make_unique<Message>(m_show_export_panel)));
  bar->add_item(std::make_unique<widgets::MenuItem>(std::move(menu)));

  menu = std::make_unique<widgets::Menu>(LIBNGUI_TRANSLATE("Account"));
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Reconcile…"),
      std::make_unique<Message>(m_show_reconcile_window), 'R'));
  menu->add_separator_item();
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("New…"),
      std::make_unique<Message>(m_show_new_account)));
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Delete…"),
      std::make_unique<Message>(m_delete_account)));
  auto closed_item = std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Close"), std::make_unique<Message>(m_close_account));
  account_closed_item_ = closed_item.get();
  menu->add_item(std::move(closed_item));
  menu->add_separator_item();
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Settings…"),
      std::make_unique<Message>(m_show_account_settings)));
  menu->add_separator_item();
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Previous"),
      std::make_unique<Message>(m_previous_account), keys::up_arrow,
      Modifier::command | Modifier::shift));
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Next"), std::make_unique<Message>(m_next_account),
      keys::down_arrow, Modifier::command | Modifier::shift));
  bar->add_item(std::make_unique<widgets::MenuItem>(std::move(menu)));

  menu = std::make_unique<widgets::Menu>(LIBNGUI_TRANSLATE("Transaction"));
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Edit…"), std::make_unique<Message>(m_edit_transaction),
      'E'));
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Use as filter"),
      std::make_unique<Message>(m_use_for_filter), 'U'));
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Use as new transaction"),
      std::make_unique<Message>(m_use_transaction), 'N'));
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Enter a transfer…"),
      std::make_unique<Message>(m_enter_transfer), 'T'));
  menu->add_separator_item();
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Delete"),
      std::make_unique<Message>(m_delete_transaction)));
  menu->add_separator_item();
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Schedule this transaction…"),
      std::make_unique<Message>(m_schedule_transaction)));
  menu->add_separator_item();
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Previous"),
      std::make_unique<Message>(m_previous_transaction), keys::up_arrow));
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Next"), std::make_unique<Message>(m_next_transaction),
      keys::down_arrow));
  bar->add_item(std::make_unique<widgets::MenuItem>(std::move(menu)));

  menu = std::make_unique<widgets::Menu>(LIBNGUI_TRANSLATE("Tools"));
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Budget"),
      std::make_unique<Message>(m_show_budget_window)));
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Reports"),
      std::make_unique<Message>(m_show_reports_window)));
  menu->add_separator_item();
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Scheduled transactions"),
      std::make_unique<Message>(m_show_scheduled_window)));
  bar->add_item(std::make_unique<widgets::MenuItem>(std::move(menu)));

  // Help icon menu
  auto help_bar = std::make_unique<widgets::MenuBar>("helpbar");
  {
    auto help_icon = get_help_icon();
    help_bar->add_item(
        std::make_unique<IconMenuItem>("", std::make_unique<Message>(m_help),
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
  std::string temp = LIBNGUI_TRANSLATE("CapitalBe");
  temp += ": ";
  const std::string directory = path_string(last_file_.parent_path());

  new_panel_ = std::make_unique<widgets::FilePanel>(
      widgets::FilePanelMode::save, app_messenger(), directory,
      widgets::NodeFlavor::file, false, std::make_unique<Message>(m_file_new));
  new_panel_->set_title(temp + LIBNGUI_TRANSLATE("New ledger"));

  open_panel_ = std::make_unique<widgets::FilePanel>(
      widgets::FilePanelMode::open, app_messenger(), directory,
      widgets::NodeFlavor::file, false, std::make_unique<Message>(m_file_open));
  open_panel_->set_title(temp + LIBNGUI_TRANSLATE("Open ledger"));

  import_panel_ = std::make_unique<widgets::FilePanel>(
      widgets::FilePanelMode::open, Messenger(this), std::string_view(),
      widgets::NodeFlavor::file, false,
      std::make_unique<Message>(m_import_account));
  import_panel_->set_title(temp + LIBNGUI_TRANSLATE("Import"));
  import_panel_->add_filter("QIF", "qif");
  import_panel_->add_filter(LIBNGUI_TRANSLATE("All files"), "*");

  export_panel_ = std::make_unique<widgets::FilePanel>(
      widgets::FilePanelMode::save, Messenger(this), std::string_view(),
      widgets::NodeFlavor::file, false,
      std::make_unique<Message>(m_export_account));
  export_panel_->set_title(temp + LIBNGUI_TRANSLATE("Export"));

  set_notify_target(this);
  database().add_observer(this);

  layout::builder::Group<>(this, layout::Orientation::vertical,
                           layout::use_small_spacing)
      .set_insets(0)
      .add_group(layout::Orientation::horizontal, 0.0F)
      .add(std::move(bar), 1.0F)
      .add(std::move(help_bar), 0.0F)
      .end()
      .add(std::move(register_view));

  clear_filter->set_target(
      Messenger(find_view("registerview")->find_view("filterview")));

  move_to(frame_before_zoom_.left_top());
  resize_to(frame_before_zoom_.width(), frame_before_zoom_.height());

  // If file was zoomed when closing last, zoom it again at launch
  if (is_zoomed_) {
    is_zoomed_ = false;
    Window::zoom();
  }

  handle_scheduled_transactions();
  const Message message(m_run_scheduled_transactions);
  runner_ = std::make_unique<MessageRunner>(
      Messenger(this), message, std::chrono::seconds(30));  // Every 30 seconds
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

bool MainWindow::quit_requested() {
  prefs_lock().lock();
  std::ignore = preferences().remove_name("mainframe");
  std::ignore = preferences().add_rect("mainframe", frame());
  std::ignore = preferences().remove_name("lastfile");
  std::ignore = preferences().add_string("lastfile", path_string(last_file_));
  prefs_lock().unlock();

  std::ignore = app_messenger().send_message(msg_quit_requested);
  return true;
}

void MainWindow::message_received(Message* msg) {
  if (dispatch_notification(msg)) {
    return;
  }

  Account* acc = database().current_account();

  switch (msg->what) {
    case m_close_ledger: {
      // App opens another ledger: close this one before answering, so
      // that the app knows it is done, then quit without asking the
      // app to quit as well (quit_requested() does that)
      close_ledger();
      std::ignore = msg->send_reply(msg_reply);
      quit();
      break;
    }
    case m_delete_account_confirmed: {
      handle_delete_account_confirmed(msg, acc);
      break;
    }
    case m_focus_filter: {
      View* target = find_view("registerview")
                         ->find_view("filterview")
                         ->find_view("payee");
      target->make_focus(true);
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
      show_centered(std::make_unique<AccountSettingsWindow>(nullptr), frame());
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
    case msg_simple_data: {
      std::ignore = app_messenger().send_message(*msg);
      break;
    }
    case m_file_new: {
      std::ignore = new_panel_->show();
      break;
    }
    case m_file_open: {
      std::ignore = open_panel_->show();
      break;
    }
    case m_open_recent: {
      // a ledger of the recent menu: the app opens it as from the panel
      Message open(m_file_open);
      std::ignore = open.add_string(
          "paths", msg->get_string("paths", std::string_view()));
      std::ignore = app_messenger().send_message(open);
      break;
    }
    case m_show_import_panel: {
      std::ignore = import_panel_->show();
      break;
    }
    case m_import_account: {
      handle_import_account(msg);
      break;
    }
    case m_show_export_panel: {
      export_panel_->set_save_text(generate_file_name());
      std::ignore = export_panel_->show();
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
      Message message(m_set_filter);
      View* target = register_view_->find_view("filterview");
      if (target != nullptr) {
        target->message_received(&message);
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
      show_window(std::make_unique<PrefWindow>(frame(), Messenger(this)));
      break;
    }
    case m_show_reports_window: {
      // While it seems kind of silly to show the reports window if
      // there is no data, it seems more like a bug to not bother showing it

      show_window(std::make_unique<ReportWindow>(frame()));
      break;
    }
    case m_show_reconcile_window: {
      handle_show_reconcile_window(acc);
      break;
    }
    case m_show_scheduled_window: {
      show_centered(
          std::make_unique<ScheduleListWindow>(gfx::Rect{100, 100, 601, 426}),
          frame());
      break;
    }
    case m_show_budget_window: {
      show_window(std::make_unique<BudgetWindow>(frame()));
      break;
    }
    case m_show_category_window: {
      show_centered(
          std::make_unique<CategoryWindow>(gfx::Rect{100, 100, 601, 426}),
          frame());
      break;
    }
    case m_neg_color_changed: {
      handle_neg_color_changed();
      break;
    }
    default: {
      Window::message_received(msg);
      break;
    }
  }
}

void MainWindow::handle_show_account_settings(Account* acc) {
  if (acc == nullptr) {
    return;
  }

  if (acc->is_closed()) {
    show_alert(
        LIBNGUI_TRANSLATE("Closed account"),
        LIBNGUI_TRANSLATE("This account is closed, and the settings cannot be "
                          "edited. Please "
                          "reopen the account if you need to make changes."),
        widgets::AlertType::warning);
    return;
  }

  show_centered(std::make_unique<AccountSettingsWindow>(acc), frame());
}

void MainWindow::handle_delete_account(const Account* acc) {
  if (acc == nullptr) {
    return;
  }

  const std::uint32_t scheduled_transactions =
      database().count_scheduled_transactions(static_cast<int>(acc->get_id()));
  std::string text;
  if (scheduled_transactions > 0) {
    // Haiku: BStringFormat with an ICU plural pattern
    text = replace_first(
        LIBNGUI_TRANSLATE_PLURAL("This account has %d scheduled "
                                 "transaction that will be removed.",
                                 "This account has %d scheduled "
                                 "transactions that will be removed.",
                                 scheduled_transactions),
        "%d", std::to_string(scheduled_transactions));
    text += "\n\n";
  }

  text += LIBNGUI_TRANSLATE(
      "Once deleted, you will not be able to get back any data on this "
      "account.");

  // the answer comes as M_DELETE_ACCOUNT_CONFIRMED (go() is asynchronous)
  std::ignore = widgets::Alert::go(
      std::make_unique<widgets::Alert>(
          LIBNGUI_TRANSLATE("Really delete account?"), text,
          LIBNGUI_TRANSLATE("Delete"), LIBNGUI_TRANSLATE("Cancel"),
          std::string_view(), ButtonWidth::as_usual, widgets::AlertType::stop),
      std::make_unique<Invoker>(
          std::make_unique<Message>(m_delete_account_confirmed),
          Messenger(this)));
}

void MainWindow::handle_previous_account(Account* acc) {
  if (database().count_accounts() < 2) {
    return;
  }

  const std::int32_t index = database().index_of(acc);
  if (index < 1 || index > database().count_accounts() - 1) {
    return;
  }

  // Because there is no way to call ListView::select() without generating a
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

  const std::int32_t index = database().index_of(acc);
  if (index < 0 || index >= database().count_accounts() - 1) {
    return;
  }

  // Because there is no way to call ListView::select() without generating a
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

  const std::uint32_t count = acc->count_transactions();
  if (count == 0U) {
    return;
  }

  const std::uint32_t item = acc->current_transaction();

  if (!register_view_->select_previous_transaction()) {
    register_view_->select_next_transaction();
  }
  database().remove_transaction(item);
}

void MainWindow::handle_enter_transfer() {
  if (database().count_accounts() < 2) {
    show_alert(
        LIBNGUI_TRANSLATE("Not enough accounts for a transfer"),
        LIBNGUI_TRANSLATE(
            "You need to have at least 2 accounts to perform a transfer."));
    return;
  }

  show_centered(std::make_unique<TransferWindow>(Messenger(this)), frame());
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
    show_alert(LIBNGUI_TRANSLATE("Closed account"),
               LIBNGUI_TRANSLATE(
                   "This transaction belongs to a closed account and cannot be "
                   "edited. Please reopen the account if you need to make "
                   "changes."),
               widgets::AlertType::warning);
    return;
  }

  TransactionData data;
  database().get_transaction(acc->current_transaction(), acc->get_id(), data);

  // If category is empty it's the initial balance transaction.
  // Edit in account settings.
  const std::string category = data.name_at(0);
  if (category == LIBNGUI_TRANSLATE("Opening balance")) {
    show_centered(std::make_unique<AccountSettingsWindow>(acc), frame());
    return;
  }

  show_centered(std::make_unique<TransactionEditWindow>(data), frame());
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
    show_alert(LIBNGUI_TRANSLATE("Closed account"),
               LIBNGUI_TRANSLATE(
                   "You cannot schedule transactions on a closed account."),
               widgets::AlertType::warning);
    return;
  }

  TransactionData data;
  database().get_transaction(acc->current_transaction(), acc->get_id(), data);

  if (data.type().type_code() == TransactionTypeCode::xfer) {
    std::int32_t dest_account = -1;
    dest_account =
        database().get_transfer_destination(data.get_id(), acc->get_id());
    if (dest_account < 0) {
      show_alert(
          LIBNGUI_TRANSLATE("Scheduling error"),
          LIBNGUI_TRANSLATE("Transfers generated by scheduling cannot be "
                            "scheduled themselves."));
      return;
    }

    // Scheduling from destination, get the corresponding transaction before
    // scheduling
    if (data.amount().is_positive()) {
      database().get_transaction(acc->current_transaction(),
                                 static_cast<std::uint32_t>(dest_account),
                                 data);
    }
  }

  gfx::Rect r(frame());
  r.x1 = r.x0 + 401;
  r.y1 = r.y0 + 301;

  show_centered(std::make_unique<ScheduleAddWindow>(r, data), frame());
}

void MainWindow::handle_show_reconcile_window(Account* acc) {
  if (acc == nullptr) {
    if (database().count_accounts() < 1) {
      show_alert(
          LIBNGUI_TRANSLATE("Oops!"),
          LIBNGUI_TRANSLATE("You need to have an account created in order "
                            "to reconcile it."));
    } else {
      show_alert(
          LIBNGUI_TRANSLATE("Oops!"),
          LIBNGUI_TRANSLATE(
              "You need to select an account in order to reconcile it."));
    }
    return;
  }

  show_centered(
      std::make_unique<ReconcileWindow>(gfx::Rect{0, 0, 701, 551}, acc),
      frame());
}

void MainWindow::handle_neg_color_changed() {
  View* view = register_view_->find_view("transactionview");
  if (view != nullptr) {
    // the list is named "TransactionList" (master looked for
    // "RegisterList", which does not exist, so it never repainted)
    view = view->find_view("TransactionList");
    if (view != nullptr) {
      view->invalidate();
    }
  }
}

void MainWindow::zoom(gfx::Point /*origin*/, float /*width*/,
                      float /*height*/) {
  const gfx::Rect window_frame = frame();
  if (!is_zoomed_) {
    is_zoomed_ = true;
    frame_before_zoom_ = window_frame;
    // Haiku: the height of BScreen's frame; NewGUI's windows have no
    // BScreen, move_on_screen() fits a large height into the usable area
    move_to(gfx::Point{frame_before_zoom_.x0, 0});
    resize_to(frame_before_zoom_.width(), 30000);
    move_on_screen(MoveOnScreenFlag::move_if_partially_offscreen);
  } else {
    is_zoomed_ = false;
    move_to(gfx::Point{window_frame.x0, frame_before_zoom_.y0});
    resize_to(window_frame.width(), frame_before_zoom_.height());
  }
}

std::string MainWindow::generate_file_name() {
  std::string filename("%ledgerName%.qif");
  replace_all(filename, "%ledgerName%", path_string(last_file_.filename()));
  return filename;
}

std::unique_ptr<widgets::Menu> MainWindow::recent_ledgers_menu() {
  auto menu = std::make_unique<widgets::Menu>(LIBNGUI_TRANSLATE("Open recent"));
  auto recent = preferences().find_strings("recentledgers");
  if (recent.has_value()) {
    for (const std::string& ledger : *recent) {
      auto message = std::make_unique<Message>(m_open_recent);
      std::ignore = message->add_string("paths", ledger);
      menu->add_item(std::make_unique<widgets::MenuItem>(
          path_string(path_from_string(ledger).filename()),
          std::move(message)));
    }
  }
  return menu;
}

void MainWindow::add_recent_ledger() {
  const std::string ledger = path_string(last_file_);
  std::vector<std::string> recent;
  prefs_lock().lock();
  if (auto found = preferences().find_strings("recentledgers");
      found.has_value()) {
    recent = *found;
  }
  std::erase(recent, ledger);
  recent.insert(recent.begin(), ledger);
  if (recent.size() > static_cast<size_t>(max_recent_ledgers)) {
    recent.resize(max_recent_ledgers);
  }
  std::ignore = preferences().remove_name("recentledgers");
  std::ignore = preferences().add_strings("recentledgers", recent);
  prefs_lock().unlock();
}

void MainWindow::get_file_settings(gfx::Rect* win_frame,
                                   std::int32_t* select_acc) {
  prefs_lock().lock();
  is_zoomed_ =
      preferences().get_bool(ledger_key("window_zoom", last_file_), false);
  if (auto frame =
          preferences().find_rect(ledger_key("window_frame", last_file_));
      frame.has_value()) {
    *win_frame = *frame;
  }
  if (auto select =
          preferences().find_int32(ledger_key("select_account", last_file_));
      select.has_value()) {
    *select_acc = *select;
  }
  prefs_lock().unlock();
}

void MainWindow::set_file_settings() {
  std::int32_t select = 0;
  auto* acc_list = dynamic_cast<widgets::ListView*>(
      register_view_->find_view("AccountList"));
  if (acc_list != nullptr) {
    select = acc_list->current_selection();
  }

  gfx::Rect window_frame{};
  if (is_zoomed_) {
    window_frame = frame_before_zoom_;
  } else {
    window_frame = frame();
  }

  prefs_lock().lock();
  std::ignore =
      preferences().set_bool(ledger_key("window_zoom", last_file_), is_zoomed_);
  std::ignore = preferences().set_rect(ledger_key("window_frame", last_file_),
                                       window_frame);
  std::ignore =
      preferences().set_int32(ledger_key("select_account", last_file_), select);
  prefs_lock().unlock();
}

void MainWindow::load_data() {
  if (database().open_file(path_string(last_file_).c_str()) != Status::ok) {
    std::error_code error;
    if (!std::filesystem::exists(last_file_, error)) {
      database().create_file(path_string(last_file_).c_str());
      std::ignore = post_message(m_show_new_account);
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

void MainWindow::create_transfer(Message* msg) {
  Fixed fixed;
  time_t date = 0;

  auto from_pointer = msg->find_pointer("from");
  auto to_pointer = msg->find_pointer("to");
  auto amount = msg->find_string("amount");
  auto datestr = msg->find_string("date");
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
  const std::string memo(msg->get_string("memo", std::string_view()));

  // Now that we've gathered all the data from the message sent to us by
  // TransferWindow, we create the transactions needed for each account.
  std::string payee = LIBNGUI_TRANSLATE("Transfer to '%%PAYEE%%'");
  replace_all(payee, "%%PAYEE%%", to->name());

  const std::uint32_t transid = database().next_transaction_id();
  const TransactionType type("XFER");
  database().add_transaction(
      from->get_id(), transid, date, type, payee.c_str(),
      fixed.invert_as_copy(),
      LIBNGUI_TRANSLATE_CONTEXT("Transfer", "CommonTerms"), memo.c_str());

  payee = LIBNGUI_TRANSLATE("Transfer from '%%PAYEE%%'");
  replace_all(payee, "%%PAYEE%%", from->name());
  database().add_transaction(
      to->get_id(), transid, date, type, payee.c_str(), fixed,
      LIBNGUI_TRANSLATE_CONTEXT("Transfer", "CommonTerms"), memo.c_str());
}

void MainWindow::handle_notify(const std::uint64_t& value, const Message* msg) {
  // NewGUI port: runs on this window's thread (dispatch_notification()), so
  // the window is not locked from outside any more

  if ((value & watch_account) != 0U) {
    const void* pointer =
        msg != nullptr ? msg->get_pointer("item", nullptr) : nullptr;
    auto* acc = account_from_pointer(pointer);
    if (acc == nullptr) {
      return;
    }

    if (((value & watch_select) != 0U) || ((value & watch_change) != 0U)) {
      Message message(m_start_filter);
      View* target = register_view_->find_view("filterview");
      if (target != nullptr) {
        target->message_received(&message);
      }
      if (acc->is_closed()) {
        account_closed_item_->set_label(LIBNGUI_TRANSLATE("Reopen"));
      } else {
        account_closed_item_->set_label(LIBNGUI_TRANSLATE("Close"));
      }
    }
  }
}

}  // namespace capitalbe_app
