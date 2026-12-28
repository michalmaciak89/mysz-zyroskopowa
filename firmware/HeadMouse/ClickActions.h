// SPDX-FileCopyrightText: 2026 Michał Maciak (pirAACi)
// SPDX-License-Identifier: MPL-2.0
#pragma once
#include "Motion.h"

class ClickActions {
 public:
  enum class Action { Left, Right, Double, Drag, Scroll, Pause };
  bool select(const char* name);
  const char* name() const;
  void cancel();
  void trigger();
  bool pending(uint32_t now, MouseReport& report) const;
  void delivered(uint32_t now);
  bool busy() const { return index_ < count_; }
  bool dragging() const { return held_ != 0; }
  uint8_t buttons() const { return held_; }
  bool scrolling() const { return scrollActive_; }
  bool paused() const { return action_ == Action::Pause; }
 private:
  Action action_ = Action::Left;
  bool scrollActive_ = false;
  uint8_t sequence_[4] = {}, count_ = 0, index_ = 0, held_ = 0;
  uint32_t last_ = 0;
};
