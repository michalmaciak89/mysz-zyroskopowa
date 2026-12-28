// SPDX-FileCopyrightText: 2026 Michał Maciak (pirAACi)
// SPDX-License-Identifier: MPL-2.0
#pragma once
#include <stdint.h>
struct Sample;

// Orientation relative to a neutral pose captured in this tracking session.
// Gravity constrains inclination. Heading remains relative (no magnetometer).
class HeadOrientation {
 public:
  void clear();
  void center(const float gravity[3]);
  void update(const Sample& sample, const float bias[3], uint32_t nowUs);
  bool ready() const { return ready_; }
  float angle(const float direction[3]) const;

 private:
  bool ready_ = false;
  uint32_t previous_ = 0;
  float q_[4] = {1, 0, 0, 0};  // current sensor frame -> neutral sensor frame
  float gravity_[3] = {};
};
