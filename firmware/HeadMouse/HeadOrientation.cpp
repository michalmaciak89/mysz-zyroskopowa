// SPDX-FileCopyrightText: 2026 Michał Maciak (pirAACi)
// SPDX-License-Identifier: MPL-2.0
#include "HeadOrientation.h"
#include "Motion.h"
#include <math.h>
#include <stdlib.h>

void HeadOrientation::clear() { ready_ = false; previous_ = 0; }

void HeadOrientation::center(const float gravity[3]) {
  float norm = sqrtf(gravity[0]*gravity[0] + gravity[1]*gravity[1] + gravity[2]*gravity[2]);
  if (!isfinite(norm) || norm < .5f) { clear(); return; }
  for (int i = 0; i < 3; ++i) gravity_[i] = gravity[i] / norm;
  q_[0] = 1;
  q_[1] = q_[2] = q_[3] = 0;
  previous_ = 0;
  ready_ = true;
}

void HeadOrientation::update(const Sample& s, const float bias[3], uint32_t now) {
  if (!ready_) return;
  if (!previous_) { previous_ = now; return; }
  uint32_t elapsed = now - previous_;
  previous_ = now;
  // Missing rotation samples cannot be reconstructed from gravity, especially
  // yaw. Require a new neutral pose rather than retaining a misleading angle.
  if (elapsed > 50000) { clear(); return; }
  float dt = elapsed * 1e-6f;
  float omega[3];
  for (int i = 0; i < 3; ++i) {
    if (!isfinite(s.gyro[i]) || !isfinite(s.accel[i])) { clear(); return; }
    omega[i] = (s.gyro[i] - bias[i]) * .01745329252f;
  }
  const float w = q_[0], x = q_[1], y = q_[2], z = q_[3];
  float norm2 = s.accel[0]*s.accel[0] + s.accel[1]*s.accel[1] + s.accel[2]*s.accel[2];
  if (norm2 >= .81f && norm2 <= 1.21f) {
    float inv = 1 / sqrtf(norm2);
    float a[3] = {s.accel[0]*inv, s.accel[1]*inv, s.accel[2]*inv};
    // R(q)^T maps neutral gravity into the current sensor frame.
    float predicted[3] = {
      (1-2*(y*y+z*z))*gravity_[0] + 2*(x*y+w*z)*gravity_[1] + 2*(x*z-w*y)*gravity_[2],
      2*(x*y-w*z)*gravity_[0] + (1-2*(x*x+z*z))*gravity_[1] + 2*(y*z+w*x)*gravity_[2],
      2*(x*z+w*y)*gravity_[0] + 2*(y*z-w*x)*gravity_[1] + (1-2*(x*x+y*y))*gravity_[2]
    };
    float error[3] = {a[1]*predicted[2]-a[2]*predicted[1],
                      a[2]*predicted[0]-a[0]*predicted[2],
                      a[0]*predicted[1]-a[1]*predicted[0]};
    // Proportional gravity feedback corrects inclination, never the neutral
    // reference. A held deflection must not gradually turn into zero input.
    for (int i = 0; i < 3; ++i) omega[i] += 1.5f * error[i];
  }
  float halfDt = .5f * dt;
  q_[0] += (-x*omega[0]-y*omega[1]-z*omega[2])*halfDt;
  q_[1] += ( w*omega[0]+y*omega[2]-z*omega[1])*halfDt;
  q_[2] += ( w*omega[1]-x*omega[2]+z*omega[0])*halfDt;
  q_[3] += ( w*omega[2]+x*omega[1]-y*omega[0])*halfDt;
  float norm = sqrtf(q_[0]*q_[0]+q_[1]*q_[1]+q_[2]*q_[2]+q_[3]*q_[3]);
  if (!isfinite(norm) || norm < .5f) { clear(); return; }
  for (float& value : q_) value /= norm;
}

float HeadOrientation::angle(const float direction[3]) const {
  if (!ready_) return NAN;
  float length = sqrtf(q_[1]*q_[1] + q_[2]*q_[2] + q_[3]*q_[3]);
  if (length < 1e-7f) return 0;
  // Rotation-vector components avoid Euler singularities at combined tilts.
  float projection = q_[1]*direction[0] + q_[2]*direction[1] + q_[3]*direction[2];
  if (q_[0] < 0) projection = -projection;
  return projection * (2 * atan2f(length, fabsf(q_[0])) / length) * 57.2957795f;
}
