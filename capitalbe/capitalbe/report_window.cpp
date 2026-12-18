/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  bitigchi (Emir Sari)
 *  dospuntos (Johan Wagenheim)
 *  humdinger (Joachim Seemer)
 *  raefaldhia (Raefaldhi Amartya Junior)
 *  waddlesplash (Augustin Cavalier)
 */
#include <capitalbe/report_window.hpp>

#include <capitalbe/account.hpp>
#include <capitalbe/calendar_button.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/cpp_sqlite3.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/date_box.hpp>
#include <capitalbe/help.hpp>
#include <capitalbe/msg_defs.hpp>
#include <capitalbe/notifier.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/time_support.hpp>

#include <libngui/gfx/rect.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/layout/grid_layout.hpp>
#include <libngui/layout/group_layout.hpp>
#include <libngui/layout/layout_builder.hpp>
#include <libngui/layout/layout_utils.hpp>
#include <libngui/locale/catalog.hpp>
#include <libngui/message.hpp>
#include <libngui/messenger.hpp>
#include <libngui/text/text_system.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/column_list_view.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/widgets/list_item.hpp>
#include <libngui/widgets/list_view.hpp>
#include <libngui/widgets/menu_field.hpp>
#include <libngui/widgets/separator.hpp>
#include <libngui/widgets/string_item.hpp>
#include <libngui/widgets/text_view.hpp>
#include <libngui/window.hpp>

#include <algorithm>
#include <cstdint>
#include <ctime>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

using namespace ngui;

// The context of LIBNGUI_TRANSLATE() in this file.
constexpr const char* translation_context = "ReportWindow";

namespace capitalbe_app {

namespace {

int compare_stringitem(const widgets::ListItem* item1,
                       const widgets::ListItem* item2);

}  // namespace

constexpr std::uint32_t m_report_cash_flow = ngui::four_char_code("csfl");
constexpr std::uint32_t m_report_net_worth = m_report_cash_flow + 1;
constexpr std::uint32_t m_report_transactions = m_report_net_worth + 1;
constexpr std::uint32_t m_report_budget = m_report_transactions + 1;
constexpr std::uint32_t m_start_date_changed = m_report_budget + 1;
constexpr std::uint32_t m_end_date_changed = m_start_date_changed + 1;
constexpr std::uint32_t m_categories_changed = m_end_date_changed + 1;
constexpr std::uint32_t m_subtotal_none = m_categories_changed + 1;
constexpr std::uint32_t m_subtotal_month = m_subtotal_none + 1;
constexpr std::uint32_t m_subtotal_quarter = m_subtotal_month + 1;
constexpr std::uint32_t m_subtotal_year = m_subtotal_quarter + 1;
constexpr std::uint32_t m_toggle_account = m_subtotal_year + 1;
constexpr std::uint32_t m_toggle_graph = m_toggle_account + 1;

ReportWindow::ReportWindow(gfx::Rect frame)
    // NewGUI port: B_ASYNCHRONOUS_CONTROLS is gone (NewGUI's controls always
    // are)
    : Window(frame, LIBNGUI_TRANSLATE("Reports"), WindowLook::document,
             WindowFlag::auto_update_size_limits),

