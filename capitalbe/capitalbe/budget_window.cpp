/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  bitigchi (Emir Sari)
 *  humdinger (Joachim Seemer)
 *  dospuntos (Johan Wagenheim)
 *  raefaldhia
 *  waddlesplash (Augustin Cavalier)
 */
#include <capitalbe/budget_window.hpp>

#include <ngui/Catalog.h>
#include <ngui/ColumnTypes.h>
#include <ngui/Font.h>
#include <ngui/LayoutBuilder.h>
#include <ngui/MenuBar.h>
#include <ngui/MenuItem.h>
#include <ngui/Message.h>
#include <ngui/NumberFormat.h>
#include <ngui/StringView.h>
#include <ngui/TextView.h>

#include <algorithm>
#include <memory>
#include <string>

#include <capitalbe/account.hpp>
#include <capitalbe/budget.hpp>
#include <capitalbe/currency_box.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/help.hpp>
#include <capitalbe/icon_menu_item.hpp>
#include <capitalbe/msg_defs.hpp>
#include <capitalbe/time_support.hpp>

using namespace ngui;

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "BudgetWindow"

enum {
  M_CATEGORIES_CHANGED = 'mccc',

  M_BUDGET_CATEGORIES,
  M_BUDGET_RECALCULATE,
  M_BUDGET_ZERO,

  M_SET_PERIOD_MONTH,
  M_SET_PERIOD_WEEK,
  M_SET_PERIOD_QUARTER,
  M_SET_PERIOD_YEAR,

  M_AMOUNT_CHANGED,
  M_SELECT_CATEGORY
};

extern int compare_stringitem(const void* item1, const void* item2);

namespace {

// NewGUI port: BString::Truncate(FindFirst(decimal)); a string without the
// decimal separator stays whole (Haiku's Truncate(B_ERROR) emptied it).
void TruncateAtDecimal(std::string& string, const std::string& decimal) {
  if (decimal.empty()) {
    return;
  }
  if (size_t pos = string.find(decimal); pos != std::string::npos) {
    string.resize(pos);
  }
}

}  // namespace

BudgetWindow::BudgetWindow(const gfx::Rect& frame)
    : BWindow(gfx::Rect{}, B_TRANSLATE("Budget"), BWindowLook::Document,
              BWindowFeel::Normal, BWindowFlag::AutoUpdateSizeLimits),
      fIncomeGrid(13, 0),
      fExpensesGrid(13, 0) {
  BNumberFormat numberFormatter;
  fDecimalSymbol = numberFormatter.DecimalSeparator();
  fBarOwner = std::make_unique<BMenuBar>("menubar");
  fBar = fBarOwner.get();
  fBar->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Recalculate all"),
      std::make_unique<BMessage>(M_BUDGET_RECALCULATE)));
  fBar->AddItem(
      std::make_unique<BMenuItem>(B_TRANSLATE("Set all to zero"),
                                  std::make_unique<BMessage>(M_BUDGET_ZERO)));

  // Help icon menu
  auto helpBar = std::make_unique<BMenuBar>("helpbar");
  {
    auto helpIcon = getHelpIcon();
    helpBar->AddItem(std::make_unique<IconMenuItem>(
        "", std::make_unique<BMessage>(M_HELP), helpIcon.get(), kMiniIconSize));
  }

  _BuildBudgetSummary();
  _BuildStatsAndEditor();
  _BuildCategoryList();

  BLayoutBuilder::Group<>(fCatBox, BOrientation::Vertical, 0.0f)
      .SetInsets(kUseDefaultSpacing, kUseBigSpacing, kUseDefaultSpacing,
                 kUseSmallSpacing)
      .Add(std::move(fAmountLabelOwner))
      .Add(std::move(fAmountBoxOwner))
      .AddGrid(kUseDefaultSpacing, 1.0f)
      .Add(std::move(fMonthlyOwner), 0, 0)
      .Add(std::move(fWeeklyOwner), 1, 0)
      .Add(std::move(fQuarterlyOwner), 0, 1)
      .Add(std::move(fAnnuallyOwner), 1, 1)
      .End();
  fAmountBox->SetText("");
  // NewGUI port: the box sends M_NEXT_FIELD … to itself (its
  // AttachedToWindow()), which passes them on to its parents and this window

  if (gDatabase.CountBudgetEntries() == 0) {
    _GenerateBudget(false);
  }

  _RefreshBudgetGrid();
  _RefreshCategories();
  _RefreshBudgetSummary();
  fCategoryList->MakeFocus(true);

  BLayoutBuilder::Group<>(this, BOrientation::Vertical, 0.0f)
      .SetInsets(0)
      .AddGroup(BOrientation::Horizontal, 0.0f)
      .Add(std::move(fBarOwner), 1.0f)
      .Add(std::move(helpBar), 0.0f)
      .End()
      .AddGroup(BOrientation::Vertical)
      .SetInsets(kUseDefaultSpacing, kUseSmallSpacing, kUseDefaultSpacing,
                 kUseDefaultSpacing)
      .AddGroup(BOrientation::Horizontal, 0, 1.0f)
      .Add(std::move(fCategoryListOwner))
      .AddGroup(BOrientation::Vertical, -2)
      .Add(std::move(fCatBoxOwner))
      .Add(std::move(fCatStatOwner))
      .End()
      .End()
      .Add(std::move(fBudgetSummaryOwner), 0.0f)
      .End();

  FontHeight fh;
  BFont::Plain().GetHeight(&fh);
  float rowheight = fh.ascent + fh.descent + fh.leading;
  rowheight = std::max(14.0f, rowheight);
  fBudgetSummary->SetExplicitMinSize(gfx::Size{kSizeUnset, rowheight * 6});

  ResizeToPreferred();
  ResizeBy(0, rowheight * 3);

  CenterIn(frame);
}

