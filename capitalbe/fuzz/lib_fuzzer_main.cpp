/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 */
// libFuzzer's entry point LLVMFuzzerTestOneInput for one fuzz target, built
// from the target file and this file (capitalbe_add_fuzz_target() in
// ../CMakeLists.txt): with libFuzzer in the fuzz build (CAPITALBE_FUZZING,
// Clang only), with regression_main.cpp in every test run. A broken
// invariant aborts, which is a finding there and a failed test here. Taken
// from NewGUI.
#include "fuzz_target.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <span>

namespace {

capitalbe::test::FuzzFunction sTarget = nullptr;

}  // namespace

namespace capitalbe::test {

FuzzTargetRegistration::FuzzTargetRegistration(const char* name,
                                               FuzzFunction function) {
  if (sTarget != nullptr) {
    std::fprintf(stderr, "fuzz target %s: only one target per executable\n",
                 name);
    std::abort();
  }
  sTarget = function;
}

void FuzzCheckFailed(const char* expression, const char* file, int line) {
  std::fprintf(stderr, "%s:%d: fuzz invariant failed: %s\n", file, line,
               expression);
  std::abort();
}

}  // namespace capitalbe::test

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data,
                                      std::size_t size) {
  sTarget(std::span<const std::uint8_t>(data, size));
  return 0;
}
