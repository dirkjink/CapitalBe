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

#include <capitalbe/account.hpp>
#include <capitalbe/budget.hpp>
#include <capitalbe/cpp_sqlite3.hpp>
#include <capitalbe/currency_box.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/help.hpp>
#include <capitalbe/icon_menu_item.hpp>
#include <capitalbe/msg_defs.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/time_support.hpp>

#include <libngui/Catalog.hpp>
#include <libngui/ColumnListView.hpp>
#include <libngui/ColumnTypes.hpp>
#include <libngui/Control.hpp>
#include <libngui/Font.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/LayoutUtils.hpp>
#include <libngui/MenuBar.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/NumberFormat.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextSystem.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Rect.hpp>
#include <libngui/gfx/Size.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <utility>

using namespace ngui;

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "BudgetWindow"

namespace capitalbe_app {

constexpr std::uint32_t m_categories_changed = ngui::FourCharCode("mccc");
constexpr std::uint32_t m_budget_categories = m_categories_changed + 1;
constexpr std::uint32_t m_budget_recalculate = m_budget_categories + 1;
constexpr std::uint32_t m_budget_zero = m_budget_recalculate + 1;
constexpr std::uint32_t m_set_period_month = m_budget_zero + 1;
constexpr std::uint32_t m_set_period_week = m_set_period_month + 1;
constexpr std::uint32_t m_set_period_quarter = m_set_period_week + 1;
constexpr std::uint32_t m_set_period_year = m_set_period_quarter + 1;
constexpr std::uint32_t m_amount_changed = m_set_period_year + 1;
constexpr std::uint32_t m_select_category = m_amount_changed + 1;

namespace {

// NewGUI port: BString::Truncate(FindFirst(decimal)); a string without the
// decimal separator stays whole (Haiku's Truncate(B_ERROR) emptied it).
void truncate_at_decimal(std::string& string, const std::string& decimal) {
  if (decimal.empty()) {
    return;
  }
  if (const size_t pos = string.find(decimal); pos != std::string::npos) {
    string.resize(pos);
  }
}

}  // namespace

BudgetWindow::BudgetWindow(const gfx::Rect& frame)
    : BWindow(gfx::Rect{}, B_TRANSLATE("Budget"), BWindowLook::Document,
              BWindowFeel::Normal, BWindowFlag::AutoUpdateSizeLimits),
      bar_(bar_owner_.get()),
      income_grid_(13, 0),
      expenses_grid_(13, 0) {
  const BNumberFormat number_formatter;
  decimal_symbol_ = number_formatter.DecimalSeparator();
  bar_owner_ = std::make_unique<BMenuBar>("menubar");

  bar_->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Recalculate all"),
      std::make_unique<BMessage>(m_budget_recalculate)));
  bar_->AddItem(
      std::make_unique<BMenuItem>(B_TRANSLATE("Set all to zero"),
                                  std::make_unique<BMessage>(m_budget_zero)));

  // Help icon menu
  auto help_bar = std::make_unique<BMenuBar>("helpbar");
  {
    auto help_icon = get_help_icon();
    help_bar->AddItem(
        std::make_unique<IconMenuItem>("", std::make_unique<BMessage>(m_help),
                                       help_icon.get(), mini_icon_size));
  }

  build_budget_summary();
  build_stats_and_editor();
  build_category_list();

  BLayoutBuilder::Group<>(cat_box_, BOrientation::Vertical, 0.0F)
      .SetInsets(kUseDefaultSpacing, kUseBigSpacing, kUseDefaultSpacing,
                 kUseSmallSpacing)
      .Add(std::move(amount_label_owner_))
      .Add(std::move(amount_box_owner_))
      .AddGrid(kUseDefaultSpacing, 1.0F)
      .Add(std::move(monthly_owner_), 0, 0)
      .Add(std::move(weekly_owner_), 1, 0)
      .Add(std::move(quarterly_owner_), 0, 1)
      .Add(std::move(annually_owner_), 1, 1)
      .End();
  // BLayoutBuilder::Add() took the box over; the analyzer does not see it.
  // NOLINTNEXTLINE(clang-analyzer-cplusplus.NewDelete)
  amount_box_->SetText("");
  // NewGUI port: the box sends M_NEXT_FIELD … to itself (its
  // AttachedToWindow()), which passes them on to its parents and this window

  if (database().count_budget_entries() == 0) {
    generate_budget(false);
  }

  refresh_budget_grid();
  refresh_categories();
  refresh_budget_summary();
  category_list_->MakeFocus(true);

  BLayoutBuilder::Group<>(this, BOrientation::Vertical, 0.0F)
      .SetInsets(0)
      .AddGroup(BOrientation::Horizontal, 0.0F)
      .Add(std::move(bar_owner_), 1.0F)
      .Add(std::move(help_bar), 0.0F)
      .End()
      .AddGroup(BOrientation::Vertical)
      .SetInsets(kUseDefaultSpacing, kUseSmallSpacing, kUseDefaultSpacing,
                 kUseDefaultSpacing)
      .AddGroup(BOrientation::Horizontal, 0, 1.0F)
      .Add(std::move(category_list_owner_))
      .AddGroup(BOrientation::Vertical, -2)
      .Add(std::move(cat_box_owner_))
      .Add(std::move(cat_stat_owner_))
      .End()
      .End()
      .Add(std::move(budget_summary_owner_), 0.0F)
      .End();

  FontHeight fh{};
  BFont::Plain().GetHeight(&fh);
  float rowheight = fh.ascent + fh.descent + fh.leading;
  rowheight = std::max(14.0F, rowheight);
  budget_summary_->SetExplicitMinSize(
      gfx::Size{.w = kSizeUnset, .h = rowheight * 6});

  ResizeToPreferred();
  ResizeBy(0, rowheight * 3);

  CenterIn(frame);
}