BudgetWindow::~BudgetWindow() {}

void BudgetWindow::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case M_HELP: {
      openDocumentation("budget.html", NULL);
      break;
    }
    case M_SELECT_CATEGORY: {
      _HandleCategorySelection();
      fAmountBox->MakeFocus(true);
      break;
    }
    case M_AMOUNT_CHANGED: {
      std::string str(fAmountBox->Text());
      if (CountChars(str) < 1) {
        str = "0";
      }

      Fixed f;
      if (gDefaultLocale.StringToCurrency(str.c_str(), f) != B_OK) {
        break;
      }
      f.Round();
      gDefaultLocale.CurrencyToString(f, str);
      TruncateAtDecimal(str, fDecimalSymbol);
      RemoveFirst(str, gDefaultLocale.CurrencySymbol());

      BRow* row = fCategoryList->CurrentSelection();
      if (!row) {
        break;
      }

      row->SetField(std::make_unique<BStringField>(str), 1);
      fCategoryList->UpdateRow(row);

      BudgetEntry entry;
      gDatabase.GetBudgetEntry(
          static_cast<BStringField*>(row->GetField(0))->String().c_str(),
          entry);
      entry.amount = f;
      if (entry.isexpense) {
        entry.amount.Invert();
      }
      gDatabase.AddBudgetEntry(entry);

      _RefreshBudgetGrid();
      _RefreshBudgetSummary();

      fBudgetSummary->SetFocusRow(entry.isexpense ? 1 : 0);
      fBudgetSummary->SetFocusRow(2);
      break;
    }
    case M_BUDGET_RECALCULATE: {
      _GenerateBudget(false);
      _RefreshBudgetGrid();
      _RefreshBudgetSummary();
      _RefreshCategories();
      break;
    }
    case M_BUDGET_ZERO: {
      _GenerateBudget(true);
      _RefreshBudgetGrid();
      _RefreshBudgetSummary();
      _RefreshCategories();
      break;
    }
    case M_SET_PERIOD_MONTH: {
      _SetPeriod(BUDGET_MONTHLY);
      break;
    }
    case M_SET_PERIOD_WEEK: {
      _SetPeriod(BUDGET_WEEKLY);
      break;
    }
    case M_SET_PERIOD_QUARTER: {
      _SetPeriod(BUDGET_QUARTERLY);
      break;
    }
    case M_SET_PERIOD_YEAR: {
      _SetPeriod(BUDGET_ANNUALLY);
      break;
    }
    case M_NEXT_FIELD: {
      if (fAmountBox->TextView()->IsFocus()) {
        fMonthly->MakeFocus(true);
      }
      break;
    }
    case M_PREVIOUS_FIELD: {
      if (fAmountBox->TextView()->IsFocus()) {
        fCategoryList->MakeFocus(true);
      }
      break;
    }
    default:
      BWindow::MessageReceived(msg);
  }
}

