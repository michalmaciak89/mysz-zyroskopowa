// SPDX-FileCopyrightText: 2026 Michał Maciak (pirAACi)
// SPDX-License-Identifier: MPL-2.0
#include "Motion.h"
#include "Settings.h"
#include <cstdlib>
#include <math.h>

namespace {
float dot(const float a[3], const float b[3]) {
  return a[0]*b[0] + a[1]*b[1] + a[2]*b[2];
}

void normalize(float v[3]) {
  float inv = 1.0f / sqrtf(dot(v, v));
  for (int i = 0; i < 3; ++i) v[i] *= inv;
}

void cross(const float a[3], const float b[3], float out[3]) {
  out[0] = a[1]*b[2] - a[2]*b[1];
  out[1] = a[2]*b[0] - a[0]*b[2];
  out[2] = a[0]*b[1] - a[1]*b[0];
}

int8_t counts(float value) {
  return static_cast<int8_t>(fmaxf(-127.0f, fminf(127.0f, value)));
}
}

void Motion::beginCalibration() {
  clearCamera();
  orientation_.clear();
  samples_ = 0;
  calibrated_ = false;
  reset();
}

void Motion::calibrate(const Sample& s, uint32_t now, const Profile& p) {
  float g2 = 0, w2 = 0, drift2 = 0;
  for (int i = 0; i < 3; ++i) {
    g2 += s.accel[i] * s.accel[i];
    w2 += s.gyro[i] * s.gyro[i];
    float d = s.accel[i] - gravity_[i];
    drift2 += d * d;
  }
  // Gate uncalibrated readings generously enough to estimate their bias.
  // Squared acceleration limits correspond to 0.90..1.10 g. Stationarity
  // still requires a stable gravity vector and low gyro variance below.
  if (!isfinite(g2) || !isfinite(w2) || g2 < 0.81f || g2 > 1.21f || w2 > 100.0f) {
    samples_ = 0;
    return;
  }
  if (now - lastCal_ > 50000 || drift2 > 0.0025f) samples_ = 0;
  lastCal_ = now;
  if (!samples_) {
    windowStart_ = now;
    for (int i = 0; i < 3; ++i) {
      gravity_[i] = s.accel[i];
      mean_[i] = varianceSum_[i] = neutral_[i] = 0;
    }
  }
  ++samples_;
  for (int i = 0; i < 3; ++i) {
    float delta = s.gyro[i] - mean_[i];
    mean_[i] += delta / samples_;
    varianceSum_[i] += delta * (s.gyro[i] - mean_[i]);
    // Keep gravity_ fixed for the drift gate. Use the whole accepted
    // calibration window as the new reference for both tilt and joystick.
    neutral_[i] += (s.accel[i] - neutral_[i]) / samples_;
  }
  if (samples_ < 120 || now - windowStart_ < 1500000) return;
  // Head-mounted sensors pick up small oscillations even while the wearer
  // holds a pose. Accept that jitter only if gravity stayed close to the
  // starting direction. Keep the low-noise path for a resting device.
  for (float sum : varianceSum_) {
    float variance = sum / (samples_ - 1);
    if (variance > 2.25f || (variance > 0.12f && drift2 > 0.000225f)) {
      samples_ = 0;
      return;
    }
  }
  for (int i = 0; i < 3; ++i) bias_[i] = mean_[i];
  calibrated_ = true;
  alignMount(p);
}

void Motion::reset() {
  previous_ = 0;
  for (float& value : filtered_) value = 0;
  for (float& value : remainder_) value = 0;
  for (bool& flag : moving_) flag = false;
}

float Motion::axisComponent(int axis, int component) const {
  return (axis < 0 ? -1.0f : 1.0f) * basis_[std::abs(axis)-1][component];
}

float Motion::angularRate(const Sample& s, int axis) const {
  float rate = 0;
  for (int i = 0; i < 3; ++i) rate += axisComponent(axis, i) * (s.gyro[i] - bias_[i]);
  return rate;
}

