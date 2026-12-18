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

#include <libngui/gfx/rect.hpp>
#include <libngui/gfx/size.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/layout/layout_builder.hpp>
#include <libngui/layout/layout_utils.hpp>
#include <libngui/locale/catalog.hpp>
#include <libngui/locale/number_format.hpp>
#include <libngui/message.hpp>
#include <libngui/text/font.hpp>
#include <libngui/text/text_system.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/column_list_view.hpp>
#include <libngui/widgets/column_types.hpp>
#include <libngui/widgets/control.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/widgets/menu_bar.hpp>
#include <libngui/widgets/menu_item.hpp>
#include <libngui/widgets/text_view.hpp>
#include <libngui/window.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <utility>

using namespace ngui;

// The context of LIBNGUI_TRANSLATE() in this file.
constexpr const char* translation_context = "BudgetWindow";

namespace capitalbe_app {

constexpr std::uint32_t m_categories_changed = ngui::four_char_code("mccc");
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
    : Window(gfx::Rect{}, LIBNGUI_TRANSLATE("Budget"), WindowLook::document,
             WindowFeel::normal, WindowFlag::auto_update_size_limits),
      bar_(bar_owner_.get()),
      income_grid_(13, 0),
      expenses_grid_(13, 0) {
  const locale::NumberFormat number_formatter;
  decimal_symbol_ = number_formatter.decimal_separator();
  bar_owner_ = std::make_unique<widgets::MenuBar>("menubar");

  bar_->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Recalculate all"),
      std::make_unique<Message>(m_budget_recalculate)));
  bar_->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Set all to zero"),
      std::make_unique<Message>(m_budget_zero)));

  // Help icon menu
  auto help_bar = std::make_unique<widgets::MenuBar>("helpbar");
  {
    auto help_icon = get_help_icon();
    help_bar->add_item(
        std::make_unique<IconMenuItem>("", std::make_unique<Message>(m_help),
                                       help_icon.get(), mini_icon_size));
  }

  build_budget_summary();
  build_stats_and_editor();
  build_category_list();

  layout::builder::Group<>(cat_box_, layout::Orientation::vertical, 0.0F)
      .set_insets(layout::use_default_spacing, layout::use_big_spacing,
                  layout::use_default_spacing, layout::use_small_spacing)
      .add(std::move(amount_label_owner_))
      .add(std::move(amount_box_owner_))
      .add_grid(layout::use_default_spacing, 1.0F)
      .add(std::move(monthly_owner_), 0, 0)
      .add(std::move(weekly_owner_), 1, 0)
      .add(std::move(quarterly_owner_), 0, 1)
      .add(std::move(annually_owner_), 1, 1)
      .end();
  // layout::builder's add() took the box over; the analyzer does not see it.
  // NOLINTNEXTLINE(clang-analyzer-cplusplus.NewDelete)
  amount_box_->set_text("");
  // NewGUI port: the box sends M_NEXT_FIELD … to itself (its
  // attached_to_window()), which passes them on to its parents and this window

  if (database().count_budget_entries() == 0) {
    generate_budget(false);
  }

  refresh_budget_grid();
  refresh_categories();
  refresh_budget_summary();
  category_list_->make_focus(true);

  layout::builder::Group<>(this, layout::Orientation::vertical, 0.0F)
      .set_insets(0)
      .add_group(layout::Orientation::horizontal, 0.0F)
      .add(std::move(bar_owner_), 1.0F)
      .add(std::move(help_bar), 0.0F)
      .end()
      .add_group(layout::Orientation::vertical)
      .set_insets(layout::use_default_spacing, layout::use_small_spacing,
                  layout::use_default_spacing, layout::use_default_spacing)
      .add_group(layout::Orientation::horizontal, 0, 1.0F)
      .add(std::move(category_list_owner_))
      .add_group(layout::Orientation::vertical, -2)
      .add(std::move(cat_box_owner_))
      .add(std::move(cat_stat_owner_))
      .end()
      .end()
      .add(std::move(budget_summary_owner_), 0.0F)
      .end();

  const text::FontHeight fh = text::Font::plain().height();
  float rowheight = fh.ascent + fh.descent + fh.leading;
  rowheight = std::max(14.0F, rowheight);
  budget_summary_->set_explicit_min_size(
      gfx::Size{layout::size_unset, rowheight * 6});

  resize_to_preferred();
  resize_by(0, rowheight * 3);

  center_in(frame);
}

