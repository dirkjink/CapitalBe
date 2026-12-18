/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 */
#include <capitalbe/app.hpp>
#include <capitalbe/budget.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/fixed.hpp>
#include <capitalbe/main_window.hpp>
#include <capitalbe/split_view.hpp>
#include <capitalbe/time_support.hpp>
#include <capitalbe/transaction_data.hpp>
#include <capitalbe/transaction_edit_window.hpp>

#include <gtest/gtest.h>
#include <libngui/gfx/backend_registry.hpp>
#include <libngui/gfx/bitmap.hpp>
#include <libngui/gfx/skia_backend.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/looper.hpp>
#include <libngui/message.hpp>
#include <libngui/test/driver.hpp>
#include <libngui/text/font_text_system.hpp>
#include <libngui/text/text_system.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/column_list_view.hpp>
#include <libngui/widgets/column_types.hpp>
#include <libngui/widgets/list_view.hpp>
#include <libngui/widgets/menu_field.hpp>
#include <libngui/widgets/menu_item.hpp>
#include <libngui/window.hpp>

#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <ios>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

using namespace ngui;
using namespace ngui::test;

namespace capitalbe_app {

namespace {

// A fresh settings folder and ledger in the temporary directory.
class AppSmokeTest : public ::testing::Test {
 protected:
  void SetUp() override {
    // One folder per test: ctest runs the tests in parallel processes, whose
    // random seed is the same 0 without --gtest_shuffle.
    directory_ =
        std::filesystem::temp_directory_path() /
        (std::string("capitalbe-smoke-") +
         ::testing::UnitTest::GetInstance()->current_test_info()->name());
    std::filesystem::remove_all(directory_);
    std::filesystem::create_directories(directory_);
    // setenv() is POSIX's addition to <cstdlib>.
    // NOLINTNEXTLINE(misc-include-cleaner)
    ::setenv("XDG_CONFIG_HOME", directory_.string().c_str(), 1);
    std::ignore =
        gfx::SkiaBackend::add_to_registry(gfx::BackendRegistry::get_default());
    auto fonts = text::FontTextSystem::create_bundled();
    ASSERT_TRUE(fonts.has_value());
    fonts_ = std::move(*fonts);
    text::TextSystem::set_default(fonts_.get());
  }

  void TearDown() override {
    text::TextSystem::set_default(nullptr);
    std::filesystem::remove_all(directory_);
  }

