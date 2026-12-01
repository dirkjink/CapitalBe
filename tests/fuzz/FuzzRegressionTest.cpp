/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 */
// Regression mode of the fuzz targets, part of every test run: each target
// becomes the test FuzzRegressionTest.<Name>, which runs the empty input and
// every checked-in input of tests/fuzz/corpus/<Name>/. Taken from NewGUI.
#include "FuzzTarget.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>


namespace {

class FuzzRegressionTest : public testing::Test {
public:
	FuzzRegressionTest(std::string name, capitalbe::test::FuzzFunction function)
		: fName(std::move(name)),
		  fFunction(function)
	{
	}

	void TestBody() override
	{
		fFunction({});

		const std::filesystem::path corpus
			= std::filesystem::path(CAPITALBE_FUZZ_CORPUS_DIR) / fName;
		if (!std::filesystem::is_directory(corpus))
			return;

		std::vector<std::filesystem::path> inputs;
		for (const auto& entry : std::filesystem::directory_iterator(corpus)) {
			if (entry.is_regular_file())
				inputs.push_back(entry.path());
		}
		std::ranges::sort(inputs);

		for (const auto& input : inputs) {
			SCOPED_TRACE(input.string());
			std::ifstream stream(input, std::ios::binary);
			const std::vector<std::uint8_t> data(
				(std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
			fFunction(data);
		}
	}

private:
	std::string fName;
	capitalbe::test::FuzzFunction fFunction;
};

}	// namespace


namespace capitalbe::test {

FuzzTargetRegistration::FuzzTargetRegistration(const char* name, FuzzFunction function)
{
	const std::string testName = name;
	testing::RegisterTest("FuzzRegressionTest", name, nullptr, nullptr, __FILE__, __LINE__,
		[testName, function]() -> testing::Test* {
			return new FuzzRegressionTest(testName, function);
		});
}


void
FuzzCheckFailed(const char* expression, const char* file, int line)
{
	ADD_FAILURE_AT(file, line) << "fuzz invariant failed: " << expression;
}

}	// namespace capitalbe::test
