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

#include <ngui/Catalog.h>
#include <ngui/ColumnTypes.h>
#include <ngui/GridLayout.h>
#include <ngui/GroupLayout.h>
#include <ngui/LayoutBuilder.h>
#include <ngui/Messenger.h>
#include <ngui/SeparatorView.h>
#include <ngui/StringView.h>
#include <ngui/TextView.h>
#include <ngui/View.h>

#include <capitalbe/calendar_button.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/date_box.hpp>
#include <capitalbe/help.hpp>
#include <capitalbe/msg_defs.hpp>
#include <capitalbe/preferences.hpp>
#include <capitalbe/report_grid.hpp>
#include <capitalbe/sticky_draw_button.hpp>
#include <capitalbe/time_support.hpp>

using namespace ngui;

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "ReportWindow"

int compare_stringitem(const BListItem* item1, const BListItem* item2);

enum {
  M_REPORT_CASH_FLOW = 'csfl',
  M_REPORT_NET_WORTH,
  M_REPORT_TRANSACTIONS,
  M_REPORT_BUDGET,

  M_START_DATE_CHANGED,
  M_END_DATE_CHANGED,
  M_CATEGORIES_CHANGED,

  M_SUBTOTAL_NONE,
  M_SUBTOTAL_MONTH,
  M_SUBTOTAL_QUARTER,
  M_SUBTOTAL_YEAR,

  M_TOGGLE_ACCOUNT,
  M_TOGGLE_GRAPH
};