      start_date_(get_current_year()),
      end_date_(get_current_date()),
      title_font_(text::Font::bold()),
      header_font_(text::Font::plain()) {
  std::string temp;

  std::ignore = header_font_.set_face(text::FontFace::italic);

  // NewGUI port: the nested layouts are made by the builder (a nested layout
  // must be in its layout before views are added to it)
  layout::GroupLayout* accounts_layout = nullptr;
  layout::GroupLayout* subtotal_layout = nullptr;
  layout::GroupLayout* categories_layout = nullptr;
  layout::GroupLayout* reports_layout = nullptr;
  layout::GridLayout* dates_layout = nullptr;

  layout::GroupLayout* list_layout = nullptr;

  auto help = std::make_unique<HelpButton>("reports.html", nullptr);

  layout::builder::Group<>(this, layout::Orientation::horizontal)
      .set_insets(layout::use_window_insets)
      .add_group(layout::Orientation::vertical, layout::use_small_spacing)
      .add_group(layout::Orientation::vertical, 0, 5)
      .get_layout(&accounts_layout)
      .end()
      .add_group(layout::Orientation::vertical, 0, 1)
      .get_layout(&subtotal_layout)
      .end()
      .add_group(layout::Orientation::vertical, 0, 5)
      .get_layout(&categories_layout)
      .end()
      .end()
      .add_group(layout::Orientation::vertical)
      .add_group(layout::Orientation::horizontal, layout::use_big_spacing)
      .add_group(layout::Orientation::vertical, 0)
      .get_layout(&reports_layout)
      .end()
      .add(std::make_unique<widgets::Separator>(layout::Orientation::vertical,
                                                BorderStyle::plain))
      .add_grid(layout::use_default_spacing, 1.0F)
      .get_layout(&dates_layout)
      .end()
      .add_glue()
      .add(std::move(help))
      .end()
      .add_group(layout::Orientation::vertical, 1.0F)
      .get_layout(&list_layout)
      .end()
      .end();

  // Reports
  auto reportmenu = std::make_unique<widgets::Menu>("Reports");
  reportmenu->set_label_from_marked(true);

  temp = std::string(LIBNGUI_TRANSLATE_CONTEXT("Income", "CommonTerms")) +
         " / " + LIBNGUI_TRANSLATE_CONTEXT("Expenses", "CommonTerms");
  reportmenu->add_item(std::make_unique<widgets::MenuItem>(
      temp, std::make_unique<Message>(m_report_cash_flow)));
  reportmenu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Total worth"),
      std::make_unique<Message>(m_report_net_worth)));
  reportmenu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Transactions"),
      std::make_unique<Message>(m_report_transactions)));
  reportmenu->add_item(std::make_unique<widgets::MenuItem>(
      // The catalogs translate "Budget" in the main window's context.
      LIBNGUI_TRANSLATE_CONTEXT("Budget", "MainWindow"),
      std::make_unique<Message>(m_report_budget)));
  reportmenu->set_radio_mode(true);
  reportmenu->item_at(0L)->set_marked(true);

  reports_layout->add_view(std::make_unique<widgets::Label>(
      "reportsv", LIBNGUI_TRANSLATE("Reports:")));
  reports_layout->set_explicit_size(
      {text::Font::plain().string_width(temp) + 64, layout::size_unset});

  auto report_field = std::make_unique<widgets::MenuField>(
      "reportfield", "", std::move(reportmenu));
  report_field_ = report_field.get();
  reports_layout->add_view(std::move(report_field));

  // Accounts
  accounts_layout->add_view(std::make_unique<widgets::Label>(
      "accountsv", LIBNGUI_TRANSLATE("Accounts:")));

  auto account_list = std::make_unique<widgets::ListView>(
      "reportaccountlist", widgets::ListViewType::multiple_selection);
  account_list_ = account_list.get();
  auto scrollview = std::make_unique<widgets::ScrollView>(
      "accountscroller", std::move(account_list), ViewFlags{}, false, true);
  scrollview->set_explicit_size(
      {text::Font::plain().string_width("aQuiteLongishAccountName"),
       layout::size_unset});
  accounts_layout->add_view(std::move(scrollview));

  //  This is disabled because otherwise the report is rendered once for each
  //  account added when the report window is shown initially

  // Subtotal
  subtotal_layout->add_view(std::make_unique<widgets::Label>(
      "subtotalsv", LIBNGUI_TRANSLATE("Subtotal:")));

  auto subtotalmenu = std::make_unique<widgets::Menu>("Subtotal");
  subtotalmenu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("None"), std::make_unique<Message>(m_subtotal_none)));
  subtotalmenu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Month"), std::make_unique<Message>(m_subtotal_month)));
  subtotalmenu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Quarter"),
      std::make_unique<Message>(m_subtotal_quarter)));
  subtotalmenu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Year"), std::make_unique<Message>(m_subtotal_year)));
  subtotalmenu->set_label_from_marked(true);
  subtotalmenu->set_radio_mode(true);
  subtotalmenu->item_at(0)->set_marked(true);

  auto subtotal_field = std::make_unique<widgets::MenuField>(
      "subtotalfield", "", std::move(subtotalmenu));
  subtotal_field_ = subtotal_field.get();
  subtotal_layout->add_view(std::move(subtotal_field));

  // Categories
  categories_layout->add_view(std::make_unique<widgets::Label>(
      "catsv", LIBNGUI_TRANSLATE("Categories:")));

  // NewGUI port: with frame events, so that the list keeps its scroll bar
  // right when the window is resized (Haiku: ReportWindow::FrameResized())
  auto category_list = std::make_unique<widgets::ListView>(
      "reportcattlist", widgets::ListViewType::multiple_selection,
      ViewFlag::will_draw | ViewFlag::full_update_on_resize |
          ViewFlag::navigable | ViewFlag::frame_events);
  category_list_ = category_list.get();
  auto category_scroller = std::make_unique<widgets::ScrollView>(
      "catscroller", std::move(category_list), ViewFlags{}, false, true);
  category_scroller_ = category_scroller.get();
  categories_layout->add_view(std::move(category_scroller));
  category_list_->set_selection_message(
      std::make_unique<Message>(m_categories_changed));
  category_list_->set_invocation_message(
      std::make_unique<Message>(m_categories_changed));

  // Dates
  std::string datestring;
  Locale::date_to_string(get_current_year(), datestring);

  temp = LIBNGUI_TRANSLATE("Starting date:");

  auto start_date_box = std::make_unique<DateBox>(
      "startdate", temp.c_str(), datestring.c_str(),
      std::make_unique<Message>(m_start_date_changed));
  start_date_box_ = start_date_box.get();
  start_date_box_->set_date(get_current_year());
  auto calendar_start_button =
      std::make_unique<CalendarButton>(start_date_box_);

  // NewGUI port: the item holds the date box until the layout makes it a
  // child of the widget (Haiku's layout adopted the parentless view itself)
  std::unique_ptr<layout::LayoutItem> start_date_item =
      start_date_box_->create_text_view_layout_item();
  std::ignore = start_date_item->take_view(std::move(start_date_box));

  auto calendar_start_widget =
      std::make_unique<View>("calendarstartwidget", ViewFlag::will_draw);
  layout::builder::Group<>(calendar_start_widget.get(),
                           layout::Orientation::horizontal, -2)
      .add(std::move(start_date_item))
      .add(std::move(calendar_start_button));

  dates_layout->add_view(std::make_unique<widgets::Label>("startdate", temp), 0,
                         0);
  dates_layout->add_view(std::move(calendar_start_widget), 1, 0);
  start_date_box_->get_filter()->set_messenger(
      std::make_unique<Messenger>(this));

  Locale::date_to_string(get_current_date(), datestring);
  temp = LIBNGUI_TRANSLATE("Ending date:");

  auto end_date_box =
      std::make_unique<DateBox>("enddate", temp.c_str(), datestring.c_str(),
                                std::make_unique<Message>(m_end_date_changed));
  end_date_box_ = end_date_box.get();
  end_date_box_->set_date(get_current_date());
  auto calendar_end_button = std::make_unique<CalendarButton>(end_date_box_);

  std::unique_ptr<layout::LayoutItem> end_date_item =
      end_date_box_->create_text_view_layout_item();
  std::ignore = end_date_item->take_view(std::move(end_date_box));

  auto calendar_end_widget =
      std::make_unique<View>("calendarendwidget", ViewFlag::will_draw);
  layout::builder::Group<>(calendar_end_widget.get(),
                           layout::Orientation::horizontal, -2)
      .add(std::move(end_date_item))
      .add(std::move(calendar_end_button));

  dates_layout->add_view(std::make_unique<widgets::Label>("enddate", temp), 0,
                         1);
  dates_layout->add_view(std::move(calendar_end_widget), 1, 1);
  end_date_box_->get_filter()->set_messenger(std::make_unique<Messenger>(this));

  // TODO(after-port): add the graph buttons
  // BBitmap *up, *down;
  // BRect brect(0, 0, 16, 16);
  // up = BTranslationUtils::GetBitmap('PNG ', "BarGraphUp.png");
  // if (!up)
  // up = new BBitmap(brect, B_RGB32);
  // down = BTranslationUtils::GetBitmap('PNG ', "BarGraphDown.png");
  // if (!down)
  // down = new BBitmap(brect, B_RGB32);
  //
  // brect.OffsetTo(
  // Bounds().right - 10 - brect.Width(), 10 + ((fEndDateBox->Frame().Height() -
  // 16) / 2));
  // fGraphButton = new StickyDrawButton(brect, "graphbutton", up, down,
  // new BMessage(M_TOGGLE_GRAPH), B_FOLLOW_TOP | B_FOLLOW_RIGHT, B_WILL_DRAW);
  //  view->AddChild(fGraphButton);

  auto grid_view = std::make_unique<widgets::ColumnListView>(
      "gridview", ViewFlag::will_draw, BorderStyle::fancy);
  grid_view_ = grid_view.get();
  list_layout->add_view(std::move(grid_view));

  // Configuring to make it look good and not like a grid
  // NewGUI port: NewGUI's ColumnListView has no SetEditMode() (it never edits)
  grid_view_->set_column_flags(widgets::ColumnFlag::resize);
  grid_view_->set_sorting_enabled(false);

  set_notify_target(this);
  database().add_observer(this);
  for (std::int32_t i = 0; i < database().count_accounts(); i++) {
    Account* acc = database().account_at(i);
    if (acc == nullptr) {
      continue;
    }

    add_account(acc);
  }

  account_list_->sort_items(compare_stringitem);
  category_list_->sort_items(compare_stringitem);

  for (std::int32_t i = 0; i < account_list_->count_items(); i++) {
    auto* item = dynamic_cast<widgets::StringItem*>(account_list_->item_at(i));
    if (item == nullptr) {
      continue;
    }

    Account* itemaccount = database().account_by_name(item->text().c_str());
    if ((itemaccount != nullptr) && (!itemaccount->is_closed())) {
      account_list_->select(i, true);
    }
  }
  //  fAccountList->Select(0,fAccountList->CountItems()-1,true);
  category_list_->select(0, category_list_->count_items() - 1, true);

  calc_category_string();

  report_field_->make_focus(true);

  account_list_->set_selection_message(
      std::make_unique<Message>(m_toggle_account));
}

