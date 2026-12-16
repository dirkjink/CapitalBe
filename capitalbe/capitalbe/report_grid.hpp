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
  ReportGrid(const std::uint32_t& width, const std::uint32_t& height);

  const char* row_title(const std::int32_t& index);
  void set_row_title(const std::int32_t& index, const char* title);
  std::int32_t find_title(const char* title);

  Status value_at(const std::uint32_t& x, const std::uint32_t& y, Fixed& fixed);
  Status set_value(const std::uint32_t& x, const std::uint32_t& y,
                   const Fixed& fixed);

  void add_item(const std::int32_t& index = -1);
  void remove_item(const std::int32_t& index);
  [[nodiscard]] std::int32_t count_items() const {
    return static_cast<std::int32_t>(list_.size());
  }

  void make_empty();
  void sort();

  void print_to_stream();

  [[nodiscard]] std::uint32_t width() const { return width_; }
  [[nodiscard]] std::uint32_t height() const {
    return static_cast<std::uint32_t>(list_.size());
  }

 private:
  class GridRecord {
   public:
    GridRecord(const std::uint32_t& size, const char* title = nullptr);

    [[nodiscard]] const char* title() const { return title_.c_str(); }

    void set_title(const char* title) {
      title_ = title != nullptr ? title : "";
    }

    Status value_at(const std::uint32_t& index, Fixed& fixed);
    Status set_value(const std::uint32_t& index, const Fixed& fixed);

   private:
    std::vector<Fixed> list_;
    std::string title_;
  };

  static bool compare_gridrecord(const std::unique_ptr<GridRecord>& item1,
                                 const std::unique_ptr<GridRecord>& item2);

  [[nodiscard]] GridRecord* record_at(const std::int32_t& index) const;

  std::vector<std::unique_ptr<GridRecord>> list_;
  std::uint32_t width_;
};

}  // namespace capitalbe_app
