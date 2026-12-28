// SPDX-FileCopyrightText: 2026 Michał Maciak (pirAACi)
// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <math.h>
#include <stdint.h>

// Both gestures need a continuous, deliberate hold. A small hysteresis
// tolerates tremor, while a slow sweep must start a fresh interval.
class TiltHold {
 public:
  void reset() { active_ = false; }
  bool active() const { return active_; }

  bool update(float angle, bool steady, float threshold, uint16_t durationMs, uint32_t now) {
    if (!steady || !isfinite(angle) || angle < threshold * 0.90f) {
      reset();
      return false;
    }
    if (active_ && fabsf(angle - initial_) > 3.0f) reset();
    if (!active_) {
      if (angle < threshold) return false;
      active_ = true;
      initial_ = angle;
      since_ = now;
    }
    return now - since_ >= durationMs;
  }

 private:
  bool active_ = false;
  float initial_ = 0;
  uint32_t since_ = 0;
};