ReportWindow::ReportWindow(gfx::Rect frame)
    // NewGUI port: B_ASYNCHRONOUS_CONTROLS is gone (NewGUI's controls always
    // are)
    : BWindow(frame, B_TRANSLATE("Reports"), BWindowLook::Document,
              BWindowFlag::AutoUpdateSizeLimits),
      fGraphView(NULL),
      fGraphButton(NULL),
      fSubtotalMode(SUBTOTAL_NONE),
      fReportMode(REPORT_CASH_FLOW),
      fStartDate(GetCurrentYear()),
      fEndDate(GetCurrentDate()),
      fTitleFont(BFont::Bold()),
      fHeaderFont(BFont::Plain()) {
  std::string temp;

  fHeaderFont.SetFace(BFontFace::Italic);

  // NewGUI port: the nested layouts are made by the builder (a nested layout
  // must be in its layout before views are added to it)
  BGroupLayout* accountsLayout = NULL;
  BGroupLayout* subtotalLayout = NULL;
  BGroupLayout* categoriesLayout = NULL;
  BGroupLayout* reportsLayout = NULL;
  BGridLayout* datesLayout = NULL;

  BGroupLayout* listLayout = NULL;

  auto help = std::make_unique<HelpButton>("reports.html", nullptr);

  BLayoutBuilder::Group<>(this, BOrientation::Horizontal)
      .SetInsets(kUseWindowInsets)
      .AddGroup(BOrientation::Vertical, kUseSmallSpacing)
      .AddGroup(BOrientation::Vertical, 0, 5)
      .GetLayout(&accountsLayout)
      .End()
      .AddGroup(BOrientation::Vertical, 0, 1)
      .GetLayout(&subtotalLayout)
      .End()
      .AddGroup(BOrientation::Vertical, 0, 5)
      .GetLayout(&categoriesLayout)
      .End()
      .End()
      .AddGroup(BOrientation::Vertical)
      .AddGroup(BOrientation::Horizontal, kUseBigSpacing)
      .AddGroup(BOrientation::Vertical, 0)
      .GetLayout(&reportsLayout)
      .End()
      .Add(std::make_unique<BSeparatorView>(BOrientation::Vertical,
                                            BBorderStyle::Plain))
      .AddGrid(kUseDefaultSpacing, 1.0f)
      .GetLayout(&datesLayout)
      .End()
      .AddGlue()
      .Add(std::move(help))
      .End()
      .AddGroup(BOrientation::Vertical, 1.0f)
      .GetLayout(&listLayout)
      .End()
      .End();

  // Reports
  auto reportmenu = std::make_unique<BMenu>("Reports");
  reportmenu->SetLabelFromMarked(true);

  //  TODO: Re-enable the Budget report
  //  reportmenu->AddItem(std::make_unique<BMenuItem>(B_TRANSLATE("Budget"),
  //      std::make_unique<BMessage>(M_REPORT_BUDGET)));
  temp = std::string(B_TRANSLATE_CONTEXT("Income", "CommonTerms")) + " / " +
         B_TRANSLATE_CONTEXT("Expenses", "CommonTerms");
  reportmenu->AddItem(std::make_unique<BMenuItem>(
      temp, std::make_unique<BMessage>(M_REPORT_CASH_FLOW)));
  reportmenu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Total worth"),
      std::make_unique<BMessage>(M_REPORT_NET_WORTH)));
  reportmenu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Transactions"),
      std::make_unique<BMessage>(M_REPORT_TRANSACTIONS)));
  reportmenu->SetRadioMode(true);
  reportmenu->ItemAt(0L)->SetMarked(true);

  fReportMode = REPORT_CASH_FLOW;

  reportsLayout->AddView(
      std::make_unique<BStringView>("reportsv", B_TRANSLATE("Reports:")));
  reportsLayout->SetExplicitSize(
      {BFont::Plain().StringWidth(temp) + 64, kSizeUnset});

  auto reportField =
      std::make_unique<BMenuField>("reportfield", "", std::move(reportmenu));
  fReportField = reportField.get();
  reportsLayout->AddView(std::move(reportField));

  // Accounts
  accountsLayout->AddView(
      std::make_unique<BStringView>("accountsv", B_TRANSLATE("Accounts:")));

  auto accountList = std::make_unique<BListView>(
      "reportaccountlist", BListViewType::MultipleSelection);
  fAccountList = accountList.get();
  auto scrollview = std::make_unique<BScrollView>(
      "accountscroller", std::move(accountList), BViewFlags{}, false, true);
  scrollview->SetExplicitSize(
      {BFont::Plain().StringWidth("aQuiteLongishAccountName"), kSizeUnset});
  accountsLayout->AddView(std::move(scrollview));

  //  This is disabled because otherwise the report is rendered once for each
  //  account added when the report window is shown initially

  // Subtotal
  subtotalLayout->AddView(
      std::make_unique<BStringView>("subtotalsv", B_TRANSLATE("Subtotal:")));

  auto subtotalmenu = std::make_unique<BMenu>("Subtotal");
  subtotalmenu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("None"), std::make_unique<BMessage>(M_SUBTOTAL_NONE)));
  subtotalmenu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Month"), std::make_unique<BMessage>(M_SUBTOTAL_MONTH)));
  subtotalmenu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Quarter"), std::make_unique<BMessage>(M_SUBTOTAL_QUARTER)));
  subtotalmenu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Year"), std::make_unique<BMessage>(M_SUBTOTAL_YEAR)));
  subtotalmenu->SetLabelFromMarked(true);
  subtotalmenu->SetRadioMode(true);
  subtotalmenu->ItemAt(0)->SetMarked(true);

  auto subtotalField = std::make_unique<BMenuField>("subtotalfield", "",
                                                    std::move(subtotalmenu));
  fSubtotalField = subtotalField.get();
  subtotalLayout->AddView(std::move(subtotalField));

  // Categories
  categoriesLayout->AddView(
      std::make_unique<BStringView>("catsv", B_TRANSLATE("Categories:")));

  // NewGUI port: with frame events, so that the list keeps its scroll bar
  // right when the window is resized (Haiku: ReportWindow::FrameResized())
  auto categoryList = std::make_unique<BListView>(
      "reportcattlist", BListViewType::MultipleSelection,
      BViewFlag::WillDraw | BViewFlag::FullUpdateOnResize |
          BViewFlag::Navigable | BViewFlag::FrameEvents);
  fCategoryList = categoryList.get();
  auto categoryScroller = std::make_unique<BScrollView>(
      "catscroller", std::move(categoryList), BViewFlags{}, false, true);
  fCategoryScroller = categoryScroller.get();
  categoriesLayout->AddView(std::move(categoryScroller));
  fCategoryList->SetSelectionMessage(
      std::make_unique<BMessage>(M_CATEGORIES_CHANGED));
  fCategoryList->SetInvocationMessage(
      std::make_unique<BMessage>(M_CATEGORIES_CHANGED));

  // Dates
  std::string datestring;
  gDefaultLocale.DateToString(GetCurrentYear(), datestring);

  temp = B_TRANSLATE("Starting date:");

  auto startDateBox = std::make_unique<DateBox>(
      "startdate", temp.c_str(), datestring.c_str(),
      std::make_unique<BMessage>(M_START_DATE_CHANGED));
  fStartDateBox = startDateBox.get();
  fStartDateBox->SetDate(GetCurrentYear());
  auto calendarStartButton = std::make_unique<CalendarButton>(fStartDateBox);

  // NewGUI port: the item holds the date box until the layout makes it a
  // child of the widget (Haiku's layout adopted the parentless view itself)
  std::unique_ptr<BLayoutItem> startDateItem =
      fStartDateBox->CreateTextViewLayoutItem();
  (void)startDateItem->TakeView(std::move(startDateBox));

  auto calendarStartWidget =
      std::make_unique<BView>("calendarstartwidget", BViewFlag::WillDraw);
  BLayoutBuilder::Group<>(calendarStartWidget.get(), BOrientation::Horizontal,
                          -2)
      .Add(std::move(startDateItem))
      .Add(std::move(calendarStartButton));

  datesLayout->AddView(std::make_unique<BStringView>("startdate", temp), 0, 0);
  datesLayout->AddView(std::move(calendarStartWidget), 1, 0);
  fStartDateBox->GetFilter()->SetMessenger(std::make_unique<BMessenger>(this));

  gDefaultLocale.DateToString(GetCurrentDate(), datestring);
  temp = B_TRANSLATE("Ending date:");

  auto endDateBox =
      std::make_unique<DateBox>("enddate", temp.c_str(), datestring.c_str(),
                                std::make_unique<BMessage>(M_END_DATE_CHANGED));
  fEndDateBox = endDateBox.get();
  fEndDateBox->SetDate(GetCurrentDate());
  auto calendarEndButton = std::make_unique<CalendarButton>(fEndDateBox);

  std::unique_ptr<BLayoutItem> endDateItem =
      fEndDateBox->CreateTextViewLayoutItem();
  (void)endDateItem->TakeView(std::move(endDateBox));

  auto calendarEndWidget =
      std::make_unique<BView>("calendarendwidget", BViewFlag::WillDraw);
  BLayoutBuilder::Group<>(calendarEndWidget.get(), BOrientation::Horizontal, -2)
      .Add(std::move(endDateItem))
      .Add(std::move(calendarEndButton));

  datesLayout->AddView(std::make_unique<BStringView>("enddate", temp), 0, 1);
  datesLayout->AddView(std::move(calendarEndWidget), 1, 1);
  fEndDateBox->GetFilter()->SetMessenger(std::make_unique<BMessenger>(this));

  // TODO: Implement graph support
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

  auto gridView = std::make_unique<BColumnListView>(
      "gridview", BViewFlag::WillDraw, BBorderStyle::Fancy);
  fGridView = gridView.get();
  listLayout->AddView(std::move(gridView));

  // Configuring to make it look good and not like a grid
  // NewGUI port: NewGUI's BColumnListView has no SetEditMode() (it never edits)
  fGridView->SetColumnFlags(BColumnFlag::Resize);
  fGridView->SetSortingEnabled(false);

  SetNotifyTarget(this);
  gDatabase.AddObserver(this);
  for (int32 i = 0; i < gDatabase.CountAccounts(); i++) {
    Account* acc = gDatabase.AccountAt(i);
    if (!acc) {
      continue;
    }

    _AddAccount(acc);
  }

  fAccountList->SortItems(compare_stringitem);
  fCategoryList->SortItems(compare_stringitem);

  for (int32 i = 0; i < fAccountList->CountItems(); i++) {
    BStringItem* item = (BStringItem*)fAccountList->ItemAt(i);
    if (!item) {
      continue;
    }

    Account* itemaccount = gDatabase.AccountByName(item->Text().c_str());
    if (itemaccount && (!itemaccount->IsClosed())) {
      fAccountList->Select(i, true);
    }
  }
  //  fAccountList->Select(0,fAccountList->CountItems()-1,true);
  fCategoryList->Select(0, fCategoryList->CountItems() - 1, true);

  _CalcCategoryString();

  fReportField->MakeFocus(true);

  fAccountList->SetSelectionMessage(
      std::make_unique<BMessage>(M_TOGGLE_ACCOUNT));
}