void BudgetWindow::message_received(Message* msg) {
  switch (msg->what) {
    case m_help: {
      open_documentation("budget.html", nullptr);
      break;
    }
    case m_select_category: {
      handle_category_selection();
      amount_box_->make_focus(true);
      break;
    }
    case m_amount_changed: {
      std::string str(amount_box_->text());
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

      widgets::Row* row = category_list_->next_selected();
      if (row == nullptr) {
        break;
      }

      (void)row->set_field(std::make_unique<widgets::StringField>(str), 1);
      category_list_->update_row(row);

      BudgetEntry entry;
      database().get_budget_entry(
          dynamic_cast<widgets::StringField*>(row->get_field(0))
              ->string()
              .c_str(),
          entry);
      entry.amount = f;
      if (entry.isexpense) {
        entry.amount.invert();
      }
      database().add_budget_entry(entry);

      refresh_budget_grid();
      refresh_budget_summary();

      budget_summary_->set_focus_row(entry.isexpense ? 1 : 0);
      budget_summary_->set_focus_row(2);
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
      if (amount_box_->text_view()->is_focus()) {
        monthly_->make_focus(true);
      }
      break;
    }
    case m_previous_field: {
      if (amount_box_->text_view()->is_focus()) {
        category_list_->make_focus(true);
      }
      break;
    }
    default:
      Window::message_received(msg);
  }
}

void BudgetWindow::handle_category_selection() {
  widgets::Row* row = category_list_->next_selected();
  if (row == nullptr) {
    amount_box_->set_text("");
    monthly_->set_value(widgets::control_on);
    (void)stat_average_row_->set_field(
        std::make_unique<widgets::StringField>(""), 1);
    (void)stat_highest_row_->set_field(
        std::make_unique<widgets::StringField>(""), 1);
    (void)stat_lowest_row_->set_field(
        std::make_unique<widgets::StringField>(""), 1);
    return;
  }

  BudgetEntry entry;
  auto* strfield = dynamic_cast<widgets::StringField*>(row->get_field(0));
  if (strfield == nullptr ||
      !database().get_budget_entry(strfield->string().c_str(), entry)) {
    return;
  }

  std::string label(LIBNGUI_TRANSLATE("Budget category: %category%"));
  if (const size_t pos = label.find("%category%"); pos != std::string::npos) {
    label.replace(pos, strlen("%category%"), strfield->string());
  }
  cat_box_->set_label(label);

  switch (entry.period) {
    case BudgetPeriod::weekly: {
      weekly_->set_value(widgets::control_on);
      break;
    }
    case BudgetPeriod::quarterly: {
      quarterly_->set_value(widgets::control_on);
      break;
    }
    case BudgetPeriod::annually: {
      annually_->set_value(widgets::control_on);
      break;
    }
    default: {
      monthly_->set_value(widgets::control_on);
      break;
    }
  }

  std::string str;
  default_locale().currency_to_string(entry.amount.absolute_value(), str);
  truncate_at_decimal(str, decimal_symbol_);
  remove_first(str, default_locale().currency_symbol());
  amount_box_->set_text(str);

  Fixed high;
  Fixed low;
  Fixed avg;
  calc_stats(entry.name.c_str(), high, low, avg);

  default_locale().currency_to_string(avg.absolute_value(), str);
  remove_first(str, default_locale().currency_symbol());
  (void)stat_average_row_->set_field(
      std::make_unique<widgets::StringField>(str), 1);

  default_locale().currency_to_string(high.absolute_value(), str);
  remove_first(str, default_locale().currency_symbol());
  (void)stat_highest_row_->set_field(
      std::make_unique<widgets::StringField>(str), 1);

  default_locale().currency_to_string(low.absolute_value(), str);
  remove_first(str, default_locale().currency_symbol());
  (void)stat_lowest_row_->set_field(std::make_unique<widgets::StringField>(str),
                                    1);

  cat_stat_->invalidate();
}