void BudgetWindow::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case m_help: {
      open_documentation("budget.html", nullptr);
      break;
    }
    case m_select_category: {
      handle_category_selection();
      amount_box_->MakeFocus(true);
      break;
    }
    case m_amount_changed: {
      std::string str(amount_box_->Text());
      if (count_chars(str) < 1) {
        str = "0";
      }

      Fixed f;
      if (default_locale().string_to_currency(str.c_str(), f) != Status::ok) {
        break;
      }
      f.round();
      default_locale().currency_to_string(f, str);
      truncate_at_decimal(str, decimal_symbol_);
      remove_first(str, default_locale().currency_symbol());

      BRow* row = category_list_->CurrentSelection();
      if (row == nullptr) {
        break;
      }

      row->SetField(std::make_unique<BStringField>(str), 1);
      category_list_->UpdateRow(row);

      BudgetEntry entry;
      database().get_budget_entry(
          dynamic_cast<BStringField*>(row->GetField(0))->String().c_str(),
          entry);
      entry.amount = f;
      if (entry.isexpense) {
        entry.amount.invert();
      }
      database().add_budget_entry(entry);

      refresh_budget_grid();
      refresh_budget_summary();

      budget_summary_->SetFocusRow(entry.isexpense ? 1 : 0);
      budget_summary_->SetFocusRow(2);
      break;
    }
    case m_budget_recalculate: {
      generate_budget(false);
      refresh_budget_grid();
      refresh_budget_summary();
      refresh_categories();
      break;
    }
    case m_budget_zero: {
      generate_budget(true);
      refresh_budget_grid();
      refresh_budget_summary();
      refresh_categories();
      break;
    }
    case m_set_period_month: {
      set_period(BudgetPeriod::monthly);
      break;
    }
    case m_set_period_week: {
      set_period(BudgetPeriod::weekly);
      break;
    }
    case m_set_period_quarter: {
      set_period(BudgetPeriod::quarterly);
      break;
    }
    case m_set_period_year: {
      set_period(BudgetPeriod::annually);
      break;
    }
    case m_next_field: {
      if (amount_box_->TextView()->IsFocus()) {
        monthly_->MakeFocus(true);
      }
      break;
    }
    case m_previous_field: {
      if (amount_box_->TextView()->IsFocus()) {
        category_list_->MakeFocus(true);
      }
      break;
    }
    default:
      BWindow::MessageReceived(msg);
  }
}

