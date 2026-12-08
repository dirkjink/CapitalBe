/*
 * Copyright 2023 Nexus6 <nexus6.haiku@icloud.com>
 * All rights reserved. Distributed under the terms of the MIT license.
 * Parts are taken from the IconMenuItem class from Haiku (Tracker) under the
 * Open Tracker Licence
 * Copyright (c) 1991-2000, Be Incorporated. All rights reserved.
 *
 *  dospuntos (Johan Wagenheim)
 */

#include <capitalbe/icon_menu_item.hpp>

#include <ngui/ControlLook.h>
#include <ngui/Font.h>
#include <ngui/IconUtils.h>
#include <ngui/Menu.h>
#include <ngui/MenuField.h>
#include <ngui/MimeType.h>
#include <ngui/gfx/Canvas.h>

#include <algorithm>
#include <cmath>

using namespace ngui;

float ComposeIconSize(int32 size) {
  const float scale = std::max(1.0f, BFont::Plain().Size() / 12.0f);
  return ceilf(static_cast<float>(size) * scale);
}

// #include "IconCache.h"

IconMenuItem::IconMenuItem(const char* label, std::unique_ptr<BMessage> message,
                           const BBitmap* icon, int32 which)
    : BMenuItem(label != NULL ? label : "", std::move(message)),
      fDeviceIcon(nullptr),
      fHeightDelta(0),
      fWhich(which) {
  _SetIcon(icon);
}

IconMenuItem::IconMenuItem(const char* label, std::unique_ptr<BMessage> message,
                           const char* iconType, int32 which)
    : BMenuItem(label != NULL ? label : "", std::move(message)),
      fDeviceIcon(nullptr),
      fHeightDelta(0),
      fWhich(which) {
  _SetIconFromType(iconType);
}

IconMenuItem::IconMenuItem(std::unique_ptr<BMenu> submenu,
                           std::unique_ptr<BMessage> message,
                           const char* iconType, int32 which)
    : BMenuItem(std::move(submenu), std::move(message)),
      fDeviceIcon(nullptr),
      fHeightDelta(0),
      fWhich(which) {
  _SetIconFromType(iconType);
}

IconMenuItem::IconMenuItem(std::unique_ptr<BMenu> menu,
                           std::unique_ptr<BMessage> message,
                           const BBitmap* icon, int32 which)
    : BMenuItem(std::move(menu), std::move(message)),
      fDeviceIcon(nullptr),
      fHeightDelta(0),
      fWhich(which) {
  _SetIcon(icon);
}

IconMenuItem::~IconMenuItem() {}

void IconMenuItem::GetContentSize(float* width, float* height) {
  _inherited::GetContentSize(width, height);

  float iconHeight = ComposeIconSize(fWhich);
  if (fDeviceIcon != NULL) {
    iconHeight = fDeviceIcon->Bounds().Height();
  }

  fHeightDelta = iconHeight - *height;
  if (*height < iconHeight) {
    *height = iconHeight;
  }

  *width += 20;
}

void IconMenuItem::DrawContent(DrawContext& context) {
  // NewGUI port: the label is moved by translating the canvas (Haiku moved
  // the menu's pen)
  gfx::Point drawPoint{0, 0};
  if (fDeviceIcon != NULL) {
    drawPoint.x += fDeviceIcon->Bounds().Width() + 4.0f;
  }

  if (fHeightDelta > 0) {
    drawPoint.y += ceilf(fHeightDelta / 2);
  }

  context.canvas.Save();
  context.canvas.Translate(drawPoint.x, drawPoint.y);
  _inherited::DrawContent(context);
  context.canvas.Restore();

  gfx::Point where(ContentLocation());
  float deltaHeight = fHeightDelta < 0 ? -fHeightDelta : 0;
  where.y += ceilf(deltaHeight / 2);

  if (fDeviceIcon != NULL) {
    // Haiku: a disabled item's icon with the constant alpha 64
    const float alpha = IsEnabled() ? 1.0f : 64 / 255.0f;
    const gfx::Rect bounds = fDeviceIcon->Bounds();
    context.canvas.DrawImage(fDeviceIcon->Image(), bounds,
                             gfx::Rect::FromSize(where, bounds.Size()), alpha);
  }
}

void IconMenuItem::SetMarked(bool mark) {
  _inherited::SetMarked(mark);

  if (!mark) {
    return;
  }

  // we are marking the item

  BMenu* menu = Menu();
  if (menu == NULL) {
    return;
  }

  // we have a parent menu

  BMenu* _menu = menu;
  while ((_menu = _menu->Supermenu()) != NULL) {
    menu = _menu;
  }

  // went up the hierarchy to found the topmost menu

  if (menu == NULL || menu->Parent() == NULL) {
    return;
  }

  // our topmost menu has a parent

  if (dynamic_cast<BMenuField*>(menu->Parent()) == NULL) {
    return;
  }

  // our topmost menu's parent is a BMenuField

  BMenuItem* topLevelItem = menu->ItemAt((int32)0);

  if (topLevelItem == NULL) {
    return;
  }

  // our topmost menu has a menu item

  IconMenuItem* topLevelIconMenuItem =
      dynamic_cast<IconMenuItem*>(topLevelItem);
  if (topLevelIconMenuItem == NULL) {
    return;
  }

  // our topmost menu's item is an IconMenuItem

  // update the icon
  topLevelIconMenuItem->_SetIcon(fDeviceIcon.get());
  menu->Invalidate();
}

void IconMenuItem::_SetIcon(const BBitmap* icon) {
  if (icon != NULL) {
    const float size = ComposeIconSize(fWhich);
    fDeviceIcon = std::make_unique<BBitmap>(gfx::Rect{0, 0, size, size},
                                            icon->ColorSpace());
    (void)fDeviceIcon->ImportBits(*icon, gfx::Point{0, 0}, gfx::Point{0, 0},
                                  icon->Bounds().Size());
  } else {
    fDeviceIcon.reset();
  }
}

void IconMenuItem::_SetIconFromType(const char* iconType) {
  // Haiku: BMimeType::GetIcon() of the type, else of its supertype
  const float size = ComposeIconSize(fWhich);
  fDeviceIcon = std::make_unique<BBitmap>(gfx::Rect{0, 0, size, size},
                                          BColorSpace::RGBA32);
  if (iconType == NULL ||
      !BIconUtils::GetTypeIcon(BMimeType(iconType), fDeviceIcon.get())
           .has_value()) {
    fDeviceIcon.reset();
  }
}
