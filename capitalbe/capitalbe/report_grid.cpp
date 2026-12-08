/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#include <capitalbe/report_grid.hpp>

#include <algorithm>
#include <cinttypes>
#include <cstring>

#include <stdio.h>

ReportGrid::ReportGrid(const uint32& width, const uint32& height)
    : fWidth(width) {
  fList.reserve(20);
  for (uint32 i = 0; i < height; i++) {
    AddItem();
  }
}

ReportGrid::~ReportGrid() {}

// NewGUI port: BObjectList::ItemAt() returned NULL for an index out of range.
ReportGrid::GridRecord* ReportGrid::_RecordAt(const int32& index) const {
  if (index < 0 || index >= CountItems()) {
    return NULL;
  }
  return fList[static_cast<size_t>(index)].get();
}

const char* ReportGrid::RowTitle(const int32& index) {
  ReportGrid::GridRecord* record = _RecordAt(index);

  return (record) ? record->Title() : NULL;
}

void ReportGrid::SetRowTitle(const int32& index, const char* title) {
  ReportGrid::GridRecord* record = _RecordAt(index);

  if (record) {
    record->SetTitle(title);
  }
}

int32 ReportGrid::FindTitle(const char* title) {
  if (!title || fList.empty()) {
    return -1;
  }

  for (int32 i = 0; i < CountItems(); i++) {
    ReportGrid::GridRecord* record = fList[static_cast<size_t>(i)].get();
    if (strcmp(record->Title(), title) == 0) {
      return i;
    }
  }
  return -1;
}

status_t ReportGrid::ValueAt(const uint32& x, const uint32& y, Fixed& fixed) {
  if (y >= (uint32)fList.size() || x >= fWidth) {
    return B_ERROR;
  }

  ReportGrid::GridRecord* record = fList[y].get();

  if (!record) {
    return B_ERROR;
  }

  return record->ValueAt(x, fixed);
}

status_t ReportGrid::SetValue(const uint32& x, const uint32& y,
                              const Fixed& fixed) {
  if (y >= (uint32)fList.size() || x >= fWidth) {
    return B_ERROR;
  }

  ReportGrid::GridRecord* record = fList[y].get();

  if (!record) {
    return B_ERROR;
  }

  return record->SetValue(x, fixed);
}

bool ReportGrid::CompareGridrecord(
    const std::unique_ptr<ReportGrid::GridRecord>& item1,
    const std::unique_ptr<ReportGrid::GridRecord>& item2) {
  return strcmp(item1->Title(), item2->Title()) < 0;
}

void ReportGrid::AddItem(const int32& index) {
  if (index < 0 || index > CountItems()) {
    fList.push_back(std::make_unique<ReportGrid::GridRecord>(fWidth));
  } else {
    fList.insert(fList.begin() + index,
                 std::make_unique<ReportGrid::GridRecord>(fWidth));
  }
}

void ReportGrid::RemoveItem(const int32& index) {
  if (index >= 0 && index < CountItems()) {
    fList.erase(fList.begin() + index);
  }
}

void ReportGrid::MakeEmpty() { fList.clear(); }

void ReportGrid::Sort() {
  std::stable_sort(fList.begin(), fList.end(), CompareGridrecord);
}

void ReportGrid::PrintToStream() {
  if (CountItems() == 0) {
    printf("Grid is empty\n");
  } else {
    for (int32 i = 0; i < CountItems(); i++) {
      ReportGrid::GridRecord* item = fList[static_cast<size_t>(i)].get();

      printf("Row %" PRId32 ": %s ", i, item->Title());
      for (uint32 j = 0; j < fWidth; j++) {
        Fixed f;
        item->ValueAt(j, f);
        printf("%.2f ", f.AsFloat());
      }
      printf("\n");
    }
  }
  printf("\n");
}

//------------------------------------------------------------------------------

ReportGrid::GridRecord::GridRecord(const uint32& size, const char* title)
    : fList(size), fTitle(title != NULL ? title : "") {}

ReportGrid::GridRecord::~GridRecord() {}

status_t ReportGrid::GridRecord::ValueAt(const uint32& index, Fixed& fixed) {
  if (index >= fList.size()) {
    return B_ERROR;
  }

  fixed = fList[index];
  return B_OK;
}

status_t ReportGrid::GridRecord::SetValue(const uint32& index,
                                          const Fixed& fixed) {
  if (index >= fList.size()) {
    return B_ERROR;
  }

  fList[index] = fixed;
  return B_OK;
}