void BudgetWindow::handle_category_selection() {
  BRow* row = category_list_->CurrentSelection();
  if (row == nullptr) {
    amount_box_->SetText("");
    monthly_->SetValue(kControlOn);
    stat_average_row_->SetField(std::make_unique<BStringField>(""), 1);
    stat_highest_row_->SetField(std::make_unique<BStringField>(""), 1);
    stat_lowest_row_->SetField(std::make_unique<BStringField>(""), 1);
    return;
  }

  BudgetEntry entry;
  auto* strfield = dynamic_cast<BStringField*>(row->GetField(0));
  if (strfield == nullptr ||
      !database().get_budget_entry(strfield->String().c_str(), entry)) {
    return;
  }

  std::string label(B_TRANSLATE("Budget category: %category%"));
  if (const size_t pos = label.find("%category%"); pos != std::string::npos) {
    label.replace(pos, strlen("%category%"), strfield->String());
  }
  cat_box_->SetLabel(label);

  switch (entry.period) {
    case BudgetPeriod::weekly: {
      weekly_->SetValue(kControlOn);
      break;
    }
    case BudgetPeriod::quarterly: {
      quarterly_->SetValue(kControlOn);
      break;
    }
    case BudgetPeriod::annually: {
      annually_->SetValue(kControlOn);
      break;
    }
    default: {
      monthly_->SetValue(kControlOn);
      break;
    }
  }

  std::string str;
  default_locale().currency_to_string(entry.amount.absolute_value(), str);
  truncate_at_decimal(str, decimal_symbol_);
  remove_first(str, default_locale().currency_symbol());
  amount_box_->SetText(str);

  Fixed high;
  Fixed low;
  Fixed avg;
  calc_stats(entry.name.c_str(), high, low, avg);

  default_locale().currency_to_string(avg.absolute_value(), str);
  remove_first(str, default_locale().currency_symbol());
  stat_average_row_->SetField(std::make_unique<BStringField>(str), 1);

  default_locale().currency_to_string(high.absolute_value(), str);
  remove_first(str, default_locale().currency_symbol());
  stat_highest_row_->SetField(std::make_unique<BStringField>(str), 1);

  default_locale().currency_to_string(low.absolute_value(), str);
  remove_first(str, default_locale().currency_symbol());
  stat_lowest_row_->SetField(std::make_unique<BStringField>(str), 1);

  cat_stat_->Invalidate();
}

void BudgetWindow::refresh_categories() {
  category_list_->Clear();
  auto income_row = std::make_unique<BRow>();
  income_row_ = income_row.get();
  category_list_->AddRow(std::move(income_row));
  auto expenses_row = std::make_unique<BRow>();
  expenses_row_ = expenses_row.get();
  category_list_->AddRow(std::move(expenses_row));
  income_row_->SetField(std::make_unique<BStringField>(
                            B_TRANSLATE_CONTEXT("Income", "CommonTerms")),
                        0);
  expenses_row_->SetField(std::make_unique<BStringField>(
                              B_TRANSLATE_CONTEXT("Expenses", "CommonTerms")),
                          0);

  CppSQLite3Query query = database().db_query(
      "SELECT category,amount,period,isexpense FROM budgetlist ORDER BY "
      "category",
      "BudgetWindow::RefreshCategories");
  float maxwidth = category_list_->StringWidth("Category");
  while (!query.eof()) {
    const std::string cat = query.get_string_field(0);
    if (cat == B_TRANSLATE_CONTEXT("Opening balance", "CommonTerms")) {
      query.next_row();
      continue;
    }
    Fixed amount;
    amount.set_premultiplied(query.get_int64_field(1));
    const auto period = static_cast<BudgetPeriod>(query.get_int_field(2));

    auto new_row = std::make_unique<BRow>();
    BRow* row = new_row.get();

    if (query.get_int_field(3) == 0) {
      category_list_->AddRow(std::move(new_row), income_row_);
    } else {
      category_list_->AddRow(std::move(new_row), expenses_row_);
    }

    row->SetField(std::make_unique<BStringField>(cat), 0);

    std::string amountstr;
    default_locale().currency_to_string(amount.absolute_value(), amountstr);
    truncate_at_decimal(amountstr, decimal_symbol_);
    remove_first(amountstr, default_locale().currency_symbol());

    row->SetField(std::make_unique<BStringField>(amountstr), 1);

    const float tempwidth = category_list_->StringWidth(cat);
    maxwidth = std::max(tempwidth, maxwidth);

    row->SetField(
        std::make_unique<BStringField>(budget_period_to_string(period)), 2);

    query.next_row();
  }
  category_list_->ColumnAt(0)->SetWidth(maxwidth + 30);
  category_list_->ExpandOrCollapse(income_row_, true);
  category_list_->ExpandOrCollapse(expenses_row_, true);
}