void BudgetWindow::refresh_categories() {
  category_list_->make_empty();
  auto income_row = std::make_unique<widgets::Row>();
  income_row_ = income_row.get();
  category_list_->add_row(std::move(income_row));
  auto expenses_row = std::make_unique<widgets::Row>();
  expenses_row_ = expenses_row.get();
  category_list_->add_row(std::move(expenses_row));
  (void)income_row_->set_field(
      std::make_unique<widgets::StringField>(
          LIBNGUI_TRANSLATE_CONTEXT("Income", "CommonTerms")),
      0);
  (void)expenses_row_->set_field(
      std::make_unique<widgets::StringField>(
          LIBNGUI_TRANSLATE_CONTEXT("Expenses", "CommonTerms")),
      0);

  CppSQLite3Query query = database().db_query(
      "SELECT category,amount,period,isexpense FROM budgetlist ORDER BY "
      "category",
      "BudgetWindow::RefreshCategories");
  float maxwidth = category_list_->string_width("Category");
  while (!query.eof()) {
    const std::string cat = query.get_string_field(0);
    if (cat == LIBNGUI_TRANSLATE_CONTEXT("Opening balance", "CommonTerms")) {
      query.next_row();
      continue;
    }
    Fixed amount;
    amount.set_premultiplied(query.get_int64_field(1));
    const auto period = static_cast<BudgetPeriod>(query.get_int_field(2));

    auto new_row = std::make_unique<widgets::Row>();
    widgets::Row* row = new_row.get();

    if (query.get_int_field(3) == 0) {
      category_list_->add_row(std::move(new_row), income_row_);
    } else {
      category_list_->add_row(std::move(new_row), expenses_row_);
    }

    (void)row->set_field(std::make_unique<widgets::StringField>(cat), 0);

    std::string amountstr;
    default_locale().currency_to_string(amount.absolute_value(), amountstr);
    truncate_at_decimal(amountstr, decimal_symbol_);
    remove_first(amountstr, default_locale().currency_symbol());

    (void)row->set_field(std::make_unique<widgets::StringField>(amountstr), 1);

    const float tempwidth = category_list_->string_width(cat);
    maxwidth = std::max(tempwidth, maxwidth);

    (void)row->set_field(
        std::make_unique<widgets::StringField>(budget_period_to_string(period)),
        2);

    query.next_row();
  }
  category_list_->column_at(0)->set_width(maxwidth + 30);
  category_list_->expand_or_collapse(income_row_, true);
  category_list_->expand_or_collapse(expenses_row_, true);
}

