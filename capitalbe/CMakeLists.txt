cmake_minimum_required(VERSION 3.28...4.4)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_CURRENT_BINARY_DIR)
  message(FATAL_ERROR "In-source builds are not supported. Remove CMakeCache.txt "
                      "and CMakeFiles/, then configure with -B <dir> or a preset.")
endif()
project(capitalbe VERSION 3.0.0
  DESCRIPTION "Personal finance manager, on the NewGUI toolkit"
  LANGUAGES CXX)

if(PROJECT_IS_TOP_LEVEL)
  include(CTest)
endif()
option(CAPITALBE_BUILD_TESTS "Build CapitalBe's unit and fuzz-regression tests (vcpkg feature tests)"
  ${PROJECT_IS_TOP_LEVEL})
option(CAPITALBE_WITH_SDL3 "Real windows through NewGUI's SDL3 platform (vcpkg feature sdl3)" OFF)
option(CAPITALBE_FUZZING "Build the fuzz targets as libFuzzer executables (Clang)" OFF)
if(CAPITALBE_FUZZING AND NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  message(FATAL_ERROR "CAPITALBE_FUZZING requires Clang (libFuzzer); use the preset fuzz with CXX=clang++")
endif()

include(GNUInstallDirs)

# NewGUI comes from the workspace, which adds the submodule external/NewGUI
# (docs/THIRD_PARTY.md). At the pinned commit NewGUI has no install rules,
# so this package does not build on its own against an installation.
if(NOT TARGET ngui::ngui)
  message(FATAL_ERROR "capitalbe needs NewGUI's targets (ngui::ngui); configure the "
                      "workspace in the repository root, e.g. cmake --preset dev")
endif()
if(NOT TARGET unofficial::sqlite3::sqlite3)
  find_package(unofficial-sqlite3 CONFIG REQUIRED)
endif()

# Everything except main() goes into an object library, so unit tests and
# fuzz targets can link the program's internals without a second
# compilation.
add_library(capitalbe_objects OBJECT)
target_sources(capitalbe_objects
  PRIVATE
    capitalbe/Account.cpp
    capitalbe/AccountListView.cpp
    capitalbe/AccountSettingsWindow.cpp
    capitalbe/App.cpp
    capitalbe/AutoTextControl.cpp
    capitalbe/Budget.cpp
    capitalbe/BudgetReport.cpp
    capitalbe/BudgetWindow.cpp
    capitalbe/CalendarButton.cpp
    capitalbe/CalendarMenuWindow.cpp
    capitalbe/CalendarView.cpp
    capitalbe/CashFlowReport.cpp
    capitalbe/CategoryBox.cpp
    capitalbe/CategoryButton.cpp
    capitalbe/Category.cpp
    capitalbe/CategoryWindow.cpp
    capitalbe/CheckView.cpp
    capitalbe/CppSQLite3.cpp
    capitalbe/CurrencyBox.cpp
    capitalbe/Database.cpp
    capitalbe/DateBox.cpp
    capitalbe/FilterView.cpp
    capitalbe/Fixed.cpp
    capitalbe/Help.cpp
    capitalbe/IconMenuItem.cpp
    capitalbe/Import.cpp
    capitalbe/Locale.cpp
    capitalbe/MainWindow.cpp
    capitalbe/NavTextBox.cpp
    capitalbe/NetWorthReport.cpp
    capitalbe/Notifier.cpp
    capitalbe/NumBox.cpp
    capitalbe/PayeeBox.cpp
    capitalbe/PortSupport.cpp
    capitalbe/Preferences.cpp
    capitalbe/PrefWindow.cpp
    capitalbe/QuickTrackerItem.cpp
    capitalbe/ReconcileItem.cpp
    capitalbe/ReconcileWindow.cpp
    capitalbe/RegisterView.cpp
    capitalbe/ReportGrid.cpp
    capitalbe/ReportWindow.cpp
    capitalbe/ScheduleAddWindow.cpp
    capitalbe/ScheduledExecutor.cpp
    capitalbe/ScheduledTransData.cpp
    capitalbe/ScheduledTransItem.cpp
    capitalbe/ScheduleListWindow.cpp
    capitalbe/SplitItem.cpp
    capitalbe/SplitView.cpp
    capitalbe/SplitViewFilter.cpp
    capitalbe/StickyDrawButton.cpp
    capitalbe/TimeSupport.cpp
    capitalbe/Transaction.cpp
    capitalbe/TransactionData.cpp
    capitalbe/TransactionEditWindow.cpp
    capitalbe/TransactionItem.cpp
    capitalbe/TransactionLayout.cpp
    capitalbe/TransactionReport.cpp
    capitalbe/TransactionView.cpp
    capitalbe/TransferWindow.cpp
  # Base dir is the package root, so the include path is <capitalbe/...>.
  # The program installs no headers.
  PUBLIC FILE_SET HEADERS
    BASE_DIRS ${PROJECT_SOURCE_DIR}
    FILES
      capitalbe/Account.hpp
      capitalbe/AccountListView.hpp
      capitalbe/AccountSettingsWindow.hpp
      capitalbe/App.hpp
      capitalbe/AutoTextControl.hpp
      capitalbe/Budget.hpp
      capitalbe/BudgetWindow.hpp
      capitalbe/BuildOptions.hpp
      capitalbe/CalendarButton.hpp
      capitalbe/CalendarMenuWindow.hpp
      capitalbe/CalendarView.hpp
      capitalbe/CategoryBox.hpp
      capitalbe/CategoryButton.hpp
      capitalbe/Category.hpp
      capitalbe/CategoryWindow.hpp
      capitalbe/CBLocale.hpp
      capitalbe/CheckView.hpp
      capitalbe/CppSQLite3.hpp
      capitalbe/CurrencyBox.hpp
      capitalbe/Database.hpp
      capitalbe/DateBox.hpp
      capitalbe/FilterView.hpp
      capitalbe/Fixed.hpp
      capitalbe/Help.hpp
      capitalbe/IconMenuItem.hpp
      capitalbe/Import.hpp
      capitalbe/MainWindow.hpp
      capitalbe/MsgDefs.hpp
      capitalbe/NavTextBox.hpp
      capitalbe/Notifier.hpp
      capitalbe/NumBox.hpp
      capitalbe/PayeeBox.hpp
      capitalbe/PortSupport.hpp
      capitalbe/Preferences.hpp
      capitalbe/PrefWindow.hpp
      capitalbe/QuickTrackerItem.hpp
      capitalbe/ReconcileItem.hpp
      capitalbe/ReconcileWindow.hpp
      capitalbe/RegisterView.hpp
      capitalbe/ReportGrid.hpp
      capitalbe/ReportWindow.hpp
      capitalbe/ScheduleAddWindow.hpp
      capitalbe/ScheduledExecutor.hpp
      capitalbe/ScheduledTransData.hpp
      capitalbe/ScheduledTransItem.hpp
      capitalbe/ScheduleListWindow.hpp
      capitalbe/SplitItem.hpp
      capitalbe/SplitViewFilter.hpp
      capitalbe/SplitView.hpp
      capitalbe/StickyDrawButton.hpp
      capitalbe/TimeSupport.hpp
      capitalbe/TransactionData.hpp
      capitalbe/TransactionEditWindow.hpp
      capitalbe/Transaction.hpp
      capitalbe/TransactionItem.hpp
      capitalbe/TransactionLayout.hpp
      capitalbe/TransactionView.hpp
      capitalbe/TransferWindow.hpp)
target_compile_features(capitalbe_objects PUBLIC cxx_std_23)
target_link_libraries(capitalbe_objects
  PUBLIC
    ngui::ngui
    ngui::skia
    ngui::text
    ngui::svg
    unofficial::sqlite3::sqlite3)
target_compile_definitions(capitalbe_objects PUBLIC
  CAPITALBE_VERSION="${PROJECT_VERSION}")

# The target is named like the package; the file keeps the program's name.
add_executable(capitalbe capitalbe/capitalbe.cpp)
set_target_properties(capitalbe PROPERTIES OUTPUT_NAME CapitalBe)
target_link_libraries(capitalbe PRIVATE capitalbe_objects)
if(CAPITALBE_WITH_SDL3)
  target_link_libraries(capitalbe PRIVATE ngui::sdl3)
  target_compile_definitions(capitalbe PRIVATE CAPITALBE_WITH_SDL3=1)
endif()

# Beside the executable, where main() and Help look: the translations
# (data/locale/, compiled by tools/catkeys2po.py), the HTML documentation and
# Haiku's icons as SVG from NewGUI (for BIconUtils::GetSystemIcon()).
add_custom_command(TARGET capitalbe POST_BUILD
  COMMAND "${CMAKE_COMMAND}" -E copy_directory
    "${PROJECT_SOURCE_DIR}/data/locale" "$<TARGET_FILE_DIR:capitalbe>/locale"
  COMMAND "${CMAKE_COMMAND}" -E copy_directory
    "${PROJECT_SOURCE_DIR}/data/documentation" "$<TARGET_FILE_DIR:capitalbe>/documentation"
  COMMAND "${CMAKE_COMMAND}" -E copy_directory
    "${NewGUI_SOURCE_DIR}/data/icons/haiku/svg" "$<TARGET_FILE_DIR:capitalbe>/icons/haiku"
  VERBATIM)

# The same layout in the installation: the data next to the program.
install(TARGETS capitalbe)
install(DIRECTORY data/locale data/documentation
  DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY "${NewGUI_SOURCE_DIR}/data/icons/haiku/svg/"
  DESTINATION ${CMAKE_INSTALL_BINDIR}/icons/haiku)

# --- Unit tests -------------------------------------------------------------------
# Unit tests (*.test.cpp next to the code) use GoogleTest with NewGUI's test
# kit, which runs the toolkit headless (ngui::testkit_main).
if(BUILD_TESTING AND CAPITALBE_BUILD_TESTS)
  set(capitalbe_tests ON)
  include(GoogleTest)
else()
  set(capitalbe_tests OFF)
endif()

# capitalbe_add_unit_test(<source>): <source> is relative to this directory.
# capitalbe/Fixed.test.cpp -> target capitalbe.Fixed.test
function(capitalbe_add_unit_test source)
  if(NOT capitalbe_tests)
    return()
  endif()
  string(REGEX REPLACE "\\.cpp$" "" test_name "${source}")
  string(REPLACE "/" "." test_name "${test_name}")
  add_executable(${test_name} ${source})
  target_link_libraries(${test_name} PRIVATE capitalbe_objects ngui::testkit_main)
  # The tests are listed when they run, not after the build: the executable
  # need not start on the build machine (sanitizers, coverage).
  gtest_discover_tests(${test_name} DISCOVERY_MODE PRE_TEST)
endfunction()

capitalbe_add_unit_test(capitalbe/App.test.cpp)
capitalbe_add_unit_test(capitalbe/Category.test.cpp)
capitalbe_add_unit_test(capitalbe/Database.test.cpp)
capitalbe_add_unit_test(capitalbe/Fixed.test.cpp)
capitalbe_add_unit_test(capitalbe/Locale.test.cpp)
capitalbe_add_unit_test(capitalbe/TimeSupport.test.cpp)

# --- Fuzz targets -------------------------------------------------------------------
# A fuzz target (*.fuzz.cpp next to the code, like a unit test) defines its
# body with CAPITALBE_FUZZ_TARGET (fuzz/FuzzTarget.hpp) and checks the
# invariants of the code under test with CAPITALBE_FUZZ_CHECK (CONVENTION.md,
# section 9). fuzz/LibFuzzerMain.cpp turns it into libFuzzer's entry point
# LLVMFuzzerTestOneInput. It is built one of two ways:
# - regression, in every test run and with any compiler: linked with
#   fuzz/regression_main.cpp, it replays the empty input and its corpus
#   fuzz/corpus/<target>/;
# - with CAPITALBE_FUZZING (Clang, preset "fuzz"): a libFuzzer executable,
#   run by the nightly Fuzz workflow.
# capitalbe/Import.fuzz.cpp -> target capitalbe.Import.fuzz
function(capitalbe_add_fuzz_target source)
  string(REGEX REPLACE "\\.cpp$" "" name "${source}")
  string(REPLACE "/" "." name "${name}")
  if(CAPITALBE_FUZZING)
    add_executable(${name} ${source} fuzz/LibFuzzerMain.cpp)
    target_link_options(${name} PRIVATE -fsanitize=fuzzer)
  elseif(capitalbe_tests)
    add_executable(${name} ${source} fuzz/LibFuzzerMain.cpp fuzz/regression_main.cpp)
    add_test(NAME ${name} COMMAND ${name} ${PROJECT_SOURCE_DIR}/fuzz/corpus/${name})
  else()
    return()
  endif()
  target_link_libraries(${name} PRIVATE capitalbe_objects)
  target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/fuzz)
endfunction()

capitalbe_add_fuzz_target(capitalbe/Database.fuzz.cpp)
capitalbe_add_fuzz_target(capitalbe/Import.fuzz.cpp)