void ReportWindow::handle_notify(const std::uint64_t& value,
                                 const Message* msg) {
  // NewGUI port: runs on this window's thread (dispatch_notification()), so
  // the window is not locked any more

  if ((value & watch_account) != 0U) {
    const void* pointer =
        msg != nullptr ? msg->get_pointer("item", nullptr) : nullptr;
    auto* acc = account_from_pointer(pointer);
    if (acc == nullptr) {
      return;
    }

    // a deleted, renamed or changed account changes nothing here, as in
    // Haiku's code
    if ((value & watch_create) != 0U) {
      add_account(acc);
    }
  } else if ((value & watch_transaction) != 0U) {
  }
  render_report();
}

void ReportWindow::message_received(Message* msg) {
  if (dispatch_notification(msg)) {
    return;
  }

  switch (msg->what) {
    case m_previous_field: {
      if (start_date_box_->text_view()->is_focus()) {
        category_list_->make_focus();
      } else if (end_date_box_->text_view()->is_focus()) {
        start_date_box_->make_focus();
      }
      break;
    }
    case m_next_field: {
      if (start_date_box_->text_view()->is_focus()) {
        end_date_box_->make_focus();
      } else if (end_date_box_->text_view()->is_focus()) {
        grid_view_->make_focus();
      }
      break;
    }
    case m_report_cash_flow: {
      report_mode_ = ReportKind::cash_flow;
      render_report();
      break;
    }
    case m_report_net_worth: {
      report_mode_ = ReportKind::net_worth;
      render_report();
      break;
    }
    case m_report_transactions: {
      report_mode_ = ReportKind::transactions;
      render_report();
      break;
    }
    case m_report_budget: {
      report_mode_ = ReportKind::budget;
      render_report();
      break;
    }

    case m_subtotal_none: {
      subtotal_mode_ = Subtotal::none;
      render_report();
      break;
    }
    case m_subtotal_month: {
      subtotal_mode_ = Subtotal::month;
      render_report();
      break;
    }
    case m_subtotal_quarter: {
      subtotal_mode_ = Subtotal::quarter;
      render_report();
      break;
    }
    case m_subtotal_year: {
      subtotal_mode_ = Subtotal::year;
      render_report();
      break;
    }

    case m_start_date_changed: {
      time_t temp = 0;
      if (Locale::string_to_date(std::string(start_date_box_->text()).c_str(),
                                 temp) == Status::ok) {
        start_date_ = temp;
        start_date_ = std::min(start_date_, end_date_);
        render_report();
      } else {
        show_alert(
            LIBNGUI_TRANSLATE_CONTEXT(
                "CapitalBe didn't understand the date you entered",
                "TextInput"),
            LIBNGUI_TRANSLATE_CONTEXT("CapitalBe understands lots of different "
                                      "ways of entering dates. "
                                      "Apparently, this wasn't one of them. "
                                      "You'll need to change how you "
                                      "entered this date. Sorry.",
                                      "TextInput"));
        start_date_box_->make_focus(true);
        break;
      }

      std::string formatted;
      Locale::date_to_string(start_date_, formatted);
      start_date_box_->set_text(formatted);

      break;
    }
    case m_end_date_changed: {
      time_t temp = 0;
      if (Locale::string_to_date(std::string(end_date_box_->text()).c_str(),
                                 temp) == Status::ok) {
        end_date_ = temp;
        start_date_ = std::min(start_date_, end_date_);
        render_report();
      } else {
        show_alert(
            LIBNGUI_TRANSLATE_CONTEXT(
                "CapitalBe didn't understand the date you entered",
                "TextInput"),
            LIBNGUI_TRANSLATE_CONTEXT("CapitalBe understands lots of different "
                                      "ways of entering dates. "
                                      "Apparently, this wasn't one of them. "
                                      "You'll need to change how you "
                                      "entered this date. Sorry.",
                                      "TextInput"));
        end_date_box_->make_focus(true);
        break;
      }

      std::string formatted;
      Locale::date_to_string(end_date_, formatted);
      end_date_box_->set_text(formatted);
      break;
    }
    case m_categories_changed: {
      calc_category_string();
      render_report();
      break;
    }
    case m_toggle_account: {
      render_report();
      break;
    }
    case m_toggle_graph: {
      // NewGUI port: there is no graph view yet (the original crashed here)
      if (graph_view_ == nullptr) {
        break;
      }

      if (grid_view_->is_hidden()) {
        grid_view_->show();
        graph_view_->hide();
      } else {
        grid_view_->hide();
        graph_view_->show();
      }
      break;
    }
    default:
      Window::message_received(msg);
  }
}