void ReportWindow::HandleNotify(const uint64& value, const BMessage* msg) {
  // NewGUI port: runs on this window's thread (DispatchNotification()), so
  // the window is not locked any more

  if (value & WATCH_ACCOUNT) {
    const void* pointer =
        msg != NULL ? msg->GetPointer("item", nullptr) : nullptr;
    Account* acc = static_cast<Account*>(const_cast<void*>(pointer));
    if (acc == NULL) {
      return;
    }

    // a deleted, renamed or changed account changes nothing here, as in
    // Haiku's code
    if (value & WATCH_CREATE) {
      _AddAccount(acc);
    }
  } else if (value & WATCH_TRANSACTION) {
  }
  _RenderReport();
}

void ReportWindow::MessageReceived(BMessage* msg) {
  if (DispatchNotification(msg)) {
    return;
  }

  switch (msg->what) {
    case M_PREVIOUS_FIELD: {
      if (fStartDateBox->TextView()->IsFocus()) {
        fCategoryList->MakeFocus();
      } else if (fEndDateBox->TextView()->IsFocus()) {
        fStartDateBox->MakeFocus();
      }
      break;
    }
    case M_NEXT_FIELD: {
      if (fStartDateBox->TextView()->IsFocus()) {
        fEndDateBox->MakeFocus();
      } else if (fEndDateBox->TextView()->IsFocus()) {
        fGridView->MakeFocus();
      }
      break;
    }
    case M_REPORT_CASH_FLOW: {
      fReportMode = REPORT_CASH_FLOW;
      _RenderReport();
      break;
    }
    case M_REPORT_NET_WORTH: {
      fReportMode = REPORT_NET_WORTH;
      _RenderReport();
      break;
    }
    case M_REPORT_TRANSACTIONS: {
      fReportMode = REPORT_TRANSACTIONS;
      _RenderReport();
      break;
    }
    case M_REPORT_BUDGET: {
      fReportMode = REPORT_BUDGET;
      _RenderReport();
      break;
    }

    case M_SUBTOTAL_NONE: {
      fSubtotalMode = SUBTOTAL_NONE;
      _RenderReport();
      break;
    }
    case M_SUBTOTAL_MONTH: {
      fSubtotalMode = SUBTOTAL_MONTH;
      _RenderReport();
      break;
    }
    case M_SUBTOTAL_QUARTER: {
      fSubtotalMode = SUBTOTAL_QUARTER;
      _RenderReport();
      break;
    }
    case M_SUBTOTAL_YEAR: {
      fSubtotalMode = SUBTOTAL_YEAR;
      _RenderReport();
      break;
    }

    case M_START_DATE_CHANGED: {
      time_t temp;
      if (gDefaultLocale.StringToDate(
              std::string(fStartDateBox->Text()).c_str(), temp) == B_OK) {
        fStartDate = temp;
        if (fStartDate > fEndDate) {
          fStartDate = fEndDate;
        }
        _RenderReport();
      } else {
        ShowAlert(B_TRANSLATE_CONTEXT(
                      "CapitalBe didn't understand the date you entered",
                      "TextInput"),
                  B_TRANSLATE_CONTEXT("CapitalBe understands lots of different "
                                      "ways of entering dates. "
                                      "Apparently, this wasn't one of them. "
                                      "You'll need to change how you "
                                      "entered this date. Sorry.",
                                      "TextInput"));
        fStartDateBox->MakeFocus(true);
        break;
      }

      std::string formatted;
      gDefaultLocale.DateToString(fStartDate, formatted);
      fStartDateBox->SetText(formatted);

      break;
    }
    case M_END_DATE_CHANGED: {
      time_t temp;
      if (gDefaultLocale.StringToDate(std::string(fEndDateBox->Text()).c_str(),
                                      temp) == B_OK) {
        fEndDate = temp;
        if (fStartDate > fEndDate) {
          fStartDate = fEndDate;
        }
        _RenderReport();
      } else {
        ShowAlert(B_TRANSLATE_CONTEXT(
                      "CapitalBe didn't understand the date you entered",
                      "TextInput"),
                  B_TRANSLATE_CONTEXT("CapitalBe understands lots of different "
                                      "ways of entering dates. "
                                      "Apparently, this wasn't one of them. "
                                      "You'll need to change how you "
                                      "entered this date. Sorry.",
                                      "TextInput"));
        fEndDateBox->MakeFocus(true);
        break;
      }

      std::string formatted;
      gDefaultLocale.DateToString(fEndDate, formatted);
      fEndDateBox->SetText(formatted);
      break;
    }
    case M_CATEGORIES_CHANGED: {
      _CalcCategoryString();
      _RenderReport();
      break;
    }
    case M_TOGGLE_ACCOUNT: {
      _RenderReport();
      break;
    }
    case M_TOGGLE_GRAPH: {
      // NewGUI port: there is no graph view yet (the original crashed here)
      if (fGraphView == NULL) {
        break;
      }

      if (fGridView->IsHidden()) {
        fGridView->Show();
        fGraphView->Hide();
      } else {
        fGridView->Hide();
        fGraphView->Show();
      }
      break;
    }
    default:
      BWindow::MessageReceived(msg);
  }
}

