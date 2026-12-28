// SPDX-FileCopyrightText: 2026 Michał Maciak (pirAACi)
// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "Motion.h"

struct Link {
  uint32_t generation;
  uint16_t handle;
  bool connected, ready;
};

bool startRadio(bool enableBattery, uint8_t batteryPercent);
Link currentLink();
bool sendMouse(const Link& link, const MouseReport& report);
bool sendStick(const Link& link, int8_t x, int8_t y);
bool takeBindingCommand(uint8_t packet[16], const Link& link);
void publishBindingStatus(const uint8_t packet[20]);
void publishBattery(uint8_t percent);
bool forgetHost();

// One bonded Windows companion controls a short-lived overlay lease.
// Wire format is documented in docs/overlay-bluetooth.md.
bool takeOverlayCommand(uint8_t packet[12], const Link& link);
void publishOverlayStatus(const uint8_t packet[20]);
bool takeConfigCommand(uint8_t packet[20], const Link& link);
void publishConfigReply(const uint8_t* packet, uint16_t length);
