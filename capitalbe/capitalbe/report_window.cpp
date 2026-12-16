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

#include <libngui/Catalog.hpp>
#include <libngui/ColumnListView.hpp>
#include <libngui/GridLayout.hpp>
#include <libngui/GroupLayout.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/LayoutUtils.hpp>
#include <libngui/ListItem.hpp>
#include <libngui/ListView.hpp>
#include <libngui/MenuField.hpp>
#include <libngui/Message.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/SeparatorView.hpp>
#include <libngui/StringItem.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextSystem.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Rect.hpp>

#include <algorithm>
#include <cstdint>
#include <ctime>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

using namespace ngui;

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "ReportWindow"

namespace capitalbe_app {

namespace {

int compare_stringitem(const BListItem* item1, const BListItem* item2);

}  // namespace

constexpr std::uint32_t m_report_cash_flow = ngui::FourCharCode("csfl");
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
    : BWindow(frame, B_TRANSLATE("Reports"), BWindowLook::Document,
              BWindowFlag::AutoUpdateSizeLimits),

      start_date_(get_current_year()),
      end_date_(get_current_date()),
      title_font_(BFont::Bold()),
      header_font_(BFont::Plain()) {
  std::string temp;

  header_font_.SetFace(BFontFace::Italic);

  // NewGUI port: the nested layouts are made by the builder (a nested layout
  // must be in its layout before views are added to it)
  BGroupLayout* accounts_layout = nullptr;
  BGroupLayout* subtotal_layout = nullptr;
  BGroupLayout* categories_layout = nullptr;
  BGroupLayout* reports_layout = nullptr;
  BGridLayout* dates_layout = nullptr;

  BGroupLayout* list_layout = nullptr;

  auto help = std::make_unique<HelpButton>("reports.html", nullptr);

  BLayoutBuilder::Group<>(this, BOrientation::Horizontal)
      .SetInsets(kUseWindowInsets)
      .AddGroup(BOrientation::Vertical, kUseSmallSpacing)
      .AddGroup(BOrientation::Vertical, 0, 5)
      .GetLayout(&accounts_layout)
      .End()
      .AddGroup(BOrientation::Vertical, 0, 1)
      .GetLayout(&subtotal_layout)
      .End()
      .AddGroup(BOrientation::Vertical, 0, 5)
      .GetLayout(&categories_layout)
      .End()
      .End()
      .AddGroup(BOrientation::Vertical)
      .AddGroup(BOrientation::Horizontal, kUseBigSpacing)
      .AddGroup(BOrientation::Vertical, 0)
      .GetLayout(&reports_layout)
      .End()
      .Add(std::make_unique<BSeparatorView>(BOrientation::Vertical,
                                            BBorderStyle::Plain))
      .AddGrid(kUseDefaultSpacing, 1.0F)
      .GetLayout(&dates_layout)
      .End()
      .AddGlue()
      .Add(std::move(help))
      .End()
      .AddGroup(BOrientation::Vertical, 1.0F)
      .GetLayout(&list_layout)
      .End()
      .End();

  // Reports
  auto reportmenu = std::make_unique<BMenu>("Reports");
  reportmenu->SetLabelFromMarked(true);

  temp = std::string(B_TRANSLATE_CONTEXT("Income", "CommonTerms")) + " / " +
         B_TRANSLATE_CONTEXT("Expenses", "CommonTerms");
  reportmenu->AddItem(std::make_unique<BMenuItem>(
      temp, std::make_unique<BMessage>(m_report_cash_flow)));
  reportmenu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Total worth"),
      std::make_unique<BMessage>(m_report_net_worth)));
  reportmenu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Transactions"),
      std::make_unique<BMessage>(m_report_transactions)));
  reportmenu->AddItem(std::make_unique<BMenuItem>(
      // The catalogs translate "Budget" in the main window's context.
      B_TRANSLATE_CONTEXT("Budget", "MainWindow"),
      std::make_unique<BMessage>(m_report_budget)));
  reportmenu->SetRadioMode(true);
  reportmenu->ItemAt(0L)->SetMarked(true);

  reports_layout->AddView(
      std::make_unique<BStringView>("reportsv", B_TRANSLATE("Reports:")));
  reports_layout->SetExplicitSize(
      {.w = BFont::Plain().StringWidth(temp) + 64, .h = kSizeUnset});

  auto report_field =
      std::make_unique<BMenuField>("reportfield", "", std::move(reportmenu));
  report_field_ = report_field.get();
  reports_layout->AddView(std::move(report_field));

  // Accounts
  accounts_layout->AddView(
      std::make_unique<BStringView>("accountsv", B_TRANSLATE("Accounts:")));

  auto account_list = std::make_unique<BListView>(
      "reportaccountlist", BListViewType::MultipleSelection);
  account_list_ = account_list.get();
  auto scrollview = std::make_unique<BScrollView>(
      "accountscroller", std::move(account_list), BViewFlags{}, false, true);
  scrollview->SetExplicitSize(
      {.w = BFont::Plain().StringWidth("aQuiteLongishAccountName"),
       .h = kSizeUnset});
  accounts_layout->AddView(std::move(scrollview));

  //  This is disabled because otherwise the report is rendered once for each
  //  account added when the report window is shown initially

  // Subtotal
  subtotal_layout->AddView(
      std::make_unique<BStringView>("subtotalsv", B_TRANSLATE("Subtotal:")));

  auto subtotalmenu = std::make_unique<BMenu>("Subtotal");
  subtotalmenu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("None"), std::make_unique<BMessage>(m_subtotal_none)));
  subtotalmenu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Month"), std::make_unique<BMessage>(m_subtotal_month)));
  subtotalmenu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Quarter"), std::make_unique<BMessage>(m_subtotal_quarter)));
  subtotalmenu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Year"), std::make_unique<BMessage>(m_subtotal_year)));
  subtotalmenu->SetLabelFromMarked(true);
  subtotalmenu->SetRadioMode(true);
  subtotalmenu->ItemAt(0)->SetMarked(true);

  auto subtotal_field = std::make_unique<BMenuField>("subtotalfield", "",
                                                     std::move(subtotalmenu));
  subtotal_field_ = subtotal_field.get();
  subtotal_layout->AddView(std::move(subtotal_field));

  // Categories
  categories_layout->AddView(
      std::make_unique<BStringView>("catsv", B_TRANSLATE("Categories:")));

  // NewGUI port: with frame events, so that the list keeps its scroll bar
  // right when the window is resized (Haiku: ReportWindow::FrameResized())
  auto category_list = std::make_unique<BListView>(
      "reportcattlist", BListViewType::MultipleSelection,
      BViewFlag::WillDraw | BViewFlag::FullUpdateOnResize |
          BViewFlag::Navigable | BViewFlag::FrameEvents);
  category_list_ = category_list.get();
  auto category_scroller = std::make_unique<BScrollView>(
      "catscroller", std::move(category_list), BViewFlags{}, false, true);
  category_scroller_ = category_scroller.get();
  categories_layout->AddView(std::move(category_scroller));
  category_list_->SetSelectionMessage(
      std::make_unique<BMessage>(m_categories_changed));
  category_list_->SetInvocationMessage(
      std::make_unique<BMessage>(m_categories_changed));

  // Dates
  std::string datestring;
  Locale::date_to_string(get_current_year(), datestring);

  temp = B_TRANSLATE("Starting date:");

  auto start_date_box = std::make_unique<DateBox>(
      "startdate", temp.c_str(), datestring.c_str(),
      std::make_unique<BMessage>(m_start_date_changed));
  start_date_box_ = start_date_box.get();
  start_date_box_->set_date(get_current_year());
  auto calendar_start_button =
      std::make_unique<CalendarButton>(start_date_box_);

  // NewGUI port: the item holds the date box until the layout makes it a
  // child of the widget (Haiku's layout adopted the parentless view itself)
  std::unique_ptr<BLayoutItem> start_date_item =
      start_date_box_->CreateTextViewLayoutItem();
  std::ignore = start_date_item->TakeView(std::move(start_date_box));

  auto calendar_start_widget =
      std::make_unique<BView>("calendarstartwidget", BViewFlag::WillDraw);
  BLayoutBuilder::Group<>(calendar_start_widget.get(), BOrientation::Horizontal,
                          -2)
      .Add(std::move(start_date_item))
      .Add(std::move(calendar_start_button));

  dates_layout->AddView(std::make_unique<BStringView>("startdate", temp), 0, 0);
  dates_layout->AddView(std::move(calendar_start_widget), 1, 0);
  start_date_box_->get_filter()->set_messenger(
      std::make_unique<BMessenger>(this));

  Locale::date_to_string(get_current_date(), datestring);
  temp = B_TRANSLATE("Ending date:");

  auto end_date_box =
      std::make_unique<DateBox>("enddate", temp.c_str(), datestring.c_str(),
                                std::make_unique<BMessage>(m_end_date_changed));
  end_date_box_ = end_date_box.get();
  end_date_box_->set_date(get_current_date());
  auto calendar_end_button = std::make_unique<CalendarButton>(end_date_box_);

  std::unique_ptr<BLayoutItem> end_date_item =
      end_date_box_->CreateTextViewLayoutItem();
  std::ignore = end_date_item->TakeView(std::move(end_date_box));

  auto calendar_end_widget =
      std::make_unique<BView>("calendarendwidget", BViewFlag::WillDraw);
  BLayoutBuilder::Group<>(calendar_end_widget.get(), BOrientation::Horizontal,
                          -2)
      .Add(std::move(end_date_item))
      .Add(std::move(calendar_end_button));

  dates_layout->AddView(std::make_unique<BStringView>("enddate", temp), 0, 1);
  dates_layout->AddView(std::move(calendar_end_widget), 1, 1);
  end_date_box_->get_filter()->set_messenger(
      std::make_unique<BMessenger>(this));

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

  auto grid_view = std::make_unique<BColumnListView>(
      "gridview", BViewFlag::WillDraw, BBorderStyle::Fancy);
  grid_view_ = grid_view.get();
  list_layout->AddView(std::move(grid_view));

  // Configuring to make it look good and not like a grid
  // NewGUI port: NewGUI's BColumnListView has no SetEditMode() (it never edits)
  grid_view_->SetColumnFlags(BColumnFlag::Resize);
  grid_view_->SetSortingEnabled(false);

  set_notify_target(this);
  database().add_observer(this);
  for (int32 i = 0; i < database().count_accounts(); i++) {
    Account* acc = database().account_at(i);
    if (acc == nullptr) {
      continue;
    }

    add_account(acc);
  }

  account_list_->SortItems(compare_stringitem);
  category_list_->SortItems(compare_stringitem);

  for (int32 i = 0; i < account_list_->CountItems(); i++) {
    auto* item = dynamic_cast<BStringItem*>(account_list_->ItemAt(i));
    if (item == nullptr) {
      continue;
    }

    Account* itemaccount = database().account_by_name(item->Text().c_str());
    if ((itemaccount != nullptr) && (!itemaccount->is_closed())) {
      account_list_->Select(i, true);
    }
  }
  //  fAccountList->Select(0,fAccountList->CountItems()-1,true);
  category_list_->Select(0, category_list_->CountItems() - 1, true);

  calc_category_string();

  report_field_->MakeFocus(true);

  account_list_->SetSelectionMessage(
      std::make_unique<BMessage>(m_toggle_account));
}

