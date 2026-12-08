/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#include <capitalbe/notifier.hpp>

#include <cstdio>
#include <string>

using namespace ngui;

void PrintNotification(const uint64& value, const BMessage* msg) {
  std::string action;
  if (value & WATCH_CREATE) {
    action += "WATCH_CREATE ";
  }

  if (value & WATCH_DELETE) {
    action += "WATCH_DELETE ";
  }

  if (value & WATCH_CHANGE) {
    action += "WATCH_CHANGE ";
  }

  if (value & WATCH_RENAME) {
    action += "WATCH_RENAME ";
  }

  if (value & WATCH_SELECT) {
    action += "WATCH_SELECT ";
  }

  std::string target;

  if (value & WATCH_ACCOUNT) {
    target += "WATCH_ACCOUNT ";
  }

  if (value & WATCH_TRANSACTION) {
    target += "WATCH_TRANSACTION ";
  }

  printf("Notify: %s : %s\n", action.c_str(), target.c_str());
  if (msg != NULL) {
    msg->PrintToStream();
  }
}

void Observer::Deliver(const uint64& value, const BMessage* msg) {
  if (!fTarget.IsValid()) {
    HandleNotify(value, msg);
    return;
  }

  BMessage notification(M_OBSERVER_NOTIFY);
  (void)notification.AddPointer("observer", this);
  (void)notification.AddUInt64("value", value);
  if (msg != NULL) {
    (void)notification.AddMessage("message", *msg);
  }
  (void)fTarget.SendMessage(notification);
}

bool Observer::DispatchNotification(const BMessage* message) {
  if (message == NULL || message->what != M_OBSERVER_NOTIFY) {
    return false;
  }

  auto observer = message->FindPointer("observer");
  if (!observer.has_value() || *observer != static_cast<const void*>(this)) {
    return false;
  }

  const uint64 value = message->GetUInt64("value", 0);
  if (auto inner = message->FindMessage("message"); inner.has_value()) {
    HandleNotify(value, &*inner);
  } else {
    HandleNotify(value, NULL);
  }
  return true;
}