void BudgetWindow::refresh_budget_summary() {
  Fixed itotal;
  Fixed stotal;
  Fixed mtotal;
  Fixed f;
  Fixed irowtotal;
  Fixed srowtotal;
  Fixed ttotal;
  for (int32 i = 0; i < 12; i++) {
    itotal = stotal = mtotal = 0;

    for (int32 j = 0; j < income_grid_.count_items(); j++) {
      income_grid_.value_at(static_cast<uint32>(i), static_cast<uint32>(j), f);
      itotal += f;
      irowtotal += f;
    }

    for (int32 j = 0; j < expenses_grid_.count_items(); j++) {
      expenses_grid_.value_at(static_cast<uint32>(i), static_cast<uint32>(j),
                              f);
      stotal += f.absolute_value();
      srowtotal += f;
    }

    mtotal = itotal - stotal;
    ttotal += mtotal;

    itotal.round();
    stotal.round();
    mtotal.round();

    std::string itemp;
    std::string stemp;
    std::string mtemp;
    default_locale().currency_to_string(itotal, itemp);
    default_locale().currency_to_string(stotal, stemp);
    default_locale().currency_to_string(mtotal, mtemp);

    truncate_at_decimal(itemp, decimal_symbol_);
    truncate_at_decimal(stemp, decimal_symbol_);
    truncate_at_decimal(mtemp, decimal_symbol_);

    remove_first(itemp, default_locale().currency_symbol());
    remove_first(stemp, default_locale().currency_symbol());
    remove_first(mtemp, default_locale().currency_symbol());

    BRow* irow = budget_summary_->RowAt(0);
    BRow* srow = budget_summary_->RowAt(1);
    BRow* mrow = budget_summary_->RowAt(2);

    irow->SetField(std::make_unique<BStringField>(itemp), i + 1);
    srow->SetField(std::make_unique<BStringField>(stemp), i + 1);
    mrow->SetField(std::make_unique<BStringField>(mtemp), i + 1);
  }

  std::string ttemp;

  default_locale().currency_to_string(irowtotal, ttemp);
  truncate_at_decimal(ttemp, decimal_symbol_);
  remove_first(ttemp, default_locale().currency_symbol());
  budget_summary_->RowAt(0)->SetField(std::make_unique<BStringField>(ttemp),
                                      13);

  default_locale().currency_to_string(srowtotal, ttemp);
  truncate_at_decimal(ttemp, decimal_symbol_);
  remove_first(ttemp, default_locale().currency_symbol());
  budget_summary_->RowAt(1)->SetField(std::make_unique<BStringField>(ttemp),
                                      13);

  default_locale().currency_to_string(ttotal, ttemp);
  truncate_at_decimal(ttemp, decimal_symbol_);
  remove_first(ttemp, default_locale().currency_symbol());
  budget_summary_->RowAt(2)->SetField(std::make_unique<BStringField>(ttemp),
                                      13);

  budget_summary_->ResizeAllColumnsToPreferred();
  budget_summary_->Invalidate();
}

void BudgetWindow::refresh_budget_grid() {
  income_grid_.make_empty();
  expenses_grid_.make_empty();

  CppSQLite3Query query = database().db_query(
      "SELECT category,amount,period FROM budgetlist ORDER BY category",
      "BudgetWindow::RefreshCategories");
  while (!query.eof()) {
    const std::string cat = query.get_string_field(0);
    Fixed amount;
    amount.set_premultiplied(query.get_int64_field(1));
    const auto period = static_cast<BudgetPeriod>(query.get_int_field(2));

    ReportGrid* grid = (amount.is_positive()) ? &income_grid_ : &expenses_grid_;

    const int32 index = grid->count_items();
    grid->add_item();
    grid->set_row_title(index, cat.c_str());

    Fixed f(amount.absolute_value());
    switch (period) {
      case BudgetPeriod::quarterly: {
        f /= 3;
        Fixed qamt(amount);
        qamt *= 4;
        grid->set_value(12, static_cast<uint32>(index), qamt);
        break;
      }
      case BudgetPeriod::annually: {
        f /= 12;
        grid->set_value(12, static_cast<uint32>(index), amount);
        break;
      }
      default: {
        Fixed mamt(f);
        mamt *= 12;
        grid->set_value(12, static_cast<uint32>(index), mamt);
        break;
      }
    }

    for (int32 i = 0; i < 12; i++) {
      grid->set_value(static_cast<uint32>(i), static_cast<uint32>(index), f);
    }

    query.next_row();
  }
}

