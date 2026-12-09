/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 */
// Fuzz target of the QIF import (Import.cpp): QIF files come from banks
// and other programs, and the import writes what it reads into the ledger.
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/import.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/transaction_data.hpp>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <source_location>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>

namespace capitalbe_app {

namespace {

// Whether the code under test reported a bug (show_bug()).
bool& bug_reported() {
  static bool reported = false;
  return reported;
}

void record_bug(const char* /*unused*/) { bug_reported() = true; }

// The account sections the import knows: it creates an account for each line
// that contains one of these once its carriage returns are removed (as the
// import does), and for no other.
int count_account_headers(std::string_view text) {
  int count = 0;
  std::size_t start = 0;
  while (start <= text.size()) {
    const std::size_t end = text.find('\n', start);
    std::string line(text.substr(start, end == std::string_view::npos
                                            ? std::string_view::npos
                                            : end - start));
    std::erase(line, '\r');
    if (line.find("!Type:Bank") != std::string::npos ||
        line.find("!Type:Cash") != std::string::npos ||
        line.find("!Type:CCard") != std::string::npos) {
      count++;
    }
    if (end == std::string_view::npos) {
      break;
    }
    start = end + 1;
  }
  return count;
}

// Aborts on a broken invariant: a finding in the fuzz build, a failed test
// in the regression run.
void check(bool invariant,
           std::source_location where = std::source_location::current()) {
  if (!invariant) {
    std::cerr << where.file_name() << ':' << where.line()
              << ": fuzz invariant failed\n";
    std::abort();
  }
}

}  // namespace

}  // namespace capitalbe_app

using namespace capitalbe_app;

// libFuzzer's entry point; the name is fixed by libFuzzer.
// NOLINTNEXTLINE(readability-identifier-naming)
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data,
                                      std::size_t size) {
  // What is tested: the QIF import (import_qif()) with arbitrary bytes, into
  //   a new, empty ledger in memory.
  // Success criteria: the import makes no database call fail (show_bug()
  //   is never reached); it creates at most one account per account header
  //   line ("!Type:Bank", "!Type:Cash", "!Type:CCard") of the input; every
  //   transaction the ledger reports as present can be read back. With the
  //   sanitizers of the libFuzzer build, no memory error and no undefined
  //   behavior on the way.
  // Why it matters: QIF files come from banks and other programs, not from
  //   CapitalBe; the import parses them line by line and writes what it
  //   reads into the user's ledger.
  set_bug_handler(&record_bug);
  bug_reported() = false;
  database().create_file(":memory:");

  // libFuzzer's bytes, read as the text of a QIF file.
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  const std::string text(reinterpret_cast<const char*>(data), size);
  std::istringstream stream(text);
  std::ignore = import_qif(stream);
  check(!bug_reported());

  check(database().count_accounts() <= count_account_headers(text));

  const uint32 next = database().next_transaction_id();
  for (uint32 id = 0; id < next; id++) {
    if (!database().has_transaction(id)) {
      continue;
    }
    TransactionData transaction;
    check(database().get_transaction(id, transaction));
  }

  database().close_file();
  set_bug_handler(nullptr);
  return 0;
}
