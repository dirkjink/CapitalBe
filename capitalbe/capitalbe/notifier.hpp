/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *
 * NewGUI port: an observer that lives in a window (a view or the window
 * itself) names its handler with SetNotifyTarget(); Notify() then posts the
 * notification to that handler's looper instead of calling HandleNotify() on
 * the notifier's thread, which the original did after locking the observer's
 * window from outside. NewGUI's loopers belong to their thread (no
 * LockLooper()), so HandleNotify() now runs in the observer's own thread,
 * after the notifier has moved on. The handler passes the message to
 * Observer::DispatchNotification() in its MessageReceived().
 */
#pragma once

#include <capitalbe/port_support.hpp>

#include <ngui/Handler.h>
#include <ngui/Message.h>
#include <ngui/Messenger.h>

#include <mutex>
#include <vector>

#define WATCH_CREATE 0x1
#define WATCH_DELETE 0x2
#define WATCH_RENAME 0x4
#define WATCH_CHANGE 0x8
#define WATCH_SELECT 0x10
#define WATCH_REDRAW 0x20
#define WATCH_MASS_EDIT 0x40

#define WATCH_ACCOUNT 0x0000000100000000LL
#define WATCH_TRANSACTION 0x0000000200000000LL
#define WATCH_BUDGET 0x0000000400000000LL
#define WATCH_SCHED_TRANSACTION 0x0000000800000000LL
#define WATCH_LOCALE 0x0000001000000000LL

#define WATCH_EVENTS 0xFFFFFFFF00000000LL
#define WATCH_ACTIONS 0xFFFFFFFF
#define WATCH_ALL 0xFFFFFFFFFFFFFFFFLL

// The message a notification travels in to an observer with a target.
enum { M_OBSERVER_NOTIFY = 'obnt' };

void PrintNotification(const uint64& value, const ngui::BMessage* msg);

class Observer {
 public:
  Observer(const uint64& flags = WATCH_ALL) : fFlags(0), fEnabled(true) {
    AddWatch(flags);
  }

  virtual ~Observer() {}

  void AddWatch(const uint64& flags) { fFlags |= flags; }
  void RemoveWatch(const uint64& flags) { fFlags &= ~flags; }
  bool IsWatching(const uint64& flags) { return fFlags & flags; }

  // Implement this to do whatever you want it to.
  virtual void HandleNotify(const uint64& /*value*/,
                            const ngui::BMessage* /*msg*/) {}
  virtual void SetObserving(const bool& value) { fEnabled = value; }
  bool IsObserving() const { return fEnabled; }

  // Notifications go to \a handler's looper (on its thread or before it runs).
  void SetNotifyTarget(const ngui::BHandler* handler) {
    fTarget = ngui::BMessenger(handler);
  }
  const ngui::BMessenger& NotifyTarget() const { return fTarget; }

  // In the target's MessageReceived(): calls HandleNotify() if \a message
  // is a notification for this observer, and says whether it was one.
  bool DispatchNotification(const ngui::BMessage* message);

  // Called by Notifier::Notify(): directly, or posted to the target.
  void Deliver(const uint64& value, const ngui::BMessage* msg);

 private:
  uint64 fFlags;
  bool fEnabled;
  ngui::BMessenger fTarget;
};

class Notifier {
 public:
  Notifier() { fEnabled = true; }

  virtual ~Notifier() {}

  // If these methods are subclassed, please make sure that these versions
  // are also called.
  virtual void AddObserver(Observer* obs) {
    std::lock_guard lock(fObserverLock);
    fObserverList.push_back(obs);
  }
  virtual void RemoveObserver(Observer* obs) {
    std::lock_guard lock(fObserverLock);
    std::erase(fObserverList, obs);
  }
  bool HasObserver(Observer* obs) {
    std::lock_guard lock(fObserverLock);
    return std::find(fObserverList.begin(), fObserverList.end(), obs) !=
           fObserverList.end();
  }

  virtual void Notify(const uint64& value, const ngui::BMessage* msg = NULL) {
    if (!fEnabled) {
      return;
    }

    std::vector<Observer*> observers;
    {
      std::lock_guard lock(fObserverLock);
      observers = fObserverList;
    }

    for (Observer* obs : observers) {
      if (!obs) {
        continue;
      }

      if (obs->IsObserving() && obs->IsWatching(value)) {
        obs->Deliver(value, msg);
      }
    }
  }

  void SetNotify(const bool& value) { fEnabled = value; }
  bool IsNotifying() const { return fEnabled; }

 private:
  std::mutex fObserverLock;
  std::vector<Observer*> fObserverList;
  bool fEnabled;
};