float Motion::headAngle(int axis) const {
  if (std::abs(axis) < 1 || std::abs(axis) > 3) return NAN;
  float angle = orientation_.angle(basis_[std::abs(axis)-1]);
  return axis < 0 ? -angle : angle;
}

bool Motion::detectsMotion(const Sample& s, const Profile& p) const {
  return fabsf(angularRate(s, p.axisX)) > p.deadZone
      || fabsf(angularRate(s, p.axisY)) > p.deadZone;
}

float Motion::tiltDegrees(const Sample& s, const Profile& p) const {
  if (!calibrated_) return NAN;
  int roll = 5 - std::abs(p.axisX) - std::abs(p.axisY); // 1+2+3, minus one for zero-based indexing
  int i = (roll + 1) % 3, j = (roll + 2) % 3;
  const float* a = s.accel;
  float g2 = dot(a, a);
  float ai = dot(a, basis_[i]), aj = dot(a, basis_[j]);
  float ni = dot(neutral_, basis_[i]), nj = dot(neutral_, basis_[j]);
  if (!isfinite(g2) || g2 < 0.75f || g2 > 1.25f || ai*ai + aj*aj < 0.16f
      || ni*ni + nj*nj < 0.16f) return NAN;
  return atan2f(ni*aj - nj*ai, ni*ai + nj*aj) * 57.29578f;
}

bool Motion::stationary(const Sample& s, float maxDps) const {
  if (!calibrated_) return false;
  float w2 = 0;
  for (int i = 0; i < 3; ++i) {
    float d = s.gyro[i] - bias_[i];
    w2 += d * d;
  }
  return w2 <= maxDps * maxDps;
}

bool Motion::setNeutral(const float g[3], const Profile& p) {
  float norm = 0;
  for (int i = 0; i < 3; ++i) { if (!isfinite(g[i])) return false; norm += g[i]*g[i]; }
  int roll = 5 - std::abs(p.axisX) - std::abs(p.axisY);
  int i = (roll + 1) % 3, j = (roll + 2) % 3;
  if (norm < 0.81f || norm > 1.21f) return false;
  if (!p.automaticAxes() && g[i]*g[i] + g[j]*g[j] < 0.16f) return false;
  for (int k = 0; k < 3; ++k) neutral_[k] = g[k];
  alignMount(p);
  return true;
}

void Motion::updateOrientation(const Sample& sample, uint32_t now) {
  if (calibrated_) orientation_.update(sample, bias_, now);
}

void Motion::alignMount(const Profile& p) {
  clearCamera();
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) basis_[i][j] = i == j ? 1.0f : 0.0f;

  if (p.automaticAxes()) {
    // At rest the accelerometer points up. Rotation about this axis is
    // yaw regardless of how far the mount is rolled around sensor X.
    float* forward = basis_[0];
    float* lateral = basis_[1];
    float* up = basis_[2];
    for (int i = 0; i < 3; ++i) up[i] = neutral_[i];
    normalize(up);
    if (fabsf(up[0]) < 0.95f) {
      cross(up, forward, lateral);
    } else {
      // When X is nearly vertical its horizontal projection is unreliable.
      // Project the known lateral direction onto the horizontal plane.
      for (int i = 0; i < 3; ++i) lateral[i] -= up[1] * up[i];
    }
    normalize(lateral);
    cross(lateral, up, forward);
  }
  // Leave the quaternion and bias in sensor coordinates. Project rates
  // and rotation vectors through this same fixed frame until recentered.
  orientation_.center(neutral_);
  reset();
}

void Motion::stopCamera() {
  strength_ = 0;
  still_ = centered_ = trimming_ = false;
  quietUs_ = 0;
}

void Motion::clearCamera() {
  stopCamera();
  cameraSeen_ = cameraTick_ = 0;
  assist_ = trim_[0] = trim_[1] = 0;
}

