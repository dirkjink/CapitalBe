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

bool ImportQIF(const std::filesystem::path& path);
bool ImportQIF(std::istream& file);
bool ExportQIF(const std::filesystem::path& path);