void BudgetWindow::generate_budget(const bool& zero) {
  // Generate a budget based on the last year's transactions
  ReportGrid income(1, 0);
  ReportGrid expenses(1, 0);

  database().db_command("DELETE FROM budgetlist",
                        "BudgetWindow::GenerateBudget:empty budget");

  CppSQLite3Query query;
  query = database().db_query("SELECT * FROM categorylist ORDER BY name",
                              "BudgetWindow::GenerateBudget:get categories");

  if (query.eof()) {
    return;
  }

  float maxwidth = category_list_->StringWidth(
      B_TRANSLATE_CONTEXT("Category", "CommonTerms"));
  while (!query.eof()) {
    const std::string catname = query.get_string_field(0);

    if (i_compare(catname, B_TRANSLATE("Transfer")) == 0) {
      query.next_row();
      continue;
    }

    const bool isexpense = query.get_int_field(1) == 0;

    if (isexpense) {
      expenses.add_item();
      expenses.set_row_title(expenses.count_items() - 1, catname.c_str());
    } else {
      income.add_item();
      income.set_row_title(income.count_items() - 1, catname.c_str());
    }
    const float tempwidth = category_list_->StringWidth(catname);
    maxwidth = std::max(maxwidth, tempwidth);
    query.next_row();
  }

  query.finalize();

  // Now that we have the list of categories, query for transactions for each
  // account from each category

  std::string account_name;
  CppSQLite3Buffer buf_sql;
  Fixed cattotal;
  for (int32 i = 0; i < income.count_items(); i++) {
    cattotal = 0;

    if (!zero) {
      for (int32 j = 0; j < database().count_accounts(); j++) {
        Account* acc = database().account_at(j);
        account_name = "account_" + std::to_string(acc->get_id());
        buf_sql.format(
            "SELECT SUM(amount) FROM %s WHERE category = %Q AND date > %lld;",
            account_name.c_str(), income.row_title(i),
            static_cast<long long>(decrement_date_by_year(get_current_date())));

        query = database().db_query(
            buf_sql, "BudgetWindow::GenerateBudget:get category");
        cattotal.add_premultiplied(query.get_int64_field(0));
        query.finalize();
      }
      cattotal /= 12;
      cattotal.round();
    }
    income.set_value(0, static_cast<uint32>(i), cattotal);
    database().add_budget_entry(BudgetEntry(income.row_title(i), cattotal,
                                            BudgetPeriod::monthly, false));
  }

  for (int32 i = 0; i < expenses.count_items(); i++) {
    cattotal = 0;

    if (!zero) {
      for (int32 j = 0; j < database().count_accounts(); j++) {
        Account* acc = database().account_at(j);
        account_name = "account_" + std::to_string(acc->get_id());
        buf_sql.format("SELECT SUM(amount) FROM %s WHERE category = %Q;",
                       account_name.c_str(), expenses.row_title(i));

        query = database().db_query(
            buf_sql, "BudgetWindow::GenerateBudget:get category");
        cattotal.add_premultiplied(query.get_int64_field(0));
        query.finalize();
      }
      cattotal /= 12;
      cattotal.round();
    }
    expenses.set_value(0, static_cast<uint32>(i), cattotal);
    database().add_budget_entry(BudgetEntry(expenses.row_title(i), cattotal,
                                            BudgetPeriod::monthly, true));
  }
}

