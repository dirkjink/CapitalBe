/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 */
#include <capitalbe/app.hpp>
#include <capitalbe/database.hpp>

#include <gtest/gtest.h>
#include <ngui/Bitmap.h>
#include <ngui/Button.h>
#include <ngui/ListView.h>
#include <ngui/TextSystem.h>
#include <ngui/gfx/BackendRegistry.h>
#include <ngui/gfx/SkiaBackend.h>
#include <ngui/test/Driver.h>
#include <ngui/text/FontTextSystem.h>

#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <ios>
#include <memory>
#include <string>
#include <utility>

using namespace ngui;
using namespace ngui::test;

namespace capitalbe_app {

namespace {

// A fresh settings folder and ledger in the temporary directory.
class AppSmokeTest : public ::testing::Test {
 protected:
  void SetUp() override {
    directory_ =
        std::filesystem::temp_directory_path() /
        ("capitalbe-smoke-" +
         std::to_string(::testing::UnitTest::GetInstance()->random_seed()));
    std::filesystem::remove_all(directory_);
    std::filesystem::create_directories(directory_);
    // setenv() is POSIX's addition to <cstdlib>.
    // NOLINTNEXTLINE(misc-include-cleaner)
    ::setenv("XDG_CONFIG_HOME", directory_.string().c_str(), 1);
    gfx::SkiaBackend::Register(gfx::BackendRegistry::Default());
    auto fonts = text::FontTextSystem::CreateBundled();
    ASSERT_TRUE(fonts.has_value());
    fonts_ = std::move(*fonts);
    TextSystem::SetDefault(fonts_.get());
  }

  void TearDown() override {
    TextSystem::SetDefault(nullptr);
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
  auto bitmap = window.Snapshot();
  if (!bitmap.has_value()) {
    return;
  }
  auto png = EncodePng(*bitmap);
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
  ASSERT_TRUE(driver.InitCheck().has_value());
  ASSERT_TRUE(driver.WaitForIdle().has_value());

  const WindowRef main = driver.Window("CapitalBe: test-ledger");
  ASSERT_TRUE(main.IsValid());
  const WindowRef account = driver.Window("New account");
  ASSERT_TRUE(account.IsValid());

  save_snapshot(account, "new-account");

  // When
  ASSERT_TRUE(driver.Click(account.Find("accname")).has_value());
  ASSERT_TRUE(driver.Type("Checking").has_value());
  ASSERT_TRUE(driver.Click(account.Find<BButton>("okbutton")).has_value());
  ASSERT_TRUE(driver.WaitForIdle().has_value());

  // Then
  EXPECT_NE(database().account_by_name("Checking"), nullptr);
  const auto count =
      main.Find<BListView>("AccountList").With<BListView>([](BListView& list) {
        return list.CountItems();
      });
  EXPECT_EQ(count, 1);
  save_snapshot(main, "main-window");
}

}  // namespace capitalbe_app
