/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <filesystem>
#include <istream>

namespace capitalbe_app {

bool import_qif(const std::filesystem::path& path);
bool import_qif(std::istream& file);
bool export_qif(const std::filesystem::path& path);

}  // namespace capitalbe_app