void Motion::cameraRest(uint32_t now, uint8_t strength, bool still, bool centered) {
  if (!strength || strength > 3) { stopCamera(); return; }
  if (!strength_ || now - cameraSeen_ > 350000u || !centered) quietUs_ = 0;
  cameraSeen_ = now;
  strength_ = strength;
  still_ = still;
  centered_ = still && centered;
}

void Motion::updateCamera(const Sample& s, uint32_t now, const Profile& p, bool joystick) {
  if (!strength_ && !cameraTick_) return;
  uint32_t elapsed = cameraTick_ ? now - cameraTick_ : 0;
  cameraTick_ = now;
  if (elapsed > 50000u || now - cameraSeen_ > 350000u) stopCamera();
  float dt = fminf(elapsed * 1e-6f, .05f);
  // A fast intentional turn always wins over a delayed camera frame.
  float target = still_ && !joystick && stationary(s, 3.5f) ? strength_ * .45f : 0;
  assist_ += fminf(1, dt / (target > assist_ ? .12f : .03f)) * (target - assist_);
  if (assist_ < .01f && !target) assist_ = 0;
  trimming_ = false;
  if (!joystick || !orientation_.ready()) {
    trim_[0] = trim_[1] = 0;
    quietUs_ = 0;
  } else if (!strength_) {
    // Let go gradually, without moving the neutral for the gamepad or JACK.
    for (float& offset : trim_) offset -= fmaxf(-dt * 3, fminf(dt * 3, offset));
  } else {
    float error[] = {pointerAngle(p, 0), pointerAngle(p, 1)};
    if (!centered_ || !stationary(s, 1.5f) || fabsf(error[0]) > 6 || fabsf(error[1]) > 6)
      quietUs_ = 0;
    else if (quietUs_ < 300000u) quietUs_ += elapsed;
    else {
      // Only learn the center where both sensors agree on a sustained rest.
      // No sign or scale assumption about camera angles away from neutral.
      float step = dt * (.25f * strength_);
      for (int i = 0; i < 2; ++i) {
        if (fabsf(error[i]) <= .15f) continue;
        float delta = fmaxf(-step, fminf(step, error[i]));
        trim_[i] = fmaxf(-6, fminf(6, trim_[i] + delta));
        trimming_ = true;
      }
    }
  }
  if (!strength_ && !assist_ && !trim_[0] && !trim_[1]) cameraTick_ = 0;
}

float Motion::pointerAngle(const Profile& p, uint8_t axis) const {
  return headAngle(axis ? p.axisY : p.axisX) - trim_[axis];
}

bool Motion::joystickDeflected(const Profile& p, const JoystickSettings& j) const {
  return !orientation_.ready() || axisFraction(pointerAngle(p, 0), 0, j) != 0
      || axisFraction(pointerAngle(p, 1), 1, j) != 0;
}

void Motion::useRanges(const uint8_t ranges[4]) {
  for (uint8_t i = 0; i < 4; ++i) ranges_[i] = ranges ? ranges[i] : 0;
}

float Motion::axisFraction(float angle, uint8_t axis, const JoystickSettings& j) const {
  if (!isfinite(angle)) return 0;
  uint8_t range = ranges_[axis * 2 + (angle >= 0 ? 1 : 0)];
  float limit = range ? range : j.fullDegrees;
  float dead = range ? fminf(j.deadDegrees, limit * .5f) : j.deadDegrees;
  return copysignf(fminf(1, fmaxf(0, (fabsf(angle) - dead) / (limit - dead))), angle);
}

