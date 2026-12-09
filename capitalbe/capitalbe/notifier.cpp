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

namespace capitalbe_app {

void print_notification(const uint64& value, const BMessage* msg) {
  std::string action;
  if ((value & WATCH_CREATE) != 0U) {
    action += "WATCH_CREATE ";
  }

  if ((value & WATCH_DELETE) != 0U) {
    action += "WATCH_DELETE ";
  }

  if ((value & WATCH_CHANGE) != 0U) {
    action += "WATCH_CHANGE ";
  }

  if ((value & WATCH_RENAME) != 0U) {
    action += "WATCH_RENAME ";
  }

  if ((value & WATCH_SELECT) != 0U) {
    action += "WATCH_SELECT ";
  }

  std::string target;

  if ((value & WATCH_ACCOUNT) != 0U) {
    target += "WATCH_ACCOUNT ";
  }

  if ((value & WATCH_TRANSACTION) != 0U) {
    target += "WATCH_TRANSACTION ";
  }

  printf("Notify: %s : %s\n", action.c_str(), target.c_str());
  if (msg != nullptr) {
    msg->PrintToStream();
  }
}

void Observer::deliver(const uint64& value, const BMessage* msg) {
  if (!target_.IsValid()) {
    handle_notify(value, msg);
    return;
  }

  BMessage notification(m_observer_notify);
  (void)notification.AddPointer("observer", this);
  (void)notification.AddUInt64("value", value);
  if (msg != nullptr) {
    (void)notification.AddMessage("message", *msg);
  }
  (void)target_.SendMessage(notification);
}

bool Observer::dispatch_notification(const BMessage* message) {
  if (message == nullptr || message->what != m_observer_notify) {
    return false;
  }

  auto observer = message->FindPointer("observer");
  if (!observer.has_value() || *observer != static_cast<const void*>(this)) {
    return false;
  }

  const uint64 value = message->GetUInt64("value", 0);
  if (auto inner = message->FindMessage("message"); inner.has_value()) {
    handle_notify(value, &*inner);
  } else {
    handle_notify(value, nullptr);
  }
  return true;
}

}  // namespace capitalbe_app
