// SPDX-FileCopyrightText: 2026 Michał Maciak (pirAACi)
// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "Motion.h"

class Controls {
 public:
  void inhibit(uint32_t now, bool preservePause = false);
  void update(bool a, bool b, uint32_t now, uint16_t holdMs);
  bool armed() const { return armed_; }
  Mode mode() const { return mode_; }
  bool muted() const { return !armed_ || b_.raw || b_.stable || mode_ == Mode::Pause; }
  uint8_t buttons() const { return left_ ? 1 : 0; }
  bool hasEdge() const { return count_ != 0; }
  uint8_t nextEdge() const { return queue_[head_]; }
  void sentEdge();
  void releaseAutoPress();

 private:
  struct Contact {
    bool raw = false, stable = false;
    uint32_t changed = 0;
    bool sample(bool pressed, uint32_t now);
  } a_, b_;
  void enqueue(uint8_t mask);
  void changeMode(Mode mode);
  Mode mode_ = Mode::Pointer;
  bool armed_ = false, left_ = false, longAction_ = false, overflow_ = false;
  uint32_t openSince_ = 0, pressTime_ = 0;
  uint8_t queue_[12] = {}, head_ = 0, count_ = 0;
};
