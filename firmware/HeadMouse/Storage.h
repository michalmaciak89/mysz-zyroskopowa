// SPDX-FileCopyrightText: 2026 Michał Maciak (pirAACi)
// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <stdint.h>
#include "Motion.h"
#include "AutoClick.h"
#include "Settings.h"

bool readRecord(const char* path, void* record, uint16_t size);
bool writeRecord(const char* path, const void* record, uint16_t size);
bool loadProfile(Profile& profile);
bool validProfile(const Profile& profile);
bool loadAutoSettings(AutoSettings& settings);
bool validSettings(const DeviceSettings& settings);
bool loadSettings(DeviceSettings& settings);
bool saveSettings(const DeviceSettings& settings);
