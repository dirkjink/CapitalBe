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
#include <cstdio>
#include <cstring>
#include <format>
#include <iostream>
#include <memory>

namespace capitalbe_app {

ReportGrid::ReportGrid(const uint32& width, const uint32& height)
    : width_(width) {
  list_.reserve(20);
  for (uint32 i = 0; i < height; i++) {
    add_item();
  }
}

// NewGUI port: BObjectList::ItemAt() returned NULL for an index out of range.
ReportGrid::GridRecord* ReportGrid::record_at(const int32& index) const {
  if (index < 0 || index >= count_items()) {
    return nullptr;
  }
  return list_[static_cast<size_t>(index)].get();
}

const char* ReportGrid::row_title(const int32& index) {
  ReportGrid::GridRecord* record = record_at(index);

  return ((record) != nullptr) ? record->title() : nullptr;
}

void ReportGrid::set_row_title(const int32& index, const char* title) {
  ReportGrid::GridRecord* record = record_at(index);

  if (record != nullptr) {
    record->set_title(title);
  }
}

int32 ReportGrid::find_title(const char* title) {
  if ((title == nullptr) || list_.empty()) {
    return -1;
  }

  for (int32 i = 0; i < count_items(); i++) {
    ReportGrid::GridRecord* record = list_[static_cast<size_t>(i)].get();
    if (strcmp(record->title(), title) == 0) {
      return i;
    }
  }
  return -1;
}

Status ReportGrid::value_at(const uint32& x, const uint32& y, Fixed& fixed) {
  if (y >= static_cast<uint32>(list_.size()) || x >= width_) {
    return Status::error;
  }

  ReportGrid::GridRecord* record = list_[y].get();

  if (record == nullptr) {
    return Status::error;
  }

  return record->value_at(x, fixed);
}

Status ReportGrid::set_value(const uint32& x, const uint32& y,
                             const Fixed& fixed) {
  if (y >= static_cast<uint32>(list_.size()) || x >= width_) {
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

void ReportGrid::add_item(const int32& index) {
  if (index < 0 || index > count_items()) {
    list_.push_back(std::make_unique<ReportGrid::GridRecord>(width_));
  } else {
    list_.insert(list_.begin() + index,
                 std::make_unique<ReportGrid::GridRecord>(width_));
  }
}

void ReportGrid::remove_item(const int32& index) {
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
    for (int32 i = 0; i < count_items(); i++) {
      ReportGrid::GridRecord* item = list_[static_cast<size_t>(i)].get();

      std::cout << "Row " << i << ": " << item->title() << ' ';
      for (uint32 j = 0; j < width_; j++) {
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

ReportGrid::GridRecord::GridRecord(const uint32& size, const char* title)
    : list_(size), title_(title != nullptr ? title : "") {}

Status ReportGrid::GridRecord::value_at(const uint32& index, Fixed& fixed) {
  if (index >= list_.size()) {
    return Status::error;
  }

  fixed = list_[index];
  return Status::ok;
}

Status ReportGrid::GridRecord::set_value(const uint32& index,
                                         const Fixed& fixed) {
  if (index >= list_.size()) {
    return Status::error;
  }

  list_[index] = fixed;
  return Status::ok;
}

}  // namespace capitalbe_app
