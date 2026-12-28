// SPDX-FileCopyrightText: 2026 Michał Maciak (pirAACi)
// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <stdint.h>
#include "TiltHold.h"

struct AutoSettings {
  uint16_t dwellMs = 900;
  uint16_t radius = 5;       // relative HID counts
  int16_t tiltDegrees = 20;  // sign selects the side of the gesture
  uint16_t holdMs = 1000;
  uint8_t sound = 1;
};

class AutoClick {
 public:
  bool paused() const { return paused_; }
  void select() { paused_ = false; interrupt(); }
  void interrupt();
  bool sampleTilt(float degrees, uint32_t now, const AutoSettings& settings, bool steady = true);
  void delivered(int8_t x, int8_t y, uint32_t now, uint16_t radius);
  bool due(uint32_t now, uint16_t dwellMs);
  void postpone(uint32_t now) { if (armed_) anchorTime_ = now; }

 private:
  enum class Tilt { NeedNeutral, Ready, Departed, Confirmed };
  void clearDwell();
  TiltHold hold_;
  Tilt tilt_ = Tilt::NeedNeutral;
  bool paused_ = false, armed_ = false;
  int dx_ = 0, dy_ = 0;
  uint32_t anchorTime_ = 0, previousSample_ = 0;
};
