// SPDX-FileCopyrightText: 2026 Michał Maciak (pirAACi)
// SPDX-License-Identifier: MPL-2.0
#include <InternalFileSystem.h>
#include <math.h>
#include "Storage.h"

using namespace Adafruit_LittleFS_Namespace;

bool readRecord(const char* path, void* record, uint16_t size) {
  File file(InternalFS);
  if (!file.open(path, FILE_O_READ)) return false;
  bool ok = file.size() == size && file.read(record, size) == size;
  file.close();
  return ok;
}

bool writeRecord(const char* path, const void* record, uint16_t size) {
  // Only the application task writes profile and owner records.
  const char* temp = "/head.tmp";
  if (InternalFS.exists(temp) && !InternalFS.remove(temp)) return false;
  File file(InternalFS);
  if (!file.open(temp, FILE_O_WRITE)) return false;
  bool ok = file.write(static_cast<const uint8_t*>(record), size) == size;
  file.flush();
  file.close();
  if (!ok || !file.open(temp, FILE_O_READ)) return false;
  const auto* bytes = static_cast<const uint8_t*>(record);
  ok = file.size() == size;
  for (uint16_t i = 0; ok && i < size; ++i) ok = file.read() == bytes[i];
  file.close();
  // LittleFS rename replaces the previous complete record atomically.
  return ok && InternalFS.rename(temp, path);
}

bool validProfile(const Profile& p) {
  int x = abs(p.axisX), y = abs(p.axisY);
  return x >= 1 && x <= 3 && y >= 1 && y <= 3 && x != y
      && p.gainX >= 1 && p.gainX <= 100 && p.gainY >= 1 && p.gainY <= 100
      && p.deadZone >= 0 && p.deadZone <= 10 && p.filterMs >= 0 && p.filterMs <= 100
      && p.holdMs >= 200 && p.holdMs <= 2000;
}

namespace {
struct SavedProfile {
  uint32_t version;
  Profile value;
};
const char* path = "/head.cfg";
}

bool loadProfile(Profile& profile) {
  SavedProfile saved;
  if (!readRecord(path, &saved, sizeof(saved)) || saved.version != 1 || !validProfile(saved.value)) return false;
  profile = saved.value;
  return true;
}

namespace {
struct SavedAuto { uint16_t version; AutoSettings value; };
const char* autoPath = "/head.auto";
bool validAuto(const AutoSettings& s) {
  return s.dwellMs >= 300 && s.dwellMs <= 3000 && s.radius >= 1 && s.radius <= 40
      && abs(s.tiltDegrees) >= 5 && abs(s.tiltDegrees) <= 30
      && s.holdMs >= 200 && s.holdMs <= 2000 && s.sound <= 1;
}
}

bool loadAutoSettings(AutoSettings& settings) {
  SavedAuto saved;
  if (!readRecord(autoPath, &saved, sizeof(saved)) || saved.version != 1 || !validAuto(saved.value)) return false;
  settings = saved.value;
  return true;
}

namespace {
struct SavedSettings { uint32_t version; DeviceSettings value; };
// The old layout must remain independent of DeviceSettings as it grows.
struct SettingsV2 { Profile profile; AutoSettings automatic; ResponseSettings response; };
struct SavedSettingsV2 { uint32_t version; SettingsV2 value; };
bool inRange(float value, float low, float high) { return isfinite(value) && value >= low && value <= high; }
}

bool validSettings(const DeviceSettings& s) {
  const ResponseSettings& r = s.response;
  const JoystickSettings& j = s.joystick;
  return validProfile(s.profile) && validAuto(s.automatic)
      && inRange(r.left, .1f, 4) && inRange(r.right, .1f, 4)
      && inRange(r.up, .1f, 4) && inRange(r.down, .1f, 4)
      && inRange(r.acceleration, 1, 4) && inRange(r.accelStart, 1, 30)
      && inRange(r.accelEnd, 5, 100) && r.accelEnd > r.accelStart
      && inRange(r.scrollGain, .05f, 3) && abs(r.rightTiltSign) == 1 && r.startupMode <= 2
      && j.movement <= 1 && inRange(j.deadDegrees, 1, 12) && inRange(j.fullDegrees, 5, 45)
      && j.fullDegrees >= j.deadDegrees + 1 && inRange(j.maxSpeed, 50, 3000) && inRange(j.curve, 1, 3);
}

bool loadSettings(DeviceSettings& settings) {
  SavedSettings saved;
  if (readRecord("/head.v3", &saved, sizeof(saved)) && saved.version == 3 && validSettings(saved.value)) {
    settings = saved.value;
    return true;
  }
  SavedSettingsV2 old;
  if (readRecord("/head.v2", &old, sizeof(old)) && old.version == 2) {
    DeviceSettings migrated;
    migrated.profile = old.value.profile;
    migrated.automatic = old.value.automatic;
    migrated.response = old.value.response;
    if (validSettings(migrated)) { settings = migrated; return true; }
  }
  // Keep v0.1 profiles when upgrading. The first explicit save migrates them.
  loadProfile(settings.profile);
  loadAutoSettings(settings.automatic);
  settings.automatic.tiltDegrees = abs(settings.automatic.tiltDegrees);
  return false;
}

bool saveSettings(const DeviceSettings& settings) {
  SavedSettings saved{};
  saved.version = 3;
  saved.value = settings;
  return validSettings(settings) && writeRecord("/head.v3", &saved, sizeof(saved));
}

