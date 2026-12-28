// SPDX-FileCopyrightText: 2026 Michał Maciak (pirAACi)
// SPDX-License-Identifier: MPL-2.0
#include "ClickActions.h"
#include <string.h>

void ClickActions::cancel() { action_ = Action::Left; held_ = count_ = index_ = 0; scrollActive_ = false; }

static const char* const actionNames[] = {"left", "right", "double", "drag", "scroll", "pause"};

const char* ClickActions::name() const {
  return actionNames[static_cast<unsigned>(action_)];
}

bool ClickActions::select(const char* name) {
  for (unsigned i = 0; i < sizeof(actionNames) / sizeof(actionNames[0]); ++i) {
    if (!strcmp(name, actionNames[i])) {
      cancel();
      action_ = static_cast<Action>(i);
      return true;
    }
  }
  return false;
}

void ClickActions::trigger() {
  if (busy() || scrolling() || paused()) return;
  // Move away from the palette and dwell on the target before scrolling.
  // A left tilt exits scrolling while the cursor remains stationary.
  if (action_ == Action::Scroll) { scrollActive_ = true; return; }
  index_ = 0;
  if (action_ == Action::Drag) {
    count_ = 1;
    sequence_[0] = held_ ? 0 : 1;
    if (held_) action_ = Action::Left;
  } else {
    sequence_[0] = action_ == Action::Right ? 2 : 1;
    sequence_[1] = 0;
    sequence_[2] = 1;
    sequence_[3] = 0;
    count_ = action_ == Action::Double ? 4 : 2;
    action_ = Action::Left; // right/double are one-shot actions
  }
}

bool ClickActions::pending(uint32_t now, MouseReport& report) const {
  if (!busy()) return false;
  uint32_t delay = index_ && sequence_[index_ - 1] ? 40 : 120;
  if (index_ && now - last_ < delay) return false;
  report = {sequence_[index_], 0, 0, 0};
  return true;
}

void ClickActions::delivered(uint32_t now) {
  held_ = sequence_[index_++];
  last_ = now;
}