void ReportWindow::_AddAccount(Account* acc) {
  if (!acc) {
    return;
  }

  acc->AddObserver(this);

  fAccountList->AddItem(std::make_unique<AccountItem>(acc));

  std::string command =
      "SELECT category FROM account_" + std::to_string(acc->GetID()) + ";";
  CppSQLite3Query query =
      gDatabase.DBQuery(command.c_str(), "ReportWindow::AddAccount");

  while (!query.eof()) {
    std::string catstr = query.getStringField(0);
    if (CountChars(catstr) < 1 ||
        catstr == B_TRANSLATE_CONTEXT("Opening balance", "CommonTerms")) {
      query.nextRow();
      continue;
    }

    // Make sure that the category is not already in the list.
    BStringItem* existing = NULL;
    for (int32 k = 0; k < fCategoryList->CountItems(); k++) {
      BStringItem* item = (BStringItem*)fCategoryList->ItemAt(k);
      if (!item) {
        continue;
      }

      if (ICompare(catstr, item->Text()) == 0) {
        existing = item;
        break;
      }
    }

    if (existing) {
      query.nextRow();
      continue;
    }

    fCategoryList->AddItem(std::make_unique<BStringItem>(catstr));

    query.nextRow();
  }
}

BRow* ReportWindow::_AddRow() {
  // NewGUI port: the grid owns its rows; the reports fill them after adding
  auto row = std::make_unique<BRow>();
  BRow* added = row.get();
  fGridView->AddRow(std::move(row));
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
void ReportWindow::_CalcCategoryString() {
  // Compile list of selected categories
  fCategoryString = "";
  CppSQLite3Buffer bufSQL;
  for (int32 i = 0; i < fCategoryList->CountItems(); i++) {
    BStringItem* catitem = (BStringItem*)fCategoryList->ItemAt(i);
    if (catitem && catitem->IsSelected()) {
      if (CountChars(fCategoryString) > 0) {
        fCategoryString += bufSQL.format(",%Q", catitem->Text().c_str());
      } else {
        fCategoryString += bufSQL.format("%Q", catitem->Text().c_str());
      }
    }
  }
}

void ReportWindow::_RenderReport() {
  fGridView->Clear();
  // NewGUI port: RemoveColumn() gives the column back, dropping it deletes it
  BColumn* column = fGridView->ColumnAt(0);
  while (column) {
    fGridView->RemoveColumn(column);
    column = fGridView->ColumnAt(0);
  }

  if (fAccountList->CountItems() < 1 || fAccountList->CurrentSelection() < 0) {
    return;
  }

  switch (fReportMode) {
    case REPORT_CASH_FLOW: {
      _ComputeCashFlow();
      break;
    }
    case REPORT_NET_WORTH: {
      _ComputeNetWorth();
      break;
    }
    case REPORT_TRANSACTIONS: {
      _ComputeTransactions();
      break;
    }
    case REPORT_BUDGET: {
      _ComputeBudget();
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

  for (int32 i = 0; i < gDatabase.CountAccounts(); i++) {
    Account* acc = gDatabase.AccountAt(i);
    if (!acc) {
      continue;
    }

    acc->RemoveObserver(this);
  }
  gDatabase.RemoveObserver(this);
  return true;
}

int compare_stringitem(const BListItem* listitem1, const BListItem* listitem2) {
  const BStringItem* stritem1 = (const BStringItem*)listitem1;
  const BStringItem* stritem2 = (const BStringItem*)listitem2;

  int len1 = stritem1 ? static_cast<int>(stritem1->Text().size()) : 0;
  int len2 = stritem2 ? static_cast<int>(stritem2->Text().size()) : 0;

  if (len1 < 1) {
    return (len2 < 1) ? 0 : 1;
  } else if (len2 < 1) {
    return (len1 < 1) ? 0 : -1;
  }

  return stritem1->Text().compare(stritem2->Text());
}