void BudgetWindow::_HandleCategorySelection() {
  BRow* row = fCategoryList->CurrentSelection();
  if (row == NULL) {
    fAmountBox->SetText("");
    fMonthly->SetValue(kControlOn);
    fStatAverageRow->SetField(std::make_unique<BStringField>(""), 1);
    fStatHighestRow->SetField(std::make_unique<BStringField>(""), 1);
    fStatLowestRow->SetField(std::make_unique<BStringField>(""), 1);
    return;
  }

  BudgetEntry entry;
  BStringField* strfield = static_cast<BStringField*>(row->GetField(0));
  if (strfield == NULL ||
      !gDatabase.GetBudgetEntry(strfield->String().c_str(), entry)) {
    return;
  }

  std::string label(B_TRANSLATE("Budget category: %category%"));
  if (size_t pos = label.find("%category%"); pos != std::string::npos) {
    label.replace(pos, strlen("%category%"), strfield->String());
  }
  fCatBox->SetLabel(label);

  switch (entry.period) {
    case BUDGET_WEEKLY: {
      fWeekly->SetValue(kControlOn);
      break;
    }
    case BUDGET_QUARTERLY: {
      fQuarterly->SetValue(kControlOn);
      break;
    }
    case BUDGET_ANNUALLY: {
      fAnnually->SetValue(kControlOn);
      break;
    }
    default: {
      fMonthly->SetValue(kControlOn);
      break;
    }
  }

  std::string str;
  gDefaultLocale.CurrencyToString(entry.amount.AbsoluteValue(), str);
  TruncateAtDecimal(str, fDecimalSymbol);
  RemoveFirst(str, gDefaultLocale.CurrencySymbol());
  fAmountBox->SetText(str);

  Fixed high, low, avg;
  _CalcStats(entry.name.c_str(), high, low, avg);

  gDefaultLocale.CurrencyToString(avg.AbsoluteValue(), str);
  RemoveFirst(str, gDefaultLocale.CurrencySymbol());
  fStatAverageRow->SetField(std::make_unique<BStringField>(str), 1);

  gDefaultLocale.CurrencyToString(high.AbsoluteValue(), str);
  RemoveFirst(str, gDefaultLocale.CurrencySymbol());
  fStatHighestRow->SetField(std::make_unique<BStringField>(str), 1);

  gDefaultLocale.CurrencyToString(low.AbsoluteValue(), str);
  RemoveFirst(str, gDefaultLocale.CurrencySymbol());
  fStatLowestRow->SetField(std::make_unique<BStringField>(str), 1);

  fCatStat->Invalidate();
}

void BudgetWindow::_RefreshCategories() {
  fCategoryList->Clear();
  auto incomeRow = std::make_unique<BRow>();
  fIncomeRow = incomeRow.get();
  fCategoryList->AddRow(std::move(incomeRow));
  auto expensesRow = std::make_unique<BRow>();
  fExpensesRow = expensesRow.get();
  fCategoryList->AddRow(std::move(expensesRow));
  fIncomeRow->SetField(std::make_unique<BStringField>(
                           B_TRANSLATE_CONTEXT("Income", "CommonTerms")),
                       0);
  fExpensesRow->SetField(std::make_unique<BStringField>(
                             B_TRANSLATE_CONTEXT("Expenses", "CommonTerms")),
                         0);

  CppSQLite3Query query = gDatabase.DBQuery(
      "SELECT category,amount,period,isexpense FROM budgetlist ORDER BY "
      "category",
      "BudgetWindow::RefreshCategories");
  float maxwidth = fCategoryList->StringWidth("Category");
  while (!query.eof()) {
    std::string cat = query.getStringField(0);
    if (cat == B_TRANSLATE_CONTEXT("Opening balance", "CommonTerms")) {
      query.nextRow();
      continue;
    }
    Fixed amount;
    amount.SetPremultiplied(query.getInt64Field(1));
    BudgetPeriod period = (BudgetPeriod)query.getIntField(2);

    auto newRow = std::make_unique<BRow>();
    BRow* row = newRow.get();

    if (query.getIntField(3) == 0) {
      fCategoryList->AddRow(std::move(newRow), fIncomeRow);
    } else {
      fCategoryList->AddRow(std::move(newRow), fExpensesRow);
    }

    row->SetField(std::make_unique<BStringField>(cat), 0);

    std::string amountstr;
    gDefaultLocale.CurrencyToString(amount.AbsoluteValue(), amountstr);
    TruncateAtDecimal(amountstr, fDecimalSymbol);
    RemoveFirst(amountstr, gDefaultLocale.CurrencySymbol());

    row->SetField(std::make_unique<BStringField>(amountstr), 1);

    float tempwidth = fCategoryList->StringWidth(cat);
    maxwidth = std::max(tempwidth, maxwidth);

    row->SetField(std::make_unique<BStringField>(BudgetPeriodToString(period)),
                  2);

    query.nextRow();
  }
  fCategoryList->ColumnAt(0)->SetWidth(maxwidth + 30);
  fCategoryList->ExpandOrCollapse(fIncomeRow, true);
  fCategoryList->ExpandOrCollapse(fExpensesRow, true);
}