void ReportWindow::add_account(Account* acc) {
  if (acc == nullptr) {
    return;
  }

  acc->add_observer(this);

  account_list_->add_item(std::make_unique<AccountItem>(acc));

  const std::string command =
      "SELECT category FROM account_" + std::to_string(acc->get_id()) + ";";
  CppSQLite3Query query =
      database().db_query(command.c_str(), "ReportWindow::AddAccount");

  while (!query.eof()) {
    const std::string catstr = query.get_string_field(0);
    if (count_chars(catstr) < 1 ||
        catstr == LIBNGUI_TRANSLATE_CONTEXT("Opening balance", "CommonTerms")) {
      query.next_row();
      continue;
    }

    // Make sure that the category is not already in the list.
    widgets::StringItem* existing = nullptr;
    for (std::int32_t k = 0; k < category_list_->count_items(); k++) {
      auto* item =
          dynamic_cast<widgets::StringItem*>(category_list_->item_at(k));
      if (item == nullptr) {
        continue;
      }

      if (i_compare(catstr, item->text()) == 0) {
        existing = item;
        break;
      }
    }

    if (existing != nullptr) {
      query.next_row();
      continue;
    }

    category_list_->add_item(std::make_unique<widgets::StringItem>(catstr));

    query.next_row();
  }
}

