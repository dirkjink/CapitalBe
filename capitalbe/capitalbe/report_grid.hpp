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

class ReportGrid {
 public:
  ReportGrid(const uint32& width, const uint32& height);
  ~ReportGrid();

  const char* RowTitle(const int32& index);
  void SetRowTitle(const int32& index, const char* title);
  int32 FindTitle(const char* title);

  status_t ValueAt(const uint32& x, const uint32& y, Fixed& fixed);
  status_t SetValue(const uint32& x, const uint32& y, const Fixed& fixed);

  void AddItem(const int32& index = -1);
  void RemoveItem(const int32& index);
  int32 CountItems() const { return static_cast<int32>(fList.size()); }

  void MakeEmpty();
  void Sort();

  void PrintToStream();

  uint32 Width() const { return fWidth; }
  uint32 Height() const { return (uint32)fList.size(); }

 private:
  class GridRecord {
   public:
    GridRecord(const uint32& size, const char* title = NULL);
    ~GridRecord();

    const char* Title() const { return fTitle.c_str(); }

    void SetTitle(const char* title) { fTitle = title != NULL ? title : ""; }

    status_t ValueAt(const uint32& index, Fixed& fixed);
    status_t SetValue(const uint32& index, const Fixed& fixed);

   private:
    std::vector<Fixed> fList;
    std::string fTitle;
  };

  static bool CompareGridrecord(const std::unique_ptr<GridRecord>& item1,
                                const std::unique_ptr<GridRecord>& item2);

  GridRecord* _RecordAt(const int32& index) const;

  std::vector<std::unique_ptr<GridRecord>> fList;
  uint32 fWidth;
};
