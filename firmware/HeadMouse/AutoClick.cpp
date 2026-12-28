// SPDX-FileCopyrightText: 2026 Michał Maciak (pirAACi)
// SPDX-License-Identifier: MPL-2.0
#include "AutoClick.h"
#include <math.h>

void AutoClick::clearDwell() {
  armed_ = false;
  dx_ = dy_ = 0;
}

void AutoClick::interrupt() {
  clearDwell();
  hold_.reset();
  tilt_ = Tilt::NeedNeutral;
}

bool AutoClick::sampleTilt(float degrees, uint32_t now, const AutoSettings& settings, bool steady) {
  if (now - previousSample_ > 50) interrupt();
  previousSample_ = now;
  if (!isfinite(degrees)) {
    interrupt();
    return false;
  }
  float limit = fabsf(float(settings.tiltDegrees));
  float angle = settings.tiltDegrees < 0 ? -degrees : degrees;
  bool neutral = fabsf(angle) <= limit * 0.30f;
  if (neutral) {
    bool toggle = tilt_ == Tilt::Confirmed;
    if (toggle) paused_ = !paused_;
    hold_.reset();
    tilt_ = Tilt::Ready;
    return toggle;
  }
  if (tilt_ == Tilt::NeedNeutral) return false;
  if (tilt_ == Tilt::Ready && angle >= limit * 0.45f) {
    clearDwell();
    tilt_ = Tilt::Departed;
  }
  if (tilt_ == Tilt::Departed && hold_.update(angle, steady, limit, settings.holdMs, now))
    tilt_ = Tilt::Confirmed;
  return false;
}

void AutoClick::delivered(int8_t x, int8_t y, uint32_t now, uint16_t radius) {
  if (tilt_ != Tilt::Ready || paused_) return;
  dx_ += x;
  dy_ += y;
  if (dx_ * dx_ + dy_ * dy_ <= int(radius) * radius) return;
  dx_ = dy_ = 0;
  armed_ = true;
  anchorTime_ = now;
}

bool AutoClick::due(uint32_t now, uint16_t dwellMs) {
  if (!armed_ || paused_ || tilt_ != Tilt::Ready || now - previousSample_ > 60
      || now - anchorTime_ < dwellMs) return false;
  clearDwell(); // new displacement required after each click
  return true;
}
