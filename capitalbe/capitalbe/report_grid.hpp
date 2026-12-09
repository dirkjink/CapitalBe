/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <capitalbe/fixed.hpp>
#include <capitalbe/port_support.hpp>

#include <memory>
#include <string>
#include <vector>

namespace capitalbe_app {

class ReportGrid {
 public:
  ReportGrid(const uint32& width, const uint32& height);
  ~ReportGrid();

  const char* row_title(const int32& index);
  void set_row_title(const int32& index, const char* title);
  int32 find_title(const char* title);

  Status value_at(const uint32& x, const uint32& y, Fixed& fixed);
  Status set_value(const uint32& x, const uint32& y, const Fixed& fixed);

  void add_item(const int32& index = -1);
  void remove_item(const int32& index);
  [[nodiscard]] int32 count_items() const {
    return static_cast<int32>(list_.size());
  }

  void make_empty();
  void sort();

  void print_to_stream();

  [[nodiscard]] uint32 width() const { return width_; }
  [[nodiscard]] uint32 height() const { return (uint32)list_.size(); }

 private:
  class GridRecord {
   public:
    GridRecord(const uint32& size, const char* title = nullptr);
    ~GridRecord();

    [[nodiscard]] const char* title() const { return title_.c_str(); }

    void set_title(const char* title) {
      title_ = title != nullptr ? title : "";
    }

    Status value_at(const uint32& index, Fixed& fixed);
    Status set_value(const uint32& index, const Fixed& fixed);

   private:
    std::vector<Fixed> list_;
    std::string title_;
  };

  static bool compare_gridrecord(const std::unique_ptr<GridRecord>& item1,
                                 const std::unique_ptr<GridRecord>& item2);

  [[nodiscard]] GridRecord* record_at(const int32& index) const;

  std::vector<std::unique_ptr<GridRecord>> list_;
  uint32 width_;
};

}  // namespace capitalbe_app
