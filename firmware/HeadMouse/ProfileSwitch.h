// SPDX-FileCopyrightText: 2026 Michał Maciak (pirAACi)
// SPDX-License-Identifier: MPL-2.0
#pragma once
#include <stdint.h>

// Keep short presses between Windows polls and require release across ownership changes.
class ProfileSwitch {
 public:
  uint8_t taps = 0, holds = 0;
  bool down = false, held = false;
  void reset(bool pressed, uint32_t now) {
    raw_ = down = pressed; armed_ = !pressed; held = false; changed_ = now;
  }
  void update(bool pressed, uint32_t now, uint16_t threshold) {
    if (pressed != raw_) { raw_ = pressed; changed_ = now; }
    if (now - changed_ >= 20 && down != raw_) {
      down = raw_;
      if (down) start_ = changed_;
      else {
        if (armed_ && !held) {
          if (changed_ - start_ >= threshold) ++holds;
          else ++taps;
        }
        armed_ = true; held = false;
      }
    }
    if (armed_ && raw_ && down && !held && now - start_ >= threshold) { ++holds; held = true; }
  }
 private:
  bool raw_ = false, armed_ = false;
  uint32_t changed_ = 0, start_ = 0;
};