void BudgetWindow::_RefreshBudgetSummary() {
  Fixed itotal, stotal, mtotal, f;
  Fixed irowtotal, srowtotal, ttotal;
  for (int32 i = 0; i < 12; i++) {
    itotal = stotal = mtotal = 0;

    for (int32 j = 0; j < fIncomeGrid.CountItems(); j++) {
      fIncomeGrid.ValueAt(static_cast<uint32>(i), static_cast<uint32>(j), f);
      itotal += f;
      irowtotal += f;
    }

    for (int32 j = 0; j < fExpensesGrid.CountItems(); j++) {
      fExpensesGrid.ValueAt(static_cast<uint32>(i), static_cast<uint32>(j), f);
      stotal += f.AbsoluteValue();
      srowtotal += f;
    }

    mtotal = itotal - stotal;
    ttotal += mtotal;

    itotal.Round();
    stotal.Round();
    mtotal.Round();

    std::string itemp, stemp, mtemp;
    gDefaultLocale.CurrencyToString(itotal, itemp);
    gDefaultLocale.CurrencyToString(stotal, stemp);
    gDefaultLocale.CurrencyToString(mtotal, mtemp);

    TruncateAtDecimal(itemp, fDecimalSymbol);
    TruncateAtDecimal(stemp, fDecimalSymbol);
    TruncateAtDecimal(mtemp, fDecimalSymbol);

    RemoveFirst(itemp, gDefaultLocale.CurrencySymbol());
    RemoveFirst(stemp, gDefaultLocale.CurrencySymbol());
    RemoveFirst(mtemp, gDefaultLocale.CurrencySymbol());

    BRow* irow = fBudgetSummary->RowAt(0);
    BRow* srow = fBudgetSummary->RowAt(1);
    BRow* mrow = fBudgetSummary->RowAt(2);

    irow->SetField(std::make_unique<BStringField>(itemp), i + 1);
    srow->SetField(std::make_unique<BStringField>(stemp), i + 1);
    mrow->SetField(std::make_unique<BStringField>(mtemp), i + 1);
  }

  std::string ttemp;

  gDefaultLocale.CurrencyToString(irowtotal, ttemp);
  TruncateAtDecimal(ttemp, fDecimalSymbol);
  RemoveFirst(ttemp, gDefaultLocale.CurrencySymbol());
  fBudgetSummary->RowAt(0)->SetField(std::make_unique<BStringField>(ttemp), 13);

  gDefaultLocale.CurrencyToString(srowtotal, ttemp);
  TruncateAtDecimal(ttemp, fDecimalSymbol);
  RemoveFirst(ttemp, gDefaultLocale.CurrencySymbol());
  fBudgetSummary->RowAt(1)->SetField(std::make_unique<BStringField>(ttemp), 13);

  gDefaultLocale.CurrencyToString(ttotal, ttemp);
  TruncateAtDecimal(ttemp, fDecimalSymbol);
  RemoveFirst(ttemp, gDefaultLocale.CurrencySymbol());
  fBudgetSummary->RowAt(2)->SetField(std::make_unique<BStringField>(ttemp), 13);

  fBudgetSummary->ResizeAllColumnsToPreferred();
  fBudgetSummary->Invalidate();
}

void BudgetWindow::_RefreshBudgetGrid() {
  fIncomeGrid.MakeEmpty();
  fExpensesGrid.MakeEmpty();

  CppSQLite3Query query = gDatabase.DBQuery(
      "SELECT category,amount,period FROM budgetlist ORDER BY category",
      "BudgetWindow::RefreshCategories");
  while (!query.eof()) {
    std::string cat = query.getStringField(0);
    Fixed amount;
    amount.SetPremultiplied(query.getInt64Field(1));
    BudgetPeriod period = (BudgetPeriod)query.getIntField(2);

    ReportGrid* grid = (amount.IsPositive()) ? &fIncomeGrid : &fExpensesGrid;

    int32 index = grid->CountItems();
    grid->AddItem();
    grid->SetRowTitle(index, cat.c_str());

    Fixed f(amount.AbsoluteValue());
    switch (period) {
      case BUDGET_QUARTERLY: {
        f /= 3;
        Fixed qamt(amount);
        qamt *= 4;
        grid->SetValue(12, static_cast<uint32>(index), qamt);
        break;
      }
      case BUDGET_ANNUALLY: {
        f /= 12;
        grid->SetValue(12, static_cast<uint32>(index), amount);
        break;
      }
      default: {
        Fixed mamt(f);
        mamt *= 12;
        grid->SetValue(12, static_cast<uint32>(index), mamt);
        break;
      }
    }

    for (int32 i = 0; i < 12; i++) {
      grid->SetValue(static_cast<uint32>(i), static_cast<uint32>(index), f);
    }

    query.nextRow();
  }
}

