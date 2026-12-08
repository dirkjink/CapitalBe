/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  dospuntos (Johan Wagenheim)
 */
#include <capitalbe/category.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/database.hpp>

#include <algorithm>

#include <stdio.h>
#include <stdlib.h>

Category::Category(const char* string, const Fixed& fixed, const char* memo) {
  if (string) {
    fList.push_back(std::make_unique<CatItem>(string, fixed, memo));
  }
}

Category::Category(const Category& from) {
  for (int32 i = 0; i < from.CountItems(); i++) {
    CatItem* item = from._ItemAt(i);
    if (item) {
      fList.push_back(std::make_unique<CatItem>(*item));
    }
  }
}

Category::~Category() {}

// BObjectList::ItemAt(): NULL outside the list.
Category::CatItem* Category::_ItemAt(const int32& index) const {
  if (index < 0 || index >= CountItems()) {
    return NULL;
  }
  return fList[static_cast<size_t>(index)].get();
}

void Category::SetNameAt(const int32& index, const char* string) {
  CatItem* item = _ItemAt(index);

  if (item) {
    item->string = string != NULL ? string : "";
  }
}

void Category::SetAmountAt(const int32& index, const Fixed& fixed) {
  CatItem* item = _ItemAt(index);

  if (item) {
    item->amount = fixed;
  }
}

void Category::SetMemoAt(const int32& index, const char* string) {
  CatItem* item = _ItemAt(index);

  if (item) {
    item->memo = string != NULL ? string : "";
  }
}

const char* Category::NameAt(const int32& index) const {
  CatItem* item = _ItemAt(index);

  return item ? item->string.c_str() : NULL;
}

Fixed Category::AmountAt(const int32& index) const {
  CatItem* item = _ItemAt(index);

  return item ? item->amount : Fixed(0);
}

const char* Category::MemoAt(const int32& index) const {
  CatItem* item = _ItemAt(index);

  return item ? item->memo.c_str() : NULL;
}

bool Category::AddItem(const char* name, const Fixed& amount,
                       const char* memo) {
  if (!name) {
    return false;
  }

  CatItem* item = _ItemAt(0);
  if (item) {
    if (CountChars(item->string) == 0) {
      fList.erase(fList.begin());
    }
  }
  fList.push_back(std::make_unique<CatItem>(name, amount, memo));

  return true;
}

bool Category::HasItem(const char* name) {
  // Prevent duplicates
  if (!name) {
    return false;
  }

  for (int32 i = 0; i < CountItems(); i++) {
    CatItem* data = _ItemAt(i);
    if (data->string == name) {
      return true;
    }
  }
  return false;
}

bool Category::RemoveItem(const char* name) {
  if (!name) {
    return false;
  }

  // Find item and remove
  for (int32 i = 0; i < CountItems(); i++) {
    CatItem* data = _ItemAt(i);
    if (data->string == name) {
      // owns item, so it does the delete
      fList.erase(fList.begin() + i);
      break;
    }
  }
  return true;
}

bool Category::RemoveItem(const int32& index) {
  if (index < 0 || index >= CountItems()) {
    return false;
  }

  fList.erase(fList.begin() + index);
  return true;
}

void Category::Flatten(std::string& out) {
  std::string str("\t\t<Category>\n");

  for (int32 i = 0; i < CountItems(); i++) {
    CatItem* data = _ItemAt(i);
    std::string temp(data->string);
    IllegalCharsToEntities(&temp);
    str += "\t\t\t<CategoryEntry Name=\"" + temp + "\" Amount=\"" +
           std::to_string(data->amount.AsFixed()) + "\" />\n";
  }

  str += "\t\t</Category>\n";
  out += str;
}

void Category::PrintToStream() const {
  std::string str("<CAT>  ");

  for (int32 i = 0; i < CountItems(); i++) {
    CatItem* data = _ItemAt(i);
    str += data->string + "  " + std::to_string(data->amount.AsFixed());
    if (i == CountItems() - 1) {
      str += "  ";
    } else {
      str += "|";
    }
  }
  str += "</CAT>";
  printf("%s", str.c_str());
}

Category& Category::operator=(const Category& from) {
  if (this == &from) {
    return *this;
  }

  fList.clear();

  for (int32 i = 0; i < from.CountItems(); i++) {
    CatItem* item = from._ItemAt(i);
    fList.push_back(std::make_unique<CatItem>(
        item->string.c_str(), item->amount, item->memo.c_str()));
  }
  return *this;
}

void Category::MakeEmpty() { fList.clear(); }

void Category::Sort() {
  std::stable_sort(fList.begin(), fList.end(),
                   [](const std::unique_ptr<CatItem>& item1,
                      const std::unique_ptr<CatItem>& item2) {
                     return CompareCatItem(item1.get(), item2.get()) < 0;
                   });
}

int Category::CompareCatItem(const CatItem* item1, const CatItem* item2) {
  if (!item1) {
    if (item2) {
      return 1;
    } else {
      return 0;
    }
  } else if (!item2) {
    if (item1) {
      return -1;
    } else {
      return 0;
    }
  }

  return item1->string.compare(item2->string);
}