void BudgetWindow::calc_stats(const char* cat, Fixed& high, Fixed& low,
                              Fixed& avg) {
  if (cat == nullptr) {
    return;
  }

  std::string account_name;
  Fixed cattotal;
  CppSQLite3Buffer buf_sql;
  CppSQLite3Query query;

  // find the average amount
  for (int32 j = 0; j < database().count_accounts(); j++) {
    Account* acc = database().account_at(j);
    account_name = "account_" + std::to_string(acc->get_id());
    buf_sql.format("SELECT SUM(amount) FROM %s WHERE category = %Q;",
                   account_name.c_str(), cat);

    query = database().db_query(buf_sql, "BudgetWindow::CalcStats:get average");
    cattotal.add_premultiplied(query.get_int64_field(0));
    query.finalize();
  }
  avg = cattotal;
  avg /= 12;

  // find the highest amount
  cattotal = 0;
  for (int32 j = 0; j < database().count_accounts(); j++) {
    Account* acc = database().account_at(j);
    account_name = "account_" + std::to_string(acc->get_id());
    buf_sql.format("SELECT MAX(amount) FROM %s WHERE category = %Q;",
                   account_name.c_str(), cat);

    query = database().db_query(buf_sql, "BudgetWindow::CalcStats:get highest");
    Fixed value;
    value.set_premultiplied(query.get_int64_field(0));
    cattotal = std::max(cattotal, value);
    query.finalize();
  }
  high = cattotal;

  // find the lowest amount
  cattotal = 0;
  for (int32 j = 0; j < database().count_accounts(); j++) {
    Account* acc = database().account_at(j);
    account_name = "account_" + std::to_string(acc->get_id());
    buf_sql.format("SELECT MIN(amount) FROM %s WHERE category = %Q;",
                   account_name.c_str(), cat);

    query = database().db_query(buf_sql, "BudgetWindow::CalcStats:get highest");
    Fixed value;
    value.set_premultiplied(query.get_int64_field(0));
    cattotal = std::min(cattotal, value);
    query.finalize();
  }
  low = cattotal;
}

void BudgetWindow::set_period(const BudgetPeriod& period) {
  BRow* row = category_list_->CurrentSelection();
  if (row == nullptr) {
    return;
  }

  BudgetEntry entry;
  auto* strfield = dynamic_cast<BStringField*>(row->GetField(0));
  if (strfield == nullptr ||
      !database().get_budget_entry(strfield->String().c_str(), entry)) {
    return;
  }

  // Convert the amount to reflect the change in period
  switch (entry.period) {
    case BudgetPeriod::weekly: {
      entry.amount *= 52;
      break;
    }
    case BudgetPeriod::quarterly: {
      entry.amount *= 4;
      break;
    }
    case BudgetPeriod::annually: {
      break;
    }
    default: {
      entry.amount *= 12;
      break;
    }
  }
  entry.period = period;

  switch (entry.period) {
    case BudgetPeriod::weekly: {
      entry.amount /= 52;
      break;
    }
    case BudgetPeriod::quarterly: {
      entry.amount /= 4;
      break;
    }
    case BudgetPeriod::annually: {
      break;
    }
    default: {
      entry.amount /= 12;
      break;
    }
  }
  // yeah, yeah, I know about rounding errors. It's not that big of a deal,
  // so deal with it. *famous last words*
  entry.amount.round();

  database().add_budget_entry(entry);
  refresh_budget_grid();
  refresh_budget_summary();

  std::string str;
  default_locale().currency_to_string(entry.amount, str);
  truncate_at_decimal(str, decimal_symbol_);
  remove_first(str, default_locale().currency_symbol());

  row->SetField(std::make_unique<BStringField>(str), 1);
  amount_box_->SetText(str);

  row->SetField(
      std::make_unique<BStringField>(budget_period_to_string(entry.period)), 2);
  category_list_->UpdateRow(row);
}

