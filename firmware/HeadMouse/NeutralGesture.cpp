// SPDX-FileCopyrightText: 2026 Michał Maciak (pirAACi)
// SPDX-License-Identifier: MPL-2.0
#include "NeutralGesture.h"
#include <math.h>

void NeutralGesture::cancel() {
  hold_.reset();
  capturing_ = false;
  waitNeutral_ = false;
  samples_ = 0;
  previous_ = 0;
}

uint32_t NeutralGesture::remaining(uint32_t now) const {
  return capturing_ && now - since_ < 5000 ? 5000 - (now - since_) : 0;
}

NeutralGesture::Event NeutralGesture::update(float angle, const Sample& s, bool stationary, uint32_t now, bool steady) {
  if (previous_ && now - previous_ > 50) {
    bool interrupted = capturing_;
    cancel();
    previous_ = now;
    if (interrupted) return Event::Failed;
  }
  previous_ = now;
  if (capturing_) {
    float g2 = 0, delta2 = 0;
    for (int i = 0; i < 3; ++i) {
      g2 += s.accel[i] * s.accel[i];
      float d = s.accel[i] - mean_[i];
      delta2 += d * d;
    }
    bool valid = stationary && isfinite(angle) && g2 >= 0.81f && g2 <= 1.21f;
    if (!valid || (samples_ && delta2 > 0.0025f)) samples_ = 0;
    if (valid) {
      if (!samples_) stableSince_ = now;
      ++samples_;
      for (int i = 0; i < 3; ++i) mean_[i] += (s.accel[i] - mean_[i]) / samples_;
    }
    uint32_t elapsed = now - since_;
    if (elapsed >= 5000) {
      bool ok = samples_ >= 30 && now - stableSince_ >= 700;
      capturing_ = false;
      waitNeutral_ = true;
      return ok ? Event::Ready : Event::Failed;
    }
    if (elapsed / 1000 != second_) {
      second_ = elapsed / 1000;
      return Event::Tick;
    }
    return Event::None;
  }
  if (waitNeutral_) {
    if (fabsf(angle) <= 3) waitNeutral_ = false;
    return Event::None;
  }
  if (!hold_.update(angle, steady, 20.0f, 4000, now)) return Event::None;
  hold_.reset();
  capturing_ = true;
  since_ = now;
  samples_ = 0;
  second_ = 0;
  return Event::Started;
}
