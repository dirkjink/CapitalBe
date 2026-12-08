/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 */
// Fuzz target of the QIF import (Import.cpp): QIF files come from banks
// and other programs, and the import writes what it reads into the ledger.
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/import.hpp>
#include <capitalbe/transaction_data.hpp>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <source_location>
#include <sstream>
#include <string>
#include <string_view>

namespace {

bool sBugReported = false;

void RecordBug(const char*) { sBugReported = true; }

// The account sections the import knows: it creates an account for each line
// that contains one of these once its carriage returns are removed (as the
// import does), and for no other.
int CountAccountHeaders(std::string_view text) {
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
void Check(bool invariant,
           std::source_location where = std::source_location::current()) {
  if (!invariant) {
    std::fprintf(stderr, "%s:%u: fuzz invariant failed\n", where.file_name(),
                 static_cast<unsigned>(where.line()));
    std::abort();
  }
}

}  // namespace

// libFuzzer's entry point; the name is fixed by libFuzzer.
// NOLINTNEXTLINE(readability-identifier-naming)
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data,
                                      std::size_t size) {
  // What is tested: the QIF import (ImportQIF()) with arbitrary bytes, into
  //   a new, empty ledger in memory.
  // Success criteria: the import makes no database call fail (ShowBug()
  //   is never reached); it creates at most one account per account header
  //   line ("!Type:Bank", "!Type:Cash", "!Type:CCard") of the input; every
  //   transaction the ledger reports as present can be read back. With the
  //   sanitizers of the libFuzzer build, no memory error and no undefined
  //   behavior on the way.
  // Why it matters: QIF files come from banks and other programs, not from
  //   CapitalBe; the import parses them line by line and writes what it
  //   reads into the user's ledger.
  SetBugHandler(&RecordBug);
  sBugReported = false;
  gDatabase.CreateFile(":memory:");

  const std::string text(reinterpret_cast<const char*>(data), size);
  std::istringstream stream(text);
  (void)ImportQIF(stream);
  Check(!sBugReported);

  Check(gDatabase.CountAccounts() <= CountAccountHeaders(text));

  const uint32 next = gDatabase.NextTransactionID();
  for (uint32 id = 0; id < next; id++) {
    if (!gDatabase.HasTransaction(id)) {
      continue;
    }
    TransactionData transaction;
    Check(gDatabase.GetTransaction(id, transaction));
  }

  gDatabase.CloseFile();
  SetBugHandler(nullptr);
  return 0;
}