void BudgetWindow::_GenerateBudget(const bool& zero) {
  // Generate a budget based on the last year's transactions
  ReportGrid income(1, 0), expenses(1, 0);

  gDatabase.DBCommand("DELETE FROM budgetlist",
                      "BudgetWindow::GenerateBudget:empty budget");

  CppSQLite3Query query;
  query = gDatabase.DBQuery("SELECT * FROM categorylist ORDER BY name",
                            "BudgetWindow::GenerateBudget:get categories");

  if (query.eof()) {
    return;
  }

  float maxwidth = fCategoryList->StringWidth(
      B_TRANSLATE_CONTEXT("Category", "CommonTerms"));
  while (!query.eof()) {
    std::string catname = query.getStringField(0);

    if (ICompare(catname, B_TRANSLATE("Transfer")) == 0) {
      query.nextRow();
      continue;
    }

    bool isexpense = !query.getIntField(1);

    if (isexpense) {
      expenses.AddItem();
      expenses.SetRowTitle(expenses.CountItems() - 1, catname.c_str());
    } else {
      income.AddItem();
      income.SetRowTitle(income.CountItems() - 1, catname.c_str());
    }
    float tempwidth = fCategoryList->StringWidth(catname);
    maxwidth = std::max(maxwidth, tempwidth);
    query.nextRow();
  }

  query.finalize();

  // Now that we have the list of categories, query for transactions for each
  // account from each category

  std::string accountName;
  CppSQLite3Buffer bufSQL;
  Fixed cattotal;
  for (int32 i = 0; i < income.CountItems(); i++) {
    cattotal = 0;

    if (!zero) {
      for (int32 j = 0; j < gDatabase.CountAccounts(); j++) {
        Account* acc = gDatabase.AccountAt(j);
        accountName = "account_" + std::to_string(acc->GetID());
        bufSQL.format(
            "SELECT SUM(amount) FROM %s WHERE category = %Q AND date > %lld;",
            accountName.c_str(), income.RowTitle(i),
            static_cast<long long>(DecrementDateByYear(GetCurrentDate())));

        query = gDatabase.DBQuery(bufSQL,
                                  "BudgetWindow::GenerateBudget:get category");
        cattotal.AddPremultiplied(query.getInt64Field(0));
        query.finalize();
      }
      cattotal /= 12;
      cattotal.Round();
    }
    income.SetValue(0, static_cast<uint32>(i), cattotal);
    gDatabase.AddBudgetEntry(
        BudgetEntry(income.RowTitle(i), cattotal, BUDGET_MONTHLY, false));
  }

  for (int32 i = 0; i < expenses.CountItems(); i++) {
    cattotal = 0;

    if (!zero) {
      for (int32 j = 0; j < gDatabase.CountAccounts(); j++) {
        Account* acc = gDatabase.AccountAt(j);
        accountName = "account_" + std::to_string(acc->GetID());
        bufSQL.format("SELECT SUM(amount) FROM %s WHERE category = %Q;",
                      accountName.c_str(), expenses.RowTitle(i));

        query = gDatabase.DBQuery(bufSQL,
                                  "BudgetWindow::GenerateBudget:get category");
        cattotal.AddPremultiplied(query.getInt64Field(0));
        query.finalize();
      }
      cattotal /= 12;
      cattotal.Round();
    }
    expenses.SetValue(0, static_cast<uint32>(i), cattotal);
    gDatabase.AddBudgetEntry(
        BudgetEntry(expenses.RowTitle(i), cattotal, BUDGET_MONTHLY, true));
  }
}

