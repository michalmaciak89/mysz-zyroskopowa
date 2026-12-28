// SPDX-FileCopyrightText: 2026 Michał Maciak (pirAACi)
// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <stdint.h>
#include "HeadOrientation.h"

struct Sample {
  float gyro[3];   // degrees/second
  float accel[3];  // g
};

enum class Mode { Pointer, Pause, Scroll };
struct ResponseSettings;
struct JoystickSettings;

struct Profile {
  int8_t axisX = -3;  // signed, one-based gyro axis
  int8_t axisY = 2;
  float gainX = 16.0f;
  float gainY = 16.0f;
  float deadZone = 0.9f;
  float filterMs = 22.0f;
  uint16_t holdMs = 550;
  // The two wearing-side presets share a forward axis. Other profiles
  // explicitly select raw sensor axes and retain their manual mapping.
  bool automaticAxes() const { return axisX == -3 && (axisY == 2 || axisY == -2); }
};

struct MouseReport {
  uint8_t buttons;
  int8_t x, y, wheel;
};
static_assert(sizeof(MouseReport) == 4, "HID input report size");

class Motion {
 public:
  bool calibrated() const { return calibrated_; }
  uint16_t calibrationSamples() const { return samples_; }
  void beginCalibration();
  void calibrate(const Sample& sample, uint32_t nowUs, const Profile& profile = Profile());
  void reset();
  bool detectsMotion(const Sample& sample, const Profile& profile) const;
  float tiltDegrees(const Sample& sample, const Profile& profile) const;
  bool stationary(const Sample& sample, float maxDps = 1.5f) const;
  bool setNeutral(const float gravity[3], const Profile& profile);
  void updateOrientation(const Sample& sample, uint32_t nowUs);
  void centerJoystick(const Sample& sample) { clearCamera(); orientation_.center(sample.accel); reset(); }
  // The host sends evidence of rest, never a mouse displacement.
  void cameraRest(uint32_t nowUs, uint8_t strength, bool still, bool centered);
  void stopCamera();
  void updateCamera(const Sample& sample, uint32_t nowUs, const Profile& profile, bool joystick);
  float cameraTrim(uint8_t axis) const { return trim_[axis]; }
  bool cameraHelping() const { return assist_ > .08f || trimming_; }
  void useRanges(const uint8_t ranges[4]);
  float axisFraction(float angle, uint8_t axis, const JoystickSettings& joystick) const;
  bool joystickReady() const { return orientation_.ready(); }
  float headAngle(int axis) const;
  float axisComponent(int axis, int component) const;
  bool joystickDeflected(const Profile& profile, const JoystickSettings& settings) const;
  void integrate(const Sample& sample, uint32_t nowUs, Mode mode, const Profile& profile,
                 const ResponseSettings* response = nullptr, const JoystickSettings* joystick = nullptr);
  MouseReport pending(uint8_t buttons) const;
  void delivered(const MouseReport& report);

 private:
  void clearCamera();
  float pointerAngle(const Profile& profile, uint8_t axis) const;
  uint32_t cameraSeen_ = 0, cameraTick_ = 0, quietUs_ = 0;
  uint8_t strength_ = 0;
  bool still_ = false, centered_ = false, trimming_ = false;
  float assist_ = 0, trim_[2] = {};
  void alignMount(const Profile& profile);
  float angularRate(const Sample& sample, int axis) const;
  // Rows are the positive logical X, Y, Z axes in raw sensor coordinates.
  float basis_[3][3] = {{1,0,0}, {0,1,0}, {0,0,1}};
  bool calibrated_ = false;
  uint8_t ranges_[4] = {};
  HeadOrientation orientation_;
  Mode integratedMode_ = Mode::Pointer;
  uint8_t integratedStyle_ = 0;
  uint16_t samples_ = 0;
  uint32_t windowStart_ = 0, lastCal_ = 0, previous_ = 0;
  float mean_[3] = {}, varianceSum_[3] = {}, gravity_[3] = {}, bias_[3] = {};
  float neutral_[3] = {};
  float filtered_[2] = {}, remainder_[3] = {};
  bool moving_[2] = {};
};