void Motion::integrate(const Sample& s, uint32_t now, Mode mode, const Profile& p,
                       const ResponseSettings* response, const JoystickSettings* joystick) {
  uint8_t style = joystick ? joystick->movement : 0;
  if (mode != integratedMode_ || style != integratedStyle_) {
    reset();
    integratedMode_ = mode;
    integratedStyle_ = style;
  }
  uint32_t elapsed = now - previous_;
  if (!previous_ || elapsed > 50000 || mode == Mode::Pause) {
    reset();
    previous_ = now;
    return;
  }
  previous_ = now;
  float dt = elapsed * 1e-6f;
  float alpha = p.filterMs > 0 ? -expm1f(-dt * 1000 / p.filterMs) : 1;
  if (mode == Mode::Pointer && style == 1) {
    if (!orientation_.ready()) { reset(); return; }
    float velocity[2] = {};
    for (int i = 0; i < 2; ++i) {
      float angle = pointerAngle(p, i);
      if (axisFraction(angle, i, *joystick) == 0) {
        // Entering neutral stops immediately, including fractional and unsent
        // movement; smoothing must not leave a cursor-motion tail.
        filtered_[i] = remainder_[i] = 0;
        continue;
      }
      filtered_[i] += alpha * (angle - filtered_[i]);
      float deflection = fabsf(axisFraction(filtered_[i], i, *joystick));
      float direction = 1;
      if (response) direction = i == 0 ? (filtered_[i] < 0 ? response->left : response->right)
                                      : (filtered_[i] < 0 ? response->up : response->down);
      velocity[i] = copysignf(fminf(1, powf(deflection, joystick->curve) * direction), filtered_[i]);
    }
    float length = sqrtf(velocity[0]*velocity[0] + velocity[1]*velocity[1]);
    float speed = joystick->maxSpeed / fmaxf(1, length);
    for (int i = 0; i < 2; ++i)
      remainder_[i] = fmaxf(-254, fminf(254, remainder_[i] + velocity[i]*speed*dt));
    return;
  }
  for (int i = 0; i < 2; ++i) {
    float raw = angularRate(s, i == 0 ? p.axisX : p.axisY);
    filtered_[i] += alpha * (raw - filtered_[i]);
  }
  float acceleration = 1;
  if (response && mode == Mode::Pointer) {
    float speed = sqrtf(filtered_[0]*filtered_[0] + filtered_[1]*filtered_[1]);
    float t = fmaxf(0, fminf(1, (speed - response->accelStart) / (response->accelEnd - response->accelStart)));
    acceleration += (response->acceleration - 1) * t*t*(3 - 2*t);
  }
  float extra = 0;
  if (mode == Mode::Pointer && assist_ > 0) {
    float peak = fmaxf(fabsf(filtered_[0]), fabsf(filtered_[1]));
    extra = assist_ * fmaxf(0, fminf(1, (4 - peak) * .5f));
  }
  float dead = p.deadZone + extra;
  for (int i = mode == Mode::Scroll ? 1 : 0; i < 2; ++i) {
    float speed = fabsf(filtered_[i]);
    int channel = mode == Mode::Scroll ? 2 : i;
    float threshold = dead * (moving_[i] ? 0.7f : 1.0f);
    if (speed <= threshold) {
      // Drop the fractional tail but preserve whole unsent counts.
      if (dead > 0) remainder_[channel] = truncf(remainder_[channel]);
      moving_[i] = false;
      continue;
    }
    moving_[i] = true;
    float rate = copysignf(fmaxf(0, speed - 0.7f * dead), filtered_[i]);
    float gain = mode == Mode::Scroll ? -0.45f : (i == 0 ? p.gainX : p.gainY);
    if (response) {
      if (mode == Mode::Scroll) gain = -response->scrollGain;
      else {
        float direction = i == 0 ? (rate < 0 ? response->left : response->right)
                                 : (rate < 0 ? response->up : response->down);
        gain *= direction * acceleration;
      }
    }
    remainder_[channel] = fmaxf(-254, fminf(254, remainder_[channel] + rate * gain * dt));
  }
}

MouseReport Motion::pending(uint8_t buttons) const {
  return {buttons, counts(remainder_[0]), counts(remainder_[1]), counts(remainder_[2])};
}

void Motion::delivered(const MouseReport& r) {
  remainder_[0] -= r.x;
  remainder_[1] -= r.y;
  remainder_[2] -= r.wheel;
}