void BudgetWindow::_CalcStats(const char* cat, Fixed& high, Fixed& low,
                              Fixed& avg) {
  if (!cat) {
    return;
  }

  std::string accountName;
  Fixed cattotal;
  CppSQLite3Buffer bufSQL;
  CppSQLite3Query query;

  // find the average amount
  for (int32 j = 0; j < gDatabase.CountAccounts(); j++) {
    Account* acc = gDatabase.AccountAt(j);
    accountName = "account_" + std::to_string(acc->GetID());
    bufSQL.format("SELECT SUM(amount) FROM %s WHERE category = %Q;",
                  accountName.c_str(), cat);

    query = gDatabase.DBQuery(bufSQL, "BudgetWindow::CalcStats:get average");
    cattotal.AddPremultiplied(query.getInt64Field(0));
    query.finalize();
  }
  avg = cattotal;
  avg /= 12;

  // find the highest amount
  cattotal = 0;
  for (int32 j = 0; j < gDatabase.CountAccounts(); j++) {
    Account* acc = gDatabase.AccountAt(j);
    accountName = "account_" + std::to_string(acc->GetID());
    bufSQL.format("SELECT MAX(amount) FROM %s WHERE category = %Q;",
                  accountName.c_str(), cat);

    query = gDatabase.DBQuery(bufSQL, "BudgetWindow::CalcStats:get highest");
    Fixed value;
    value.SetPremultiplied(query.getInt64Field(0));
    cattotal = std::max(cattotal, value);
    query.finalize();
  }
  high = cattotal;

  // find the lowest amount
  cattotal = 0;
  for (int32 j = 0; j < gDatabase.CountAccounts(); j++) {
    Account* acc = gDatabase.AccountAt(j);
    accountName = "account_" + std::to_string(acc->GetID());
    bufSQL.format("SELECT MIN(amount) FROM %s WHERE category = %Q;",
                  accountName.c_str(), cat);

    query = gDatabase.DBQuery(bufSQL, "BudgetWindow::CalcStats:get highest");
    Fixed value;
    value.SetPremultiplied(query.getInt64Field(0));
    cattotal = std::min(cattotal, value);
    query.finalize();
  }
  low = cattotal;
}

void BudgetWindow::_SetPeriod(const BudgetPeriod& period) {
  BRow* row = fCategoryList->CurrentSelection();
  if (!row) {
    return;
  }

  BudgetEntry entry;
  BStringField* strfield = static_cast<BStringField*>(row->GetField(0));
  if (strfield == NULL ||
      !gDatabase.GetBudgetEntry(strfield->String().c_str(), entry)) {
    return;
  }

  // Convert the amount to reflect the change in period
  switch (entry.period) {
    case BUDGET_WEEKLY: {
      entry.amount *= 52;
      break;
    }
    case BUDGET_QUARTERLY: {
      entry.amount *= 4;
      break;
    }
    case BUDGET_ANNUALLY: {
      break;
    }
    default: {
      entry.amount *= 12;
      break;
    }
  }
  entry.period = period;

  switch (entry.period) {
    case BUDGET_WEEKLY: {
      entry.amount /= 52;
      break;
    }
    case BUDGET_QUARTERLY: {
      entry.amount /= 4;
      break;
    }
    case BUDGET_ANNUALLY: {
      break;
    }
    default: {
      entry.amount /= 12;
      break;
    }
  }
  // yeah, yeah, I know about rounding errors. It's not that big of a deal,
  // so deal with it. *famous last words*
  entry.amount.Round();

  gDatabase.AddBudgetEntry(entry);
  _RefreshBudgetGrid();
  _RefreshBudgetSummary();

  std::string str;
  gDefaultLocale.CurrencyToString(entry.amount, str);
  TruncateAtDecimal(str, fDecimalSymbol);
  RemoveFirst(str, gDefaultLocale.CurrencySymbol());

  row->SetField(std::make_unique<BStringField>(str), 1);
  fAmountBox->SetText(str);

  row->SetField(
      std::make_unique<BStringField>(BudgetPeriodToString(entry.period)), 2);
  fCategoryList->UpdateRow(row);
}