void BudgetWindow::build_stats_and_editor() {
  // Add the category statistics
  std::string temp;
  const BFont plain_font = BFont::Plain();
  const float statwidth =
      plain_font.StringWidth(B_TRANSLATE("12 month statistics")) + 20;
  const float amountwidth = plain_font.StringWidth("000,000.00") + 20;

  cat_stat_owner_ = std::make_unique<BColumnListView>(
      "categorystats", BViewFlag::WillDraw | BViewFlag::Navigable,
      BBorderStyle::Fancy, false);
  cat_stat_ = cat_stat_owner_.get();

  FontHeight fh{};
  cat_stat_->GetFontHeight(&fh);
  float rowheight = fh.ascent + fh.descent + fh.leading;
  rowheight = std::max(14.0F, rowheight);
  cat_stat_->SetExplicitMinSize(
      gfx::Size{.w = statwidth + amountwidth + 50, .h = rowheight * 5});

  cat_stat_->AddColumn(
      std::make_unique<BStringColumn>(B_TRANSLATE("12 month statistics"),
                                      statwidth, 10, 300, TruncationMode::End),
      0);
  cat_stat_->AddColumn(std::make_unique<BStringColumn>(
                           B_TRANSLATE_CONTEXT("Amount", "CommonTerms"),
                           amountwidth, 10, 300, TruncationMode::End),
                       1);
  cat_stat_->SetSortingEnabled(false);
  cat_stat_->SetColumnFlags(BColumnFlag::Resize);
  auto stat_average_row = std::make_unique<BRow>();
  stat_average_row_ = stat_average_row.get();
  auto stat_highest_row = std::make_unique<BRow>();
  stat_highest_row_ = stat_highest_row.get();
  auto stat_lowest_row = std::make_unique<BRow>();
  stat_lowest_row_ = stat_lowest_row.get();
  cat_stat_->AddRow(std::move(stat_average_row));
  cat_stat_->AddRow(std::move(stat_highest_row));
  cat_stat_->AddRow(std::move(stat_lowest_row));

  stat_average_row_->SetField(
      std::make_unique<BStringField>(B_TRANSLATE("Average")), 0);
  stat_highest_row_->SetField(
      std::make_unique<BStringField>(B_TRANSLATE("Highest")), 0);
  stat_lowest_row_->SetField(
      std::make_unique<BStringField>(B_TRANSLATE("Lowest")), 0);

  // Add the category editor
  cat_box_owner_ = std::make_unique<BBox>("catbox");
  cat_box_ = cat_box_owner_.get();
  cat_box_->SetLabel(B_TRANSLATE("Budget category:"));

  auto monthly = std::make_unique<BRadioButton>(
      "monthoption", B_TRANSLATE("Monthly"),
      std::make_unique<BMessage>(m_set_period_month));
  monthly_ = monthly.get();
  monthly_owner_ = std::move(monthly);
  auto weekly = std::make_unique<BRadioButton>(
      "weekoption", B_TRANSLATE("Weekly"),
      std::make_unique<BMessage>(m_set_period_week));
  weekly_ = weekly.get();
  weekly_owner_ = std::move(weekly);
  auto quarterly = std::make_unique<BRadioButton>(
      "quarteroption", B_TRANSLATE("Quarterly"),
      std::make_unique<BMessage>(m_set_period_quarter));
  quarterly_ = quarterly.get();
  quarterly_owner_ = std::move(quarterly);
  auto annually = std::make_unique<BRadioButton>(
      "yearoption", B_TRANSLATE("Annually"),
      std::make_unique<BMessage>(m_set_period_year));
  annually_ = annually.get();
  annually_owner_ = std::move(annually);

  monthly_->SetValue(kControlOn);

  temp = B_TRANSLATE_CONTEXT("Amount", "CommonTerms");
  temp += ":";
  auto amount_label = std::make_unique<BStringView>("amountlabel", temp);
  amount_label_ = amount_label.get();
  amount_label_owner_ = std::move(amount_label);

  auto amount_box = std::make_unique<CurrencyBox>(
      "amountbox", nullptr, "$00,000.00",
      std::make_unique<BMessage>(m_amount_changed));
  amount_box_ = amount_box.get();
  amount_box_owner_ = std::move(amount_box);
}