void ReportWindow::handle_notify(const uint64& value, const BMessage* msg) {
  // NewGUI port: runs on this window's thread (dispatch_notification()), so
  // the window is not locked any more

  if ((value & watch_account) != 0U) {
    const void* pointer =
        msg != nullptr ? msg->GetPointer("item", nullptr) : nullptr;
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

void ReportWindow::MessageReceived(BMessage* msg) {
  if (dispatch_notification(msg)) {
    return;
  }

  switch (msg->what) {
    case m_previous_field: {
      if (start_date_box_->TextView()->IsFocus()) {
        category_list_->MakeFocus();
      } else if (end_date_box_->TextView()->IsFocus()) {
        start_date_box_->MakeFocus();
      }
      break;
    }
    case m_next_field: {
      if (start_date_box_->TextView()->IsFocus()) {
        end_date_box_->MakeFocus();
      } else if (end_date_box_->TextView()->IsFocus()) {
        grid_view_->MakeFocus();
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
      if (Locale::string_to_date(std::string(start_date_box_->Text()).c_str(),
                                 temp) == Status::ok) {
        start_date_ = temp;
        start_date_ = std::min(start_date_, end_date_);
        render_report();
      } else {
        show_alert(
            B_TRANSLATE_CONTEXT(
                "CapitalBe didn't understand the date you entered",
                "TextInput"),
            B_TRANSLATE_CONTEXT("CapitalBe understands lots of different "
                                "ways of entering dates. "
                                "Apparently, this wasn't one of them. "
                                "You'll need to change how you "
                                "entered this date. Sorry.",
                                "TextInput"));
        start_date_box_->MakeFocus(true);
        break;
      }

      std::string formatted;
      Locale::date_to_string(start_date_, formatted);
      start_date_box_->SetText(formatted);

      break;
    }
    case m_end_date_changed: {
      time_t temp = 0;
      if (Locale::string_to_date(std::string(end_date_box_->Text()).c_str(),
                                 temp) == Status::ok) {
        end_date_ = temp;
        start_date_ = std::min(start_date_, end_date_);
        render_report();
      } else {
        show_alert(
            B_TRANSLATE_CONTEXT(
                "CapitalBe didn't understand the date you entered",
                "TextInput"),
            B_TRANSLATE_CONTEXT("CapitalBe understands lots of different "
                                "ways of entering dates. "
                                "Apparently, this wasn't one of them. "
                                "You'll need to change how you "
                                "entered this date. Sorry.",
                                "TextInput"));
        end_date_box_->MakeFocus(true);
        break;
      }

      std::string formatted;
      Locale::date_to_string(end_date_, formatted);
      end_date_box_->SetText(formatted);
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

      if (grid_view_->IsHidden()) {
        grid_view_->Show();
        graph_view_->Hide();
      } else {
        grid_view_->Hide();
        graph_view_->Show();
      }
      break;
    }
    default:
      BWindow::MessageReceived(msg);
  }
}

void ReportWindow::add_account(Account* acc) {
  if (acc == nullptr) {
    return;
  }

  acc->add_observer(this);

  account_list_->AddItem(std::make_unique<AccountItem>(acc));

  const std::string command =
      "SELECT category FROM account_" + std::to_string(acc->get_id()) + ";";
  CppSQLite3Query query =
      database().db_query(command.c_str(), "ReportWindow::AddAccount");

  while (!query.eof()) {
    const std::string catstr = query.get_string_field(0);
    if (count_chars(catstr) < 1 ||
        catstr == B_TRANSLATE_CONTEXT("Opening balance", "CommonTerms")) {
      query.next_row();
      continue;
    }

    // Make sure that the category is not already in the list.
    BStringItem* existing = nullptr;
    for (int32 k = 0; k < category_list_->CountItems(); k++) {
      auto* item = dynamic_cast<BStringItem*>(category_list_->ItemAt(k));
      if (item == nullptr) {
        continue;
      }

      if (i_compare(catstr, item->Text()) == 0) {
        existing = item;
        break;
      }
    }

    if (existing != nullptr) {
      query.next_row();
      continue;
    }

    category_list_->AddItem(std::make_unique<BStringItem>(catstr));

    query.next_row();
  }
}

BRow* ReportWindow::add_row() {
  // NewGUI port: the grid owns its rows; the reports fill them after adding
  auto row = std::make_unique<BRow>();
  BRow* added = row.get();
  grid_view_->AddRow(std::move(row));
  return added;
}

/*
void ReportWindow::CalcAccountString()
{
    // Compile list of selected accounts
    fAccountString = "";
    for(int32 i=0; i<gDatabase.CountAccounts(); i++)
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
  for (int32 i = 0; i < category_list_->CountItems(); i++) {
    auto* catitem = dynamic_cast<BStringItem*>(category_list_->ItemAt(i));
    if ((catitem != nullptr) && catitem->IsSelected()) {
      if (count_chars(category_string_) > 0) {
        category_string_ += buf_sql.format(",%Q", catitem->Text().c_str());
      } else {
        category_string_ += buf_sql.format("%Q", catitem->Text().c_str());
      }
    }
  }
}

void ReportWindow::render_report() {
  grid_view_->Clear();
  // NewGUI port: RemoveColumn() gives the column back, dropping it deletes it
  BColumn* column = grid_view_->ColumnAt(0);
  while (column != nullptr) {
    grid_view_->RemoveColumn(column);
    column = grid_view_->ColumnAt(0);
  }

  if (account_list_->CountItems() < 1 ||
      account_list_->CurrentSelection() < 0) {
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

bool ReportWindow::QuitRequested() {
  // We need to remove this window's observer object from each account's
  // notifier, or else we will crash the app after closing the window and
  // selecting an account

  for (int32 i = 0; i < database().count_accounts(); i++) {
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

int compare_stringitem(const BListItem* listitem1, const BListItem* listitem2) {
  const auto* stritem1 = dynamic_cast<const BStringItem*>(listitem1);
  const auto* stritem2 = dynamic_cast<const BStringItem*>(listitem2);

  const int len1 =
      (stritem1 != nullptr) ? static_cast<int>(stritem1->Text().size()) : 0;
  const int len2 =
      (stritem2 != nullptr) ? static_cast<int>(stritem2->Text().size()) : 0;

  if (len1 < 1) {
    return (len2 < 1) ? 0 : 1;
  }
  if (len2 < 1) {
    return (len1 < 1) ? 0 : -1;
  }

  return stritem1->Text().compare(stritem2->Text());
}

}  // namespace

}  // namespace capitalbe_app
