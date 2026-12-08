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
    capitalbe/account.cpp
    capitalbe/account_list_view.cpp
    capitalbe/account_settings_window.cpp
    capitalbe/app.cpp
    capitalbe/auto_text_control.cpp
    capitalbe/budget.cpp
    capitalbe/budget_report.cpp
    capitalbe/budget_window.cpp
    capitalbe/calendar_button.cpp
    capitalbe/calendar_menu_window.cpp
    capitalbe/calendar_view.cpp
    capitalbe/cash_flow_report.cpp
    capitalbe/category_box.cpp
    capitalbe/category_button.cpp
    capitalbe/category.cpp
    capitalbe/category_window.cpp
    capitalbe/check_view.cpp
    capitalbe/cpp_sqlite3.cpp
    capitalbe/currency_box.cpp
    capitalbe/database.cpp
    capitalbe/date_box.cpp
    capitalbe/filter_view.cpp
    capitalbe/fixed.cpp
    capitalbe/help.cpp
    capitalbe/icon_menu_item.cpp
    capitalbe/import.cpp
    capitalbe/locale.cpp
    capitalbe/main_window.cpp
    capitalbe/nav_text_box.cpp
    capitalbe/net_worth_report.cpp
    capitalbe/notifier.cpp
    capitalbe/num_box.cpp
    capitalbe/payee_box.cpp
    capitalbe/port_support.cpp
    capitalbe/preferences.cpp
    capitalbe/pref_window.cpp
    capitalbe/quick_tracker_item.cpp
    capitalbe/reconcile_item.cpp
    capitalbe/reconcile_window.cpp
    capitalbe/register_view.cpp
    capitalbe/report_grid.cpp
    capitalbe/report_window.cpp
    capitalbe/schedule_add_window.cpp
    capitalbe/scheduled_executor.cpp
    capitalbe/scheduled_trans_data.cpp
    capitalbe/scheduled_trans_item.cpp
    capitalbe/schedule_list_window.cpp
    capitalbe/split_item.cpp
    capitalbe/split_view.cpp
    capitalbe/split_view_filter.cpp
    capitalbe/sticky_draw_button.cpp
    capitalbe/time_support.cpp
    capitalbe/transaction.cpp
    capitalbe/transaction_data.cpp
    capitalbe/transaction_edit_window.cpp
    capitalbe/transaction_item.cpp
    capitalbe/transaction_layout.cpp
    capitalbe/transaction_report.cpp
    capitalbe/transaction_view.cpp
    capitalbe/transfer_window.cpp
  # Base dir is the package root, so the include path is <capitalbe/...>.
  # The program installs no headers.
  PUBLIC FILE_SET HEADERS
    BASE_DIRS ${PROJECT_SOURCE_DIR}
    FILES
      capitalbe/account.hpp
      capitalbe/account_list_view.hpp
      capitalbe/account_settings_window.hpp
      capitalbe/app.hpp
      capitalbe/auto_text_control.hpp
      capitalbe/budget.hpp
      capitalbe/budget_window.hpp
      capitalbe/build_options.hpp
      capitalbe/calendar_button.hpp
      capitalbe/calendar_menu_window.hpp
      capitalbe/calendar_view.hpp
      capitalbe/category_box.hpp
      capitalbe/category_button.hpp
      capitalbe/category.hpp
      capitalbe/category_window.hpp
      capitalbe/cb_locale.hpp
      capitalbe/check_view.hpp
      capitalbe/cpp_sqlite3.hpp
      capitalbe/currency_box.hpp
      capitalbe/database.hpp
      capitalbe/date_box.hpp
      capitalbe/filter_view.hpp
      capitalbe/fixed.hpp
      capitalbe/help.hpp
      capitalbe/icon_menu_item.hpp
      capitalbe/import.hpp
      capitalbe/main_window.hpp
      capitalbe/msg_defs.hpp
      capitalbe/nav_text_box.hpp
      capitalbe/notifier.hpp
      capitalbe/num_box.hpp
      capitalbe/payee_box.hpp
      capitalbe/port_support.hpp
      capitalbe/preferences.hpp
      capitalbe/pref_window.hpp
      capitalbe/quick_tracker_item.hpp
      capitalbe/reconcile_item.hpp
      capitalbe/reconcile_window.hpp
      capitalbe/register_view.hpp
      capitalbe/report_grid.hpp
      capitalbe/report_window.hpp
      capitalbe/schedule_add_window.hpp
      capitalbe/scheduled_executor.hpp
      capitalbe/scheduled_trans_data.hpp
      capitalbe/scheduled_trans_item.hpp
      capitalbe/schedule_list_window.hpp
      capitalbe/split_item.hpp
      capitalbe/split_view_filter.hpp
      capitalbe/split_view.hpp
      capitalbe/sticky_draw_button.hpp
      capitalbe/time_support.hpp
      capitalbe/transaction_data.hpp
      capitalbe/transaction_edit_window.hpp
      capitalbe/transaction.hpp
      capitalbe/transaction_item.hpp
      capitalbe/transaction_layout.hpp
      capitalbe/transaction_view.hpp
      capitalbe/transfer_window.hpp)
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
# capitalbe/fixed.test.cpp -> target capitalbe.fixed.test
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

capitalbe_add_unit_test(capitalbe/app.test.cpp)
capitalbe_add_unit_test(capitalbe/category.test.cpp)
capitalbe_add_unit_test(capitalbe/database.test.cpp)
capitalbe_add_unit_test(capitalbe/fixed.test.cpp)
capitalbe_add_unit_test(capitalbe/locale.test.cpp)
capitalbe_add_unit_test(capitalbe/time_support.test.cpp)

# --- Fuzz targets -------------------------------------------------------------------
# A fuzz target (*.fuzz.cpp next to the code, like a unit test) defines its
# body with CAPITALBE_FUZZ_TARGET (fuzz/fuzz_target.hpp) and checks the
# invariants of the code under test with CAPITALBE_FUZZ_CHECK (CONVENTION.md,
# section 9). fuzz/lib_fuzzer_main.cpp turns it into libFuzzer's entry point
# LLVMFuzzerTestOneInput. It is built one of two ways:
# - regression, in every test run and with any compiler: linked with
#   fuzz/regression_main.cpp, it replays the empty input and its corpus
#   fuzz/corpus/<target>/;
# - with CAPITALBE_FUZZING (Clang, preset "fuzz"): a libFuzzer executable,
#   run by the nightly Fuzz workflow.
# capitalbe/import.fuzz.cpp -> target capitalbe.import.fuzz
function(capitalbe_add_fuzz_target source)
  string(REGEX REPLACE "\\.cpp$" "" name "${source}")
  string(REPLACE "/" "." name "${name}")
  if(CAPITALBE_FUZZING)
    add_executable(${name} ${source} fuzz/lib_fuzzer_main.cpp)
    target_link_options(${name} PRIVATE -fsanitize=fuzzer)
  elseif(capitalbe_tests)
    add_executable(${name} ${source} fuzz/lib_fuzzer_main.cpp fuzz/regression_main.cpp)
    add_test(NAME ${name} COMMAND ${name} ${PROJECT_SOURCE_DIR}/fuzz/corpus/${name})
  else()
    return()
  endif()
  target_link_libraries(${name} PRIVATE capitalbe_objects)
  target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/fuzz)
endfunction()

capitalbe_add_fuzz_target(capitalbe/database.fuzz.cpp)
capitalbe_add_fuzz_target(capitalbe/import.fuzz.cpp)