  std::filesystem::path directory_;
  std::unique_ptr<text::FontTextSystem> fonts_;
};

// With CAPITALBE_SNAPSHOT_DIR set, writes \a window as <name>.png there, to
// look at the port without a desktop.
void save_snapshot(const WindowRef& window, const char* name) {
  const char* directory = std::getenv("CAPITALBE_SNAPSHOT_DIR");
  if (directory == nullptr || *directory == '\0') {
    return;
  }
  auto bitmap = window.snapshot();
  if (!bitmap.has_value()) {
    return;
  }
  auto png = gfx::encode_png(*bitmap);
  if (!png.has_value()) {
    return;
  }
  std::ofstream file(
      std::filesystem::path(directory) / (std::string(name) + ".png"),
      std::ios::binary);
  // std::ostream writes bytes as char.
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  file.write(reinterpret_cast<const char*>(png->data()),
             static_cast<std::streamsize>(png->size()));
}

// Invokes the item \a label of the menu field \a field, as a click on it
// would.
void choose(const WindowRef& window, std::string_view field,
            std::string_view label) {
  ASSERT_TRUE(
      window.find(field)
          .run([label](View& view) {
            widgets::MenuItem* item =
                dynamic_cast<widgets::MenuField&>(view).menu()->find_item(
                    label);
            ASSERT_NE(item, nullptr) << label;
            std::ignore = item->invoke();
          })
          .has_value());
}

// The texts of the first \a fields fields of each row of the report's grid.
std::vector<std::vector<std::string>> grid_texts(const WindowRef& report,
                                                 std::int32_t fields) {
  std::vector<std::vector<std::string>> texts;
  std::ignore = report.find("gridview").run([&texts, fields](View& view) {
    const auto& grid = dynamic_cast<widgets::ColumnListView&>(view);
    for (std::int32_t i = 0; i < grid.count_rows(); i++) {
      const widgets::Row* row = grid.row_at(i);
      std::vector<std::string>& line = texts.emplace_back();
      for (std::int32_t field = 0; field < fields; field++) {
        const auto* text =
            dynamic_cast<const widgets::StringField*>(row->get_field(field));
        line.push_back(text != nullptr ? text->string() : std::string());
      }
    }
  });
  return texts;
}

// Types \a name into the "New account" window and confirms it.
void create_account(Driver& driver, std::string_view name) {
  const WindowRef account = driver.window("New account");
  ASSERT_TRUE(driver.click(account.find("accname")).has_value());
  ASSERT_TRUE(driver.type(name).has_value());
  ASSERT_TRUE(
      driver.click(account.find<widgets::Button>("okbutton")).has_value());
  ASSERT_TRUE(driver.wait_for_idle().has_value());
}

// An expense of 30.00 for "Food" on January 1st of this year, and a monthly
// budget of 100.00 for food.
void add_food_expense_and_budget() {
  TransactionData expense;
  expense.set_account(database().account_by_name("Checking"));
  expense.set_date(get_current_year());
  expense.set_payee("Market");
  expense.set_type("ATM");
  expense.set_amount(Fixed(-30));
  expense.set_category("Food");
  ASSERT_TRUE(database().add_transaction(expense));
  // A budget entry needs its category, which the expense creates.
  database().add_budget_entry(
      BudgetEntry("Food", Fixed(100), BudgetPeriod::monthly, true));
}

// The ledger of the budget test: the account "Checking" with the expense and
// the budget of add_food_expense_and_budget().
void prepare_budget_ledger(Driver& driver) {
  ASSERT_TRUE(driver.init_check().has_value() &&
              driver.wait_for_idle().has_value());
  // A failure here leaves no account "Checking", so the expense fails too.
  create_account(driver, "Checking");
  add_food_expense_and_budget();
}

// Opens the Reports window from \a main and shows the budget by month.
void open_budget_report(Driver& driver, const WindowRef& main) {
  ASSERT_TRUE(main.find("AccountList")
                  .run([](View& view) {
                    Message message(m_show_reports_window);
                    view.window()->message_received(&message);
                  })
                  .has_value());
  ASSERT_TRUE(driver.wait_for_idle().has_value());
  const WindowRef report = driver.window("Reports");
  ASSERT_TRUE(report.is_valid());
  choose(report, "reportfield", "Budget");
  choose(report, "subtotalfield", "Month");
  ASSERT_TRUE(driver.wait_for_idle().has_value());
}

// Checks the category, budget, actual and difference rows of the report's
// first category in \a column.
void expect_column(const std::vector<std::vector<std::string>>& rows,
                   std::size_t column, std::string_view budget,
                   std::string_view actual, std::string_view difference) {
  ASSERT_GE(rows.size(), 4U);
  EXPECT_EQ(rows.at(1).at(0), "Food");
  EXPECT_EQ(rows.at(1).at(column), budget) << "column " << column;
  EXPECT_EQ(rows.at(2).at(column), actual) << "column " << column;
  EXPECT_EQ(rows.at(3).at(column), difference) << "column " << column;
}

// Checks January's column of the budget report and, where the year has one
// by now, February's.
void expect_budget_months(const WindowRef& report) {
  const std::vector<std::vector<std::string>> rows = grid_texts(report, 3);
  expect_column(rows, 1, "100.00", "30.00", "70.00");
  if (increment_date_by_month(get_current_year()) < get_current_date()) {
    expect_column(rows, 2, "100.00", "0.00", "100.00");
  }
}

// Whether the split items of the "Edit transaction" window are hidden;
// nullopt without the window.
std::optional<bool> is_split_hidden(const WindowRef& edit) {
  return edit.find<SplitView>("splitview").with<SplitView>([](SplitView& view) {
    return view.is_split_hidden();
  });
}

}  // namespace

TEST_F(AppSmokeTest, CreatesALedgerAndAnAccount) {
  // What is tested: CapitalBe started headless with a ledger that does not
  //   exist yet, then an account typed into the "New account" window.
  // Success criteria: the main window shows the ledger, the new-account
  //   window opens by itself, and after OK the account is in the database
  //   and in the account list.
  // Why it matters: it runs the whole port end to end: App, MainWindow,
  //   the database, a dialog on its own thread and the asynchronous
  //   notifications back to the main window.
  //
  // Given
  const TestEnvironment environment;
  const std::string ledger = (directory_ / "test-ledger").string();
  std::string program = "CapitalBe";
  std::string ledger_argument = ledger;
  std::array<char*, 3> argv{program.data(), ledger_argument.data(), nullptr};
  App app(2, argv.data());
  Driver driver(app);
  ASSERT_TRUE(driver.init_check().has_value());
  ASSERT_TRUE(driver.wait_for_idle().has_value());

  const WindowRef main = driver.window("CapitalBe: test-ledger");
  ASSERT_TRUE(main.is_valid());
  const WindowRef account = driver.window("New account");
  ASSERT_TRUE(account.is_valid());

  save_snapshot(account, "new-account");

  // When
  ASSERT_TRUE(driver.click(account.find("accname")).has_value());
  ASSERT_TRUE(driver.type("Checking").has_value());
  ASSERT_TRUE(
      driver.click(account.find<widgets::Button>("okbutton")).has_value());
  ASSERT_TRUE(driver.wait_for_idle().has_value());

  // Then
  EXPECT_NE(database().account_by_name("Checking"), nullptr);
  const auto count = main.find<widgets::ListView>("AccountList")
                         .with<widgets::ListView>([](widgets::ListView& list) {
                           return list.count_items();
                         });
  EXPECT_EQ(count, 1);
  save_snapshot(main, "main-window");
}

// The budget report shows each month's budget, spending and difference.
TEST_F(AppSmokeTest, ShowsTheBudgetReportByMonth) {
  // What is tested: the Reports window of a ledger with a monthly budget of
  //   100.00 for "Food" and an expense of 30.00 for food on January 1st of
  //   this year, switched to the budget report by month.
  // Success criteria: the report has the rows of "Food": the budget 100.00,
  //   the actual amount 30.00 and the difference 70.00 in January's column;
  //   February's column, where the year has one by now, shows 100.00, 0.00
  //   and 100.00.
  // Why it matters: the budget report wrote every month into one column and
  //   was left out of the menu for it; this runs it as the user does, from
  //   the menu to the grid.
  //
  // Given
  if (get_current_year() >= get_current_date()) {
    GTEST_SKIP() << "the report covers no day on January 1st";
  }
  const TestEnvironment environment;
  const std::string ledger = (directory_ / "budget-ledger").string();
  std::string program = "CapitalBe";
  std::string ledger_argument = ledger;
  std::array<char*, 3> argv{program.data(), ledger_argument.data(), nullptr};
  App app(2, argv.data());
  Driver driver(app);
  ASSERT_NO_FATAL_FAILURE(prepare_budget_ledger(driver));
  const WindowRef main = driver.window("CapitalBe: budget-ledger");

  // When
  ASSERT_NO_FATAL_FAILURE(open_budget_report(driver, main));
  const WindowRef report = driver.window("Reports");
  save_snapshot(report, "budget-report");

  // Then
  expect_budget_months(report);
}

// The shortcuts of the "Edit transaction" window.
TEST_F(AppSmokeTest, EditsATransactionWithShortcuts) {
  // What is tested: the "Edit transaction" window of an expense, then
  //   Command+S twice and Escape.
  // Success criteria: the window opens with the split items hidden, the
  //   first Command+S shows them, the second hides them again, and Escape
  //   closes the window.
  // Why it matters: the window's keys went through a filter of its own;
  //   they are shortcuts of the window now, as in Haiku's original.
  //
  // Given
  const TestEnvironment environment;
  const std::string ledger = (directory_ / "edit-ledger").string();
  std::string program = "CapitalBe";
  std::string ledger_argument = ledger;
  std::array<char*, 3> argv{program.data(), ledger_argument.data(), nullptr};
  App app(2, argv.data());
  Driver driver(app);
  ASSERT_NO_FATAL_FAILURE(prepare_budget_ledger(driver));
  TransactionData expense;
  expense.set_account(database().account_by_name("Checking"));
  expense.set_date(get_current_date());
  expense.set_payee("Market");
  expense.set_type("ATM");
  expense.set_amount(Fixed(-12));
  expense.set_category("Food");
  auto window = std::make_unique<TransactionEditWindow>(expense);
  window->show();
  ASSERT_TRUE(Looper::run(std::move(window)).has_value());
  const WindowRef edit = driver.window("Edit transaction");
  ASSERT_TRUE(edit.is_valid());
  ASSERT_TRUE(driver.click(edit.find("memoentry")).has_value());
  ASSERT_EQ(is_split_hidden(edit), true);

  // When, then
  ASSERT_TRUE(driver.key('s', Modifier::command).has_value());
  ASSERT_TRUE(driver.wait_for_idle().has_value());
  EXPECT_EQ(is_split_hidden(edit), false);

  ASSERT_TRUE(driver.key('s', Modifier::command).has_value());
  ASSERT_TRUE(driver.wait_for_idle().has_value());
  EXPECT_EQ(is_split_hidden(edit), true);

  ASSERT_TRUE(driver.key(keys::escape).has_value());
  ASSERT_TRUE(driver.wait_for_idle().has_value());
  EXPECT_FALSE(edit.is_valid());
}

}  // namespace capitalbe_app