void BudgetWindow::_BuildStatsAndEditor() {
  // Add the category statistics
  std::string temp;
  const BFont plainFont = BFont::Plain();
  float statwidth =
      plainFont.StringWidth(B_TRANSLATE("12 month statistics")) + 20;
  float amountwidth = plainFont.StringWidth("000,000.00") + 20;

  fCatStatOwner = std::make_unique<BColumnListView>(
      "categorystats", BViewFlag::WillDraw | BViewFlag::Navigable,
      BBorderStyle::Fancy, false);
  fCatStat = fCatStatOwner.get();

  FontHeight fh;
  fCatStat->GetFontHeight(&fh);
  float rowheight = fh.ascent + fh.descent + fh.leading;
  rowheight = std::max(14.0f, rowheight);
  fCatStat->SetExplicitMinSize(
      gfx::Size{statwidth + amountwidth + 50, rowheight * 5});

  fCatStat->AddColumn(
      std::make_unique<BStringColumn>(B_TRANSLATE("12 month statistics"),
                                      statwidth, 10, 300, TruncationMode::End),
      0);
  fCatStat->AddColumn(std::make_unique<BStringColumn>(
                          B_TRANSLATE_CONTEXT("Amount", "CommonTerms"),
                          amountwidth, 10, 300, TruncationMode::End),
                      1);
  fCatStat->SetSortingEnabled(false);
  fCatStat->SetColumnFlags(BColumnFlag::Resize);
  auto statAverageRow = std::make_unique<BRow>();
  fStatAverageRow = statAverageRow.get();
  auto statHighestRow = std::make_unique<BRow>();
  fStatHighestRow = statHighestRow.get();
  auto statLowestRow = std::make_unique<BRow>();
  fStatLowestRow = statLowestRow.get();
  fCatStat->AddRow(std::move(statAverageRow));
  fCatStat->AddRow(std::move(statHighestRow));
  fCatStat->AddRow(std::move(statLowestRow));

  fStatAverageRow->SetField(
      std::make_unique<BStringField>(B_TRANSLATE("Average")), 0);
  fStatHighestRow->SetField(
      std::make_unique<BStringField>(B_TRANSLATE("Highest")), 0);
  fStatLowestRow->SetField(
      std::make_unique<BStringField>(B_TRANSLATE("Lowest")), 0);

  // Add the category editor
  fCatBoxOwner = std::make_unique<BBox>("catbox");
  fCatBox = fCatBoxOwner.get();
  fCatBox->SetLabel(B_TRANSLATE("Budget category:"));

  auto monthly = std::make_unique<BRadioButton>(
      "monthoption", B_TRANSLATE("Monthly"),
      std::make_unique<BMessage>(M_SET_PERIOD_MONTH));
  fMonthly = monthly.get();
  fMonthlyOwner = std::move(monthly);
  auto weekly = std::make_unique<BRadioButton>(
      "weekoption", B_TRANSLATE("Weekly"),
      std::make_unique<BMessage>(M_SET_PERIOD_WEEK));
  fWeekly = weekly.get();
  fWeeklyOwner = std::move(weekly);
  auto quarterly = std::make_unique<BRadioButton>(
      "quarteroption", B_TRANSLATE("Quarterly"),
      std::make_unique<BMessage>(M_SET_PERIOD_QUARTER));
  fQuarterly = quarterly.get();
  fQuarterlyOwner = std::move(quarterly);
  auto annually = std::make_unique<BRadioButton>(
      "yearoption", B_TRANSLATE("Annually"),
      std::make_unique<BMessage>(M_SET_PERIOD_YEAR));
  fAnnually = annually.get();
  fAnnuallyOwner = std::move(annually);

  fMonthly->SetValue(kControlOn);

  temp = B_TRANSLATE_CONTEXT("Amount", "CommonTerms");
  temp += ":";
  auto amountLabel = std::make_unique<BStringView>("amountlabel", temp);
  fAmountLabel = amountLabel.get();
  fAmountLabelOwner = std::move(amountLabel);

  auto amountBox = std::make_unique<CurrencyBox>(
      "amountbox", nullptr, "$00,000.00",
      std::make_unique<BMessage>(M_AMOUNT_CHANGED));
  fAmountBox = amountBox.get();
  fAmountBoxOwner = std::move(amountBox);
}

