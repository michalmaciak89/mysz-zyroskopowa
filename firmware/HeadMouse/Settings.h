// SPDX-FileCopyrightText: 2026 Michał Maciak (pirAACi)
// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "Motion.h"
#include "AutoClick.h"

enum ClickPolicy : uint8_t { DetectJacks = 0, ForceJack = 1, ForceAuto = 2 };

struct ResponseSettings {
  float left = 1, right = 1, up = 1, down = 1;
  float acceleration = 1;  // maximum gain multiplier; 1 disables acceleration
  float accelStart = 3, accelEnd = 30;  // degrees/second
  float scrollGain = 0.45f;
  int8_t rightTiltSign = 1;
  uint8_t startupMode = DetectJacks;
};

struct JoystickSettings {
  uint8_t movement = 0; // 0: relative motion, 1: deflection controls speed
  float deadDegrees = 3;
  float fullDegrees = 20;
  float maxSpeed = 800;  // HID counts/second, including diagonal movement
  float curve = 1.5f;
};

struct DeviceSettings {
  Profile profile;
  AutoSettings automatic;
  ResponseSettings response;
  JoystickSettings joystick;
};