widgets::Row* ReportWindow::add_row() {
  // NewGUI port: the grid owns its rows; the reports fill them after adding
  auto row = std::make_unique<widgets::Row>();
  widgets::Row* added = row.get();
  grid_view_->add_row(std::move(row));
  return added;
}

/*
void ReportWindow::CalcAccountString()
{
    // Compile list of selected accounts
    fAccountString = "";
    for(std::int32_t i=0; i<gDatabase.CountAccounts(); i++)
    {
        AccountItem *accitem = (AccountItem*)fAccountList->ItemAt(i);
        if(accitem && accitem->IsSelected())
        {
            if(fAccountString.CountChars()>0)
                fAccountString << ",account_" << accitem->account->GetID();
            else
                fAccountString << "account_" << accitem->account->GetID();
        }
    }
}
*/
void ReportWindow::calc_category_string() {
  // Compile list of selected categories
  category_string_ = "";
  CppSQLite3Buffer buf_sql;
  for (std::int32_t i = 0; i < category_list_->count_items(); i++) {
    auto* catitem =
        dynamic_cast<widgets::StringItem*>(category_list_->item_at(i));
    if ((catitem != nullptr) && catitem->is_selected()) {
      if (count_chars(category_string_) > 0) {
        category_string_ += buf_sql.format(",%Q", catitem->text().c_str());
      } else {
        category_string_ += buf_sql.format("%Q", catitem->text().c_str());
      }
    }
  }
}

