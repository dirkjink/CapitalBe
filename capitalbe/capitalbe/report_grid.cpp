/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#include <capitalbe/report_grid.hpp>

#include <capitalbe/fixed.hpp>
#include <capitalbe/port_support.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <format>
#include <iostream>
#include <memory>

namespace capitalbe_app {

ReportGrid::ReportGrid(const std::uint32_t& width, const std::uint32_t& height)
    : width_(width) {
  list_.reserve(20);
  for (std::uint32_t i = 0; i < height; i++) {
    add_item();
  }
}

// NewGUI port: BObjectList::ItemAt() returned NULL for an index out of range.
ReportGrid::GridRecord* ReportGrid::record_at(const std::int32_t& index) const {
  if (index < 0 || index >= count_items()) {
    return nullptr;
  }
  return list_[static_cast<size_t>(index)].get();
}

const char* ReportGrid::row_title(const std::int32_t& index) {
  ReportGrid::GridRecord* record = record_at(index);

  return ((record) != nullptr) ? record->title() : nullptr;
}

void ReportGrid::set_row_title(const std::int32_t& index, const char* title) {
  ReportGrid::GridRecord* record = record_at(index);

  if (record != nullptr) {
    record->set_title(title);
  }
}

std::int32_t ReportGrid::find_title(const char* title) {
  if ((title == nullptr) || list_.empty()) {
    return -1;
  }

  for (std::int32_t i = 0; i < count_items(); i++) {
    ReportGrid::GridRecord* record = list_[static_cast<size_t>(i)].get();
    if (strcmp(record->title(), title) == 0) {
      return i;
    }
  }
  return -1;
}

Status ReportGrid::value_at(const std::uint32_t& x, const std::uint32_t& y,
                            Fixed& fixed) {
  if (y >= static_cast<std::uint32_t>(list_.size()) || x >= width_) {
    return Status::error;
  }

  ReportGrid::GridRecord* record = list_[y].get();

  if (record == nullptr) {
    return Status::error;
  }

  return record->value_at(x, fixed);
}

Status ReportGrid::set_value(const std::uint32_t& x, const std::uint32_t& y,
                             const Fixed& fixed) {
  if (y >= static_cast<std::uint32_t>(list_.size()) || x >= width_) {
    return Status::error;
  }

  ReportGrid::GridRecord* record = list_[y].get();

  if (record == nullptr) {
    return Status::error;
  }

  return record->set_value(x, fixed);
}

bool ReportGrid::compare_gridrecord(
    const std::unique_ptr<ReportGrid::GridRecord>& item1,
    const std::unique_ptr<ReportGrid::GridRecord>& item2) {
  return strcmp(item1->title(), item2->title()) < 0;
}

void ReportGrid::add_item(const std::int32_t& index) {
  if (index < 0 || index > count_items()) {
    list_.push_back(std::make_unique<ReportGrid::GridRecord>(width_));
  } else {
    list_.insert(list_.begin() + index,
                 std::make_unique<ReportGrid::GridRecord>(width_));
  }
}

void ReportGrid::remove_item(const std::int32_t& index) {
  if (index >= 0 && index < count_items()) {
    list_.erase(list_.begin() + index);
  }
}

void ReportGrid::make_empty() { list_.clear(); }

void ReportGrid::sort() { std::ranges::stable_sort(list_, compare_gridrecord); }

void ReportGrid::print_to_stream() {
  if (count_items() == 0) {
    std::cout << "Grid is empty\n";
  } else {
    for (std::int32_t i = 0; i < count_items(); i++) {
      ReportGrid::GridRecord* item = list_[static_cast<size_t>(i)].get();

      std::cout << "Row " << i << ": " << item->title() << ' ';
      for (std::uint32_t j = 0; j < width_; j++) {
        Fixed f;
        item->value_at(j, f);
        std::cout << std::format("{:.2f} ", f.as_float());
      }
      std::cout << '\n';
    }
  }
  std::cout << '\n';
}

//------------------------------------------------------------------------------

ReportGrid::GridRecord::GridRecord(const std::uint32_t& size, const char* title)
    : list_(size), title_(title != nullptr ? title : "") {}

Status ReportGrid::GridRecord::value_at(const std::uint32_t& index,
                                        Fixed& fixed) {
  if (index >= list_.size()) {
    return Status::error;
  }

  fixed = list_[index];
  return Status::ok;
}

Status ReportGrid::GridRecord::set_value(const std::uint32_t& index,
                                         const Fixed& fixed) {
  if (index >= list_.size()) {
    return Status::error;
  }

  list_[index] = fixed;
  return Status::ok;
}

}  // namespace capitalbe_app