void BudgetWindow::build_budget_summary() {
  auto summary_income_row = std::make_unique<BRow>();
  summary_income_row_ = summary_income_row.get();
  auto summary_expenses_row = std::make_unique<BRow>();
  summary_expenses_row_ = summary_expenses_row.get();
  auto summary_total_row = std::make_unique<BRow>();
  summary_total_row_ = summary_total_row.get();

  budget_summary_owner_ = std::make_unique<BColumnListView>(
      "budgetsummary", BViewFlag::WillDraw | BViewFlag::Navigable,
      BBorderStyle::Fancy);
  budget_summary_ = budget_summary_owner_.get();
  budget_summary_->SetSortingEnabled(false);
  budget_summary_->AddColumn(
      std::make_unique<BStringColumn>(
          B_TRANSLATE("Summary"),
          budget_summary_->StringWidth(
              B_TRANSLATE_CONTEXT("Expenses", "CommonTerms")) +
              20,
          10, 300, TruncationMode::End),
      0);
  budget_summary_->AddRow(std::move(summary_income_row));
  budget_summary_->AddRow(std::move(summary_expenses_row));
  budget_summary_->AddRow(std::move(summary_total_row));
  budget_summary_->SetColumnFlags(BColumnFlag::Resize);

  summary_income_row_->SetField(
      std::make_unique<BStringField>(
          B_TRANSLATE_CONTEXT("Income", "CommonTerms")),
      0);
  summary_expenses_row_->SetField(
      std::make_unique<BStringField>(
          B_TRANSLATE_CONTEXT("Expenses", "CommonTerms")),
      0);
  summary_total_row_->SetField(
      std::make_unique<BStringField>(B_TRANSLATE("Total")), 0);

  // Add all the calendar stuff
  for (int i = 0; i < 12; i++) {
    const std::string month = get_short_month_name(static_cast<uint8>(i));
    budget_summary_->AddColumn(
        std::make_unique<BStringColumn>(
            month, budget_summary_->StringWidth(month) + 25, 10, 300,
            TruncationMode::End, BHorizontalAlignment::Right),
        i + 1);
    summary_income_row_->SetField(std::make_unique<BStringField>(""), i + 1);
    summary_expenses_row_->SetField(std::make_unique<BStringField>(""), i + 1);
    summary_total_row_->SetField(std::make_unique<BStringField>(""), i + 1);
  }
  budget_summary_->AddColumn(
      std::make_unique<BStringColumn>(
          B_TRANSLATE("Total"),
          budget_summary_->StringWidth(B_TRANSLATE("Total")) + 20, 10, 300,
          TruncationMode::End, BHorizontalAlignment::Right),
      13);
  summary_income_row_->SetField(std::make_unique<BStringField>(""), 13);
  summary_expenses_row_->SetField(std::make_unique<BStringField>(""), 13);
  summary_total_row_->SetField(std::make_unique<BStringField>(""), 13);

  budget_summary_->UpdateRow(summary_income_row_);
  budget_summary_->UpdateRow(summary_expenses_row_);
  budget_summary_->UpdateRow(summary_total_row_);
}

void BudgetWindow::build_category_list() {
  category_list_owner_ = std::make_unique<BColumnListView>(
      "categorylist", BViewFlag::WillDraw | BViewFlag::Navigable,
      BBorderStyle::Fancy, true);
  category_list_ = category_list_owner_.get();
  category_list_->SetSortingEnabled(false);
  category_list_->SetSelectionMessage(
      std::make_unique<BMessage>(m_select_category));
  category_list_->AddColumn(std::make_unique<BStringColumn>(
                                B_TRANSLATE_CONTEXT("Category", "CommonTerms"),
                                category_list_->StringWidth(B_TRANSLATE_CONTEXT(
                                    "Category", "CommonTerms")) +
                                    20,
                                40, 300, TruncationMode::End),
                            0);
  category_list_->AddColumn(
      std::make_unique<BStringColumn>(
          B_TRANSLATE_CONTEXT("Amount", "CommonTerms"),
          category_list_->StringWidth(
              B_TRANSLATE_CONTEXT("Amount", "CommonTerms")) +
              20,
          40, 300, TruncationMode::End, BHorizontalAlignment::Right),
      1);
  category_list_->AddColumn(
      std::make_unique<BStringColumn>(
          B_TRANSLATE("Frequency"),
          category_list_->StringWidth(B_TRANSLATE("Frequency")) + 20, 40, 300,
          TruncationMode::End, BHorizontalAlignment::Right),
      2);
  category_list_->SetColumnFlags(BColumnFlag::Resize);

  auto income_row = std::make_unique<BRow>();
  income_row_ = income_row.get();
  category_list_->AddRow(std::move(income_row));
  auto expenses_row = std::make_unique<BRow>();
  expenses_row_ = expenses_row.get();
  category_list_->AddRow(std::move(expenses_row));
  income_row_->SetField(std::make_unique<BStringField>(
                            B_TRANSLATE_CONTEXT("Income", "CommonTerms")),
                        0);
  expenses_row_->SetField(std::make_unique<BStringField>(
                              B_TRANSLATE_CONTEXT("Expenses", "CommonTerms")),
                          0);
}

}  // namespace capitalbe_app