void ReportWindow::render_report() {
  grid_view_->make_empty();
  // NewGUI port: remove_column() gives the column back, dropping it deletes it
  widgets::Column* column = grid_view_->column_at(0);
  while (column != nullptr) {
    (void)grid_view_->remove_column(column);
    column = grid_view_->column_at(0);
  }

  if (account_list_->count_items() < 1 ||
      account_list_->current_selection() < 0) {
    return;
  }

  switch (report_mode_) {
    case ReportKind::cash_flow: {
      compute_cash_flow();
      break;
    }
    case ReportKind::net_worth: {
      compute_net_worth();
      break;
    }
    case ReportKind::transactions: {
      compute_transactions();
      break;
    }
    case ReportKind::budget: {
      compute_budget();
      break;
    }
    default:
      break;
  }
}

bool ReportWindow::quit_requested() {
  // We need to remove this window's observer object from each account's
  // notifier, or else we will crash the app after closing the window and
  // selecting an account

  for (std::int32_t i = 0; i < database().count_accounts(); i++) {
    Account* acc = database().account_at(i);
    if (acc == nullptr) {
      continue;
    }

    acc->remove_observer(this);
  }
  database().remove_observer(this);
  return true;
}

namespace {

int compare_stringitem(const widgets::ListItem* listitem1,
                       const widgets::ListItem* listitem2) {
  const auto* stritem1 = dynamic_cast<const widgets::StringItem*>(listitem1);
  const auto* stritem2 = dynamic_cast<const widgets::StringItem*>(listitem2);

  const int len1 =
      (stritem1 != nullptr) ? static_cast<int>(stritem1->text().size()) : 0;
  const int len2 =
      (stritem2 != nullptr) ? static_cast<int>(stritem2->text().size()) : 0;

  if (len1 < 1) {
    return (len2 < 1) ? 0 : 1;
  }
  if (len2 < 1) {
    return (len1 < 1) ? 0 : -1;
  }

  return stritem1->text().compare(stritem2->text());
}

}  // namespace

}  // namespace capitalbe_app