void BudgetWindow::_BuildBudgetSummary() {
  auto summaryIncomeRow = std::make_unique<BRow>();
  fSummaryIncomeRow = summaryIncomeRow.get();
  auto summaryExpensesRow = std::make_unique<BRow>();
  fSummaryExpensesRow = summaryExpensesRow.get();
  auto summaryTotalRow = std::make_unique<BRow>();
  fSummaryTotalRow = summaryTotalRow.get();

  fBudgetSummaryOwner = std::make_unique<BColumnListView>(
      "budgetsummary", BViewFlag::WillDraw | BViewFlag::Navigable,
      BBorderStyle::Fancy);
  fBudgetSummary = fBudgetSummaryOwner.get();
  fBudgetSummary->SetSortingEnabled(false);
  fBudgetSummary->AddColumn(std::make_unique<BStringColumn>(
                                B_TRANSLATE("Summary"),
                                fBudgetSummary->StringWidth(B_TRANSLATE_CONTEXT(
                                    "Expenses", "CommonTerms")) +
                                    20,
                                10, 300, TruncationMode::End),
                            0);
  fBudgetSummary->AddRow(std::move(summaryIncomeRow));
  fBudgetSummary->AddRow(std::move(summaryExpensesRow));
  fBudgetSummary->AddRow(std::move(summaryTotalRow));
  fBudgetSummary->SetColumnFlags(BColumnFlag::Resize);

  fSummaryIncomeRow->SetField(std::make_unique<BStringField>(
                                  B_TRANSLATE_CONTEXT("Income", "CommonTerms")),
                              0);
  fSummaryExpensesRow->SetField(
      std::make_unique<BStringField>(
          B_TRANSLATE_CONTEXT("Expenses", "CommonTerms")),
      0);
  fSummaryTotalRow->SetField(
      std::make_unique<BStringField>(B_TRANSLATE("Total")), 0);

  // Add all the calendar stuff
  time_t rawtime;
  time(&rawtime);
  struct tm timestruct = *localtime(&rawtime);

  for (int i = 0; i < 12; i++) {
    char month[32];
    timestruct.tm_mon = i;
    strftime(month, 32, "%b", &timestruct);
    fBudgetSummary->AddColumn(
        std::make_unique<BStringColumn>(
            month, fBudgetSummary->StringWidth(month) + 25, 10, 300,
            TruncationMode::End, BHorizontalAlignment::Right),
        i + 1);
    fSummaryIncomeRow->SetField(std::make_unique<BStringField>(""), i + 1);
    fSummaryExpensesRow->SetField(std::make_unique<BStringField>(""), i + 1);
    fSummaryTotalRow->SetField(std::make_unique<BStringField>(""), i + 1);
  }
  fBudgetSummary->AddColumn(
      std::make_unique<BStringColumn>(
          B_TRANSLATE("Total"),
          fBudgetSummary->StringWidth(B_TRANSLATE("Total")) + 20, 10, 300,
          TruncationMode::End, BHorizontalAlignment::Right),
      13);
  fSummaryIncomeRow->SetField(std::make_unique<BStringField>(""), 13);
  fSummaryExpensesRow->SetField(std::make_unique<BStringField>(""), 13);
  fSummaryTotalRow->SetField(std::make_unique<BStringField>(""), 13);

  fBudgetSummary->UpdateRow(fSummaryIncomeRow);
  fBudgetSummary->UpdateRow(fSummaryExpensesRow);
  fBudgetSummary->UpdateRow(fSummaryTotalRow);
}

void BudgetWindow::_BuildCategoryList() {
  fCategoryListOwner = std::make_unique<BColumnListView>(
      "categorylist", BViewFlag::WillDraw | BViewFlag::Navigable,
      BBorderStyle::Fancy, true);
  fCategoryList = fCategoryListOwner.get();
  fCategoryList->SetSortingEnabled(false);
  fCategoryList->SetSelectionMessage(
      std::make_unique<BMessage>(M_SELECT_CATEGORY));
  fCategoryList->AddColumn(std::make_unique<BStringColumn>(
                               B_TRANSLATE_CONTEXT("Category", "CommonTerms"),
                               fCategoryList->StringWidth(B_TRANSLATE_CONTEXT(
                                   "Category", "CommonTerms")) +
                                   20,
                               40, 300, TruncationMode::End),
                           0);
  fCategoryList->AddColumn(
      std::make_unique<BStringColumn>(
          B_TRANSLATE_CONTEXT("Amount", "CommonTerms"),
          fCategoryList->StringWidth(
              B_TRANSLATE_CONTEXT("Amount", "CommonTerms")) +
              20,
          40, 300, TruncationMode::End, BHorizontalAlignment::Right),
      1);
  fCategoryList->AddColumn(
      std::make_unique<BStringColumn>(
          B_TRANSLATE("Frequency"),
          fCategoryList->StringWidth(B_TRANSLATE("Frequency")) + 20, 40, 300,
          TruncationMode::End, BHorizontalAlignment::Right),
      2);
  fCategoryList->SetColumnFlags(BColumnFlag::Resize);

  auto incomeRow = std::make_unique<BRow>();
  fIncomeRow = incomeRow.get();
  fCategoryList->AddRow(std::move(incomeRow));
  auto expensesRow = std::make_unique<BRow>();
  fExpensesRow = expensesRow.get();
  fCategoryList->AddRow(std::move(expensesRow));
  fIncomeRow->SetField(std::make_unique<BStringField>(
                           B_TRANSLATE_CONTEXT("Income", "CommonTerms")),
                       0);
  fExpensesRow->SetField(std::make_unique<BStringField>(
                             B_TRANSLATE_CONTEXT("Expenses", "CommonTerms")),
                         0);
}
