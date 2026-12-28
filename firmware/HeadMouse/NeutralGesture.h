// SPDX-FileCopyrightText: 2026 Michał Maciak (pirAACi)
// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "Motion.h"
#include "TiltHold.h"

// Right tilt for 4 s, then a fixed 5 s positioning window. The final stable
// segment (at least 700 ms) is used; returning upright may involve movement.
class NeutralGesture {
 public:
  enum class Event { None, Started, Tick, Ready, Failed };
  Event update(float rightDegrees, const Sample& sample, bool stationary, uint32_t now, bool steady);
  void cancel();
  bool holding() const { return hold_.active(); }
  bool capturing() const { return capturing_; }
  uint32_t remaining(uint32_t now) const;
  const float* gravity() const { return mean_; }

 private:
  TiltHold hold_;
  bool capturing_ = false, waitNeutral_ = false;
  uint32_t since_ = 0, previous_ = 0, stableSince_ = 0, second_ = 0;
  uint16_t samples_ = 0;
  float mean_[3] = {};
};
