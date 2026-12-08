/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 */
// Fuzz targets (docs/newgui-port.md, section "Fuzzing"), taken from NewGUI's
// fuzz/FuzzTarget.hpp.
#ifndef FUZZ_TARGET_H
#define FUZZ_TARGET_H

#include <cstdint>
#include <span>


namespace capitalbe::test {

// The body of a fuzz target: receives one input and checks the invariants of
// the code under test with CAPITALBE_FUZZ_CHECK.
using FuzzFunction = void (*)(std::span<const std::uint8_t> data);

// Registers a fuzz target: LibFuzzerMain.cpp makes it the function behind
// libFuzzer's entry point LLVMFuzzerTestOneInput, which libFuzzer calls in
// the fuzz build and regression_main.cpp in every test run.
class FuzzTargetRegistration {
public:
	FuzzTargetRegistration(const char* name, FuzzFunction function);
};

// Reports a broken invariant: it aborts, which is a finding in the fuzz
// build and a failed test in the regression run.
void FuzzCheckFailed(const char* expression, const char* file, int line);

}  // namespace capitalbe::test


// Defines the fuzz target \a Name; the function body follows the macro. The
// target file is a <File>.fuzz.cpp next to the code under test.
#define CAPITALBE_FUZZ_TARGET(Name)                                                          \
	static void CapitalBeFuzz##Name(std::span<const std::uint8_t> data);                     \
	static const ::capitalbe::test::FuzzTargetRegistration kCapitalBeFuzzRegistration##Name( \
		#Name, &CapitalBeFuzz##Name);                                                        \
	static void CapitalBeFuzz##Name(std::span<const std::uint8_t> data)

// Checks an invariant inside a fuzz target.
#define CAPITALBE_FUZZ_CHECK(condition)                                         \
	do {                                                                        \
		if (!(condition))                                                       \
			::capitalbe::test::FuzzCheckFailed(#condition, __FILE__, __LINE__); \
	} while (false)

#endif	// FUZZ_TARGET_H