void BudgetWindow::refresh_budget_summary() {
  Fixed itotal;
  Fixed stotal;
  Fixed mtotal;
  Fixed f;
  Fixed irowtotal;
  Fixed srowtotal;
  Fixed ttotal;
  for (std::int32_t i = 0; i < 12; i++) {
    itotal = stotal = mtotal = 0;

    for (std::int32_t j = 0; j < income_grid_.count_items(); j++) {
      income_grid_.value_at(static_cast<std::uint32_t>(i),
                            static_cast<std::uint32_t>(j), f);
      itotal += f;
      irowtotal += f;
    }

    for (std::int32_t j = 0; j < expenses_grid_.count_items(); j++) {
      expenses_grid_.value_at(static_cast<std::uint32_t>(i),
                              static_cast<std::uint32_t>(j), f);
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

    widgets::Row* irow = budget_summary_->row_at(0);
    widgets::Row* srow = budget_summary_->row_at(1);
    widgets::Row* mrow = budget_summary_->row_at(2);

    (void)irow->set_field(std::make_unique<widgets::StringField>(itemp), i + 1);
    (void)srow->set_field(std::make_unique<widgets::StringField>(stemp), i + 1);
    (void)mrow->set_field(std::make_unique<widgets::StringField>(mtemp), i + 1);
  }

  std::string ttemp;

  default_locale().currency_to_string(irowtotal, ttemp);
  truncate_at_decimal(ttemp, decimal_symbol_);
  remove_first(ttemp, default_locale().currency_symbol());
  (void)budget_summary_->row_at(0)->set_field(
      std::make_unique<widgets::StringField>(ttemp), 13);

  default_locale().currency_to_string(srowtotal, ttemp);
  truncate_at_decimal(ttemp, decimal_symbol_);
  remove_first(ttemp, default_locale().currency_symbol());
  (void)budget_summary_->row_at(1)->set_field(
      std::make_unique<widgets::StringField>(ttemp), 13);

  default_locale().currency_to_string(ttotal, ttemp);
  truncate_at_decimal(ttemp, decimal_symbol_);
  remove_first(ttemp, default_locale().currency_symbol());
  (void)budget_summary_->row_at(2)->set_field(
      std::make_unique<widgets::StringField>(ttemp), 13);

  budget_summary_->resize_all_columns_to_preferred();
  budget_summary_->invalidate();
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

    const std::int32_t index = grid->count_items();
    grid->add_item();
    grid->set_row_title(index, cat.c_str());

    Fixed f(amount.absolute_value());
    switch (period) {
      case BudgetPeriod::quarterly: {
        f /= 3;
        Fixed qamt(amount);
        qamt *= 4;
        grid->set_value(12, static_cast<std::uint32_t>(index), qamt);
        break;
      }
      case BudgetPeriod::annually: {
        f /= 12;
        grid->set_value(12, static_cast<std::uint32_t>(index), amount);
        break;
      }
      default: {
        Fixed mamt(f);
        mamt *= 12;
        grid->set_value(12, static_cast<std::uint32_t>(index), mamt);
        break;
      }
    }

    for (std::int32_t i = 0; i < 12; i++) {
      grid->set_value(static_cast<std::uint32_t>(i),
                      static_cast<std::uint32_t>(index), f);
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

  float maxwidth = category_list_->string_width(
      LIBNGUI_TRANSLATE_CONTEXT("Category", "CommonTerms"));
  while (!query.eof()) {
    const std::string catname = query.get_string_field(0);

    if (i_compare(catname, LIBNGUI_TRANSLATE("Transfer")) == 0) {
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
    const float tempwidth = category_list_->string_width(catname);
    maxwidth = std::max(maxwidth, tempwidth);
    query.next_row();
  }

  query.finalize();

  // Now that we have the list of categories, query for transactions for each
  // account from each category

  std::string account_name;
  CppSQLite3Buffer buf_sql;
  Fixed cattotal;
  for (std::int32_t i = 0; i < income.count_items(); i++) {
    cattotal = 0;

    if (!zero) {
      for (std::int32_t j = 0; j < database().count_accounts(); j++) {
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
    income.set_value(0, static_cast<std::uint32_t>(i), cattotal);
    database().add_budget_entry(BudgetEntry(income.row_title(i), cattotal,
                                            BudgetPeriod::monthly, false));
  }

  for (std::int32_t i = 0; i < expenses.count_items(); i++) {
    cattotal = 0;

    if (!zero) {
      for (std::int32_t j = 0; j < database().count_accounts(); j++) {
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
    expenses.set_value(0, static_cast<std::uint32_t>(i), cattotal);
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
  for (std::int32_t j = 0; j < database().count_accounts(); j++) {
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
  for (std::int32_t j = 0; j < database().count_accounts(); j++) {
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
  for (std::int32_t j = 0; j < database().count_accounts(); j++) {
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
  widgets::Row* row = category_list_->next_selected();
  if (row == nullptr) {
    return;
  }

  BudgetEntry entry;
  auto* strfield = dynamic_cast<widgets::StringField*>(row->get_field(0));
  if (strfield == nullptr ||
      !database().get_budget_entry(strfield->string().c_str(), entry)) {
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

  (void)row->set_field(std::make_unique<widgets::StringField>(str), 1);
  amount_box_->set_text(str);

  (void)row->set_field(std::make_unique<widgets::StringField>(
                           budget_period_to_string(entry.period)),
                       2);
  category_list_->update_row(row);
}

void BudgetWindow::build_stats_and_editor() {
  // Add the category statistics
  std::string temp;
  const text::Font plain_font = text::Font::plain();
  const float statwidth =
      plain_font.string_width(LIBNGUI_TRANSLATE("12 month statistics")) + 20;
  const float amountwidth = plain_font.string_width("000,000.00") + 20;

  cat_stat_owner_ = std::make_unique<widgets::ColumnListView>(
      "categorystats", ViewFlag::will_draw | ViewFlag::navigable,
      BorderStyle::fancy, false);
  cat_stat_ = cat_stat_owner_.get();

  const text::FontHeight fh = cat_stat_->font_height();
  float rowheight = fh.ascent + fh.descent + fh.leading;
  rowheight = std::max(14.0F, rowheight);
  cat_stat_->set_explicit_min_size(
      gfx::Size{statwidth + amountwidth + 50, rowheight * 5});

  cat_stat_->add_column(std::make_unique<widgets::StringColumn>(
                            LIBNGUI_TRANSLATE("12 month statistics"), statwidth,
                            10, 300, text::TruncationMode::end),
                        0);
  cat_stat_->add_column(std::make_unique<widgets::StringColumn>(
                            LIBNGUI_TRANSLATE_CONTEXT("Amount", "CommonTerms"),
                            amountwidth, 10, 300, text::TruncationMode::end),
                        1);
  cat_stat_->set_sorting_enabled(false);
  cat_stat_->set_column_flags(widgets::ColumnFlag::resize);
  auto stat_average_row = std::make_unique<widgets::Row>();
  stat_average_row_ = stat_average_row.get();
  auto stat_highest_row = std::make_unique<widgets::Row>();
  stat_highest_row_ = stat_highest_row.get();
  auto stat_lowest_row = std::make_unique<widgets::Row>();
  stat_lowest_row_ = stat_lowest_row.get();
  cat_stat_->add_row(std::move(stat_average_row));
  cat_stat_->add_row(std::move(stat_highest_row));
  cat_stat_->add_row(std::move(stat_lowest_row));

  (void)stat_average_row_->set_field(
      std::make_unique<widgets::StringField>(LIBNGUI_TRANSLATE("Average")), 0);
  (void)stat_highest_row_->set_field(
      std::make_unique<widgets::StringField>(LIBNGUI_TRANSLATE("Highest")), 0);
  (void)stat_lowest_row_->set_field(
      std::make_unique<widgets::StringField>(LIBNGUI_TRANSLATE("Lowest")), 0);

  // Add the category editor
  cat_box_owner_ = std::make_unique<widgets::GroupBox>("catbox");
  cat_box_ = cat_box_owner_.get();
  cat_box_->set_label(LIBNGUI_TRANSLATE("Budget category:"));

  auto monthly = std::make_unique<widgets::RadioButton>(
      "monthoption", LIBNGUI_TRANSLATE("Monthly"),
      std::make_unique<Message>(m_set_period_month));
  monthly_ = monthly.get();
  monthly_owner_ = std::move(monthly);
  auto weekly = std::make_unique<widgets::RadioButton>(
      "weekoption", LIBNGUI_TRANSLATE("Weekly"),
      std::make_unique<Message>(m_set_period_week));
  weekly_ = weekly.get();
  weekly_owner_ = std::move(weekly);
  auto quarterly = std::make_unique<widgets::RadioButton>(
      "quarteroption", LIBNGUI_TRANSLATE("Quarterly"),
      std::make_unique<Message>(m_set_period_quarter));
  quarterly_ = quarterly.get();
  quarterly_owner_ = std::move(quarterly);
  auto annually = std::make_unique<widgets::RadioButton>(
      "yearoption", LIBNGUI_TRANSLATE("Annually"),
      std::make_unique<Message>(m_set_period_year));
  annually_ = annually.get();
  annually_owner_ = std::move(annually);

  monthly_->set_value(widgets::control_on);

  temp = LIBNGUI_TRANSLATE_CONTEXT("Amount", "CommonTerms");
  temp += ":";
  auto amount_label = std::make_unique<widgets::Label>("amountlabel", temp);
  amount_label_ = amount_label.get();
  amount_label_owner_ = std::move(amount_label);

  auto amount_box = std::make_unique<CurrencyBox>(
      "amountbox", nullptr, "$00,000.00",
      std::make_unique<Message>(m_amount_changed));
  amount_box_ = amount_box.get();
  amount_box_owner_ = std::move(amount_box);
}

void BudgetWindow::build_budget_summary() {
  auto summary_income_row = std::make_unique<widgets::Row>();
  summary_income_row_ = summary_income_row.get();
  auto summary_expenses_row = std::make_unique<widgets::Row>();
  summary_expenses_row_ = summary_expenses_row.get();
  auto summary_total_row = std::make_unique<widgets::Row>();
  summary_total_row_ = summary_total_row.get();

  budget_summary_owner_ = std::make_unique<widgets::ColumnListView>(
      "budgetsummary", ViewFlag::will_draw | ViewFlag::navigable,
      BorderStyle::fancy);
  budget_summary_ = budget_summary_owner_.get();
  budget_summary_->set_sorting_enabled(false);
  budget_summary_->add_column(
      std::make_unique<widgets::StringColumn>(
          LIBNGUI_TRANSLATE("Summary"),
          budget_summary_->string_width(
              LIBNGUI_TRANSLATE_CONTEXT("Expenses", "CommonTerms")) +
              20,
          10, 300, text::TruncationMode::end),
      0);
  budget_summary_->add_row(std::move(summary_income_row));
  budget_summary_->add_row(std::move(summary_expenses_row));
  budget_summary_->add_row(std::move(summary_total_row));
  budget_summary_->set_column_flags(widgets::ColumnFlag::resize);

  (void)summary_income_row_->set_field(
      std::make_unique<widgets::StringField>(
          LIBNGUI_TRANSLATE_CONTEXT("Income", "CommonTerms")),
      0);
  (void)summary_expenses_row_->set_field(
      std::make_unique<widgets::StringField>(
          LIBNGUI_TRANSLATE_CONTEXT("Expenses", "CommonTerms")),
      0);
  (void)summary_total_row_->set_field(
      std::make_unique<widgets::StringField>(LIBNGUI_TRANSLATE("Total")), 0);

  // Add all the calendar stuff
  for (int i = 0; i < 12; i++) {
    const std::string month =
        get_short_month_name(static_cast<std::uint8_t>(i));
    budget_summary_->add_column(
        std::make_unique<widgets::StringColumn>(
            month, budget_summary_->string_width(month) + 25, 10, 300,
            text::TruncationMode::end, layout::HorizontalAlignment::right),
        i + 1);
    (void)summary_income_row_->set_field(
        std::make_unique<widgets::StringField>(""), i + 1);
    (void)summary_expenses_row_->set_field(
        std::make_unique<widgets::StringField>(""), i + 1);
    (void)summary_total_row_->set_field(
        std::make_unique<widgets::StringField>(""), i + 1);
  }
  budget_summary_->add_column(
      std::make_unique<widgets::StringColumn>(
          LIBNGUI_TRANSLATE("Total"),
          budget_summary_->string_width(LIBNGUI_TRANSLATE("Total")) + 20, 10,
          300, text::TruncationMode::end, layout::HorizontalAlignment::right),
      13);
  (void)summary_income_row_->set_field(
      std::make_unique<widgets::StringField>(""), 13);
  (void)summary_expenses_row_->set_field(
      std::make_unique<widgets::StringField>(""), 13);
  (void)summary_total_row_->set_field(
      std::make_unique<widgets::StringField>(""), 13);

  budget_summary_->update_row(summary_income_row_);
  budget_summary_->update_row(summary_expenses_row_);
  budget_summary_->update_row(summary_total_row_);
}

void BudgetWindow::build_category_list() {
  category_list_owner_ = std::make_unique<widgets::ColumnListView>(
      "categorylist", ViewFlag::will_draw | ViewFlag::navigable,
      BorderStyle::fancy, true);
  category_list_ = category_list_owner_.get();
  category_list_->set_sorting_enabled(false);
  category_list_->set_selection_message(
      std::make_unique<Message>(m_select_category));
  category_list_->add_column(
      std::make_unique<widgets::StringColumn>(
          LIBNGUI_TRANSLATE_CONTEXT("Category", "CommonTerms"),
          category_list_->string_width(
              LIBNGUI_TRANSLATE_CONTEXT("Category", "CommonTerms")) +
              20,
          40, 300, text::TruncationMode::end),
      0);
  category_list_->add_column(
      std::make_unique<widgets::StringColumn>(
          LIBNGUI_TRANSLATE_CONTEXT("Amount", "CommonTerms"),
          category_list_->string_width(
              LIBNGUI_TRANSLATE_CONTEXT("Amount", "CommonTerms")) +
              20,
          40, 300, text::TruncationMode::end,
          layout::HorizontalAlignment::right),
      1);
  category_list_->add_column(
      std::make_unique<widgets::StringColumn>(
          LIBNGUI_TRANSLATE("Frequency"),
          category_list_->string_width(LIBNGUI_TRANSLATE("Frequency")) + 20, 40,
          300, text::TruncationMode::end, layout::HorizontalAlignment::right),
      2);
  category_list_->set_column_flags(widgets::ColumnFlag::resize);

  auto income_row = std::make_unique<widgets::Row>();
  income_row_ = income_row.get();
  category_list_->add_row(std::move(income_row));
  auto expenses_row = std::make_unique<widgets::Row>();
  expenses_row_ = expenses_row.get();
  category_list_->add_row(std::move(expenses_row));
  (void)income_row_->set_field(
      std::make_unique<widgets::StringField>(
          LIBNGUI_TRANSLATE_CONTEXT("Income", "CommonTerms")),
      0);
  (void)expenses_row_->set_field(
      std::make_unique<widgets::StringField>(
          LIBNGUI_TRANSLATE_CONTEXT("Expenses", "CommonTerms")),
      0);
}

}  // namespace capitalbe_app
