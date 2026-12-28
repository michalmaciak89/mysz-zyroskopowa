// SPDX-FileCopyrightText: 2026 Michał Maciak (pirAACi)
// SPDX-License-Identifier: MPL-2.0
#include "Controls.h"

bool Controls::Contact::sample(bool pressed, uint32_t now) {
  if (raw != pressed) {
    raw = pressed;
    changed = now;
  }
  if (stable == raw || now - changed < 15) return false;
  stable = raw;
  return true;
}

void Controls::inhibit(uint32_t now, bool preservePause) {
  armed_ = left_ = longAction_ = overflow_ = false;
  openSince_ = now;
  if (!preservePause || mode_ != Mode::Pause) mode_ = Mode::Pointer;
  head_ = count_ = 0;
  enqueue(0);
}

void Controls::enqueue(uint8_t mask) {
  if (count_ == sizeof(queue_)) {
    overflow_ = true;
    return;
  }
  queue_[(head_ + count_) % sizeof(queue_)] = mask;
  ++count_;
}

void Controls::sentEdge() {
  head_ = (head_ + 1) % sizeof(queue_);
  --count_;
}

void Controls::releaseAutoPress() {
  // The synthetic down has just reached BLE. Retry its up like a physical edge.
  enqueue(0);
}

void Controls::changeMode(Mode mode) {
  mode_ = mode;
  left_ = false;
  head_ = count_ = 0;
  enqueue(0);
}

void Controls::update(bool a, bool b, uint32_t now, uint16_t holdMs) {
  bool aEdge = a_.sample(a, now);
  bool bEdge = b_.sample(b, now);
  if (!armed_) {
    if (a || b || a_.stable || b_.stable || hasEdge()) openSince_ = now;
    else if (now - openSince_ >= 300) armed_ = true;
    return;
  }

  if (bEdge && b_.stable) {
    pressTime_ = now;
    longAction_ = left_;
    if (left_) changeMode(Mode::Pause);
  }
  if (b_.stable && !longAction_ && now - pressTime_ >= holdMs) {
    changeMode(mode_ == Mode::Pause ? Mode::Scroll : Mode::Pause);
    longAction_ = true;
  }
  if (bEdge && !b_.stable && !longAction_) {
    if (mode_ == Mode::Pointer) {
      enqueue(2);
      enqueue(0);
    } else {
      changeMode(Mode::Pointer);
    }
  }
  if (aEdge && mode_ == Mode::Pointer) {
    if (!a_.stable && left_) {
      left_ = false;
      enqueue(0);
    } else if (a_.stable && !b && !b_.stable && !bEdge) {
      left_ = true;
      enqueue(1);
    }
  }
  if (overflow_) inhibit(now);
}
