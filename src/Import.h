/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *	darkwyrm (Jon Yoder)
 */
#ifndef IMPORT_H
#define IMPORT_H

#include <filesystem>

bool ImportQIF(const std::filesystem::path& path);
bool ExportQIF(const std::filesystem::path& path);

#endif	// IMPORT_H
