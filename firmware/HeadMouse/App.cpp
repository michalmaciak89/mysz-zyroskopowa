// SPDX-FileCopyrightText: 2026 Michał Maciak (pirAACi)
// SPDX-License-Identifier: MPL-2.0
#include <Arduino.h>
#include <Adafruit_TinyUSB.h>
#include <bluefruit.h>
#include <rtos.h>
#include <stdlib.h>
#include "App.h"
#include "AutoClick.h"
#include "Buzzer.h"
#include "Controls.h"
#include "Imu.h"
#include "Radio.h"
#include "Storage.h"
#include "NeutralGesture.h"
#include "ClickActions.h"
#include "ProfileSwitch.h"

#if !defined(TARGET_SEEED_XIAO_NRF52840_SENSE) || !defined(HEAD_MOUSE_SAFE_VBAT_STARTUP)
#error "Build for standard XIAO nRF52840 Sense using firmware/build.ps1"
#endif

namespace {
DeviceSettings settings;
Profile& profile = settings.profile;
AutoSettings& autoSettings = settings.automatic;
ResponseSettings& response = settings.response;
Motion motion;
Sample latestSample{};
Controls controls;
AutoClick autoClick;
NeutralGesture neutralGesture;
ClickActions actions;
bool paletteActive = false, paletteInside = false, settingsDirty = false;
uint32_t paletteSeen = 0, neutralResultAt = 0;
const char* neutralResult = "idle";
constexpr uint8_t JackA = 1, JackB = 2;
bool autoSelected = false;
uint8_t clickPolicy = DetectJacks, jacksRaw = 0, jacksStable = 0;
uint32_t jacksChanged = 0;
Link previousLink{};
TaskHandle_t loopTask;
bool radioOk = false, imuOn = false, imuIdle = false, imuFault = false;
bool locked = false, enabled = false, batteryEnabled = false;
bool forgetPending = false, usbLock = false;
bool temporaryUsbLock = false;
uint32_t usbLockStarted = 0;
uint32_t imuStarted = 0, lastSample = 0, lastAttempt = 0, lastActivity = 0;
uint32_t lastReport = 0, lastBattery = 0, lastConnected = 0, blockedSince = 0;
uint16_t batteryMv = 0;
int batteryLevel = 0;
constexpr uint8_t ChargeStatusPin = 23;  // XIAO Sense P0.17, active-low CHG
enum class PowerSource : uint8_t { Battery, Usb, Charging };
PowerSource powerSource = PowerSource::Usb;
bool batteryObserved = false;
char command[384];
size_t commandLength = 0;
uint32_t commandReceived = 0;
bool discardLine = false;
bool overlayActive = false, overlayFrozen = false;
bool panelScan = false, scanReleased = false;
uint8_t scanRaw = 0, scanStable = 0;
uint32_t scanChanged = 0;
uint16_t scanPressA = 0, scanPressB = 0;
uint32_t overlaySession = 0, overlaySeen = 0, overlayActivity = 0;
uint16_t overlaySequence = 0;
uint8_t overlayResult = 0;
int8_t overlayWheel = 0;
enum BindingFlags : uint8_t { BindActive=1, BindA=2, BindB=4, HoldScroll=8, Stick=16, Monitor=32, Center=64 };
uint8_t bindingMode = 0;
uint32_t bindingSession = 0, bindingSeen = 0;
uint16_t bindingHold = 550;
ProfileSwitch switches[2];
bool heldScroll = false;
int16_t lastStickX = 0, lastStickY = 0;
uint32_t lastStickReport = 0;

void wakeLoop() {
  BaseType_t woken = pdFALSE;
  vTaskNotifyGiveFromISR(loopTask, &woken);
  portYIELD_FROM_ISR(woken);
}

bool usbPresent() {
  uint8_t sdEnabled = 0;
  sd_softdevice_is_enabled(&sdEnabled);
  uint32_t status = 0;
  if (sdEnabled) {
    if (sd_power_usbregstatus_get(&status) != NRF_SUCCESS) return true;
  } else {
    status = NRF_POWER->USBREGSTATUS;
  }
  return (status & POWER_USBREGSTATUS_VBUSDETECT_Msk) != 0;
}

uint16_t readBatteryMv() {
  analogRead(PIN_VBAT);
  uint32_t sum = 0;
  for (int i = 0; i < 8; ++i) sum += analogRead(PIN_VBAT);
  return uint16_t(sum * (2400.0f * 1510 / (8 * 4096 * 510)) + 0.5f);
}

int estimateBattery(uint16_t mv) {
  // Approximate resting voltage of a single LiPo cell, in 10% steps.
  static const uint16_t centers[] = {3350, 3550, 3650, 3720, 3760, 3800,
                                     3850, 3910, 3980, 4070, 4180};
  int i = 0;
  while (i < 10 && mv >= (centers[i] + centers[i + 1]) / 2) ++i;
  return i * 10;
}

void serviceBattery(uint32_t now) {
  static uint32_t lastCheck = 0, lastInactive = now;
  if (now - lastCheck < 100) return;
  lastCheck = now;
  bool usb = usbPresent();
  bool wasUsb = powerSource != PowerSource::Battery;
  // Ignore brief CHG pulses from the charger with an open BAT connector.
  if (!usb || !wasUsb || digitalRead(ChargeStatusPin) != LOW) lastInactive = now;
  bool charging = usb && now - lastInactive >= 2000;
  powerSource = !usb ? PowerSource::Battery : charging ? PowerSource::Charging : PowerSource::Usb;
  bool firstObservation = !batteryObserved && (!usb || charging);
  if (firstObservation) batteryObserved = true;

  bool refresh = firstObservation || usb != wasUsb;
  if (!refresh && now - lastBattery < 45000) return;
  lastBattery = now;
  uint16_t measured = readBatteryMv();
  batteryMv = refresh ? measured : (uint32_t(batteryMv) + measured) / 2;
  int level = estimateBattery(batteryMv);
  if (level == batteryLevel) return;
  // Require another 15 mV past a bin boundary for periodic samples.
  if (!refresh && estimateBattery(batteryMv + (level > batteryLevel ? -15 : 15)) != level) return;
  batteryLevel = level;
  if (batteryEnabled && radioOk) publishBattery(level);
}

int reportedBatteryLevel() {
  return batteryObserved && batteryMv >= 2000 && batteryMv <= 4400 ? batteryLevel : -1;
}

void inhibit(uint32_t now) {
  overlayWheel = 0;
  actions.cancel();
  controls.inhibit(now, (jacksRaw & JackB) != 0);
  autoClick.interrupt();
  motion.reset();
  blockedSince = 0;
  enabled = false;
}

void announce(Cue cue, uint32_t now) {
  if (autoSettings.sound) playCue(cue, now);
}

void selectClickMode(bool useAuto, uint32_t now) {
  autoSelected = useAuto;
  overlayFrozen = false;
  lastConnected = now;
  autoClick.select();
  inhibit(now);
  announce(autoSelected ? Cue::Auto : Cue::Jack, now);
}

uint8_t readJacks() {
  return (digitalRead(D6) == LOW ? JackA : 0) | (digitalRead(D7) == LOW ? JackB : 0);
}

bool selectedAutoMode() {
  return clickPolicy == ForceAuto || (clickPolicy == DetectJacks && !jacksStable);
}

bool autoModeAllowed() {
  return autoSelected && (clickPolicy == ForceAuto || !jacksRaw);
}

bool bindingsOwnMovement() {
  return (bindingMode & Stick) || ((bindingMode & Monitor) && (bindingMode & (BindA | BindB)));
}

bool cameraAllowed() {
  return enabled && imuOn && !imuFault && motion.calibrated() && !locked && !panelScan &&
      !overlayFrozen && !paletteInside && !bindingsOwnMovement() && !heldScroll &&
      !neutralGesture.holding() && !neutralGesture.capturing() && !controls.muted() &&
      controls.mode() == Mode::Pointer && !actions.busy() && !actions.dragging() &&
      !actions.scrolling() && !autoClick.paused() &&
      (!settings.joystick.movement || motion.joystickReady());
}

void serviceJackDetection(uint32_t now) {
  uint8_t raw = readJacks();
  if (raw != jacksRaw) {
    jacksRaw = raw;
    jacksChanged = now;
    lastConnected = now;
    overlayFrozen = false;
    // Clear any pending click or drag before accepting input from the new connection.
    inhibit(now);
  }
  if (raw == jacksStable || now - jacksChanged < 35) return;
  jacksStable = raw;
  bool useAuto = selectedAutoMode();
  if (useAuto != autoSelected) selectClickMode(useAuto, now);
}

bool autoAvailable(bool a, bool b) {
  return !bindingsOwnMovement() && !heldScroll && autoModeAllowed() && enabled && controls.armed() && !a && !b
      && !controls.buttons() && !controls.muted() && !controls.hasEdge()
      && controls.mode() == Mode::Pointer && !neutralGesture.holding() && !neutralGesture.capturing()
      && (settings.joystick.movement == 0 || motion.joystickReady())
      && !paletteInside && !actions.busy() && !actions.scrolling() && !actions.paused();
}

void powerDownImu() {
  if (imuOn) stopImu();
  imuOn = imuIdle = false;
}

void sensorFailure(uint32_t now) {
  neutralGesture.cancel();
  powerDownImu();
  motion.beginCalibration();
  inhibit(now);
  lastAttempt = now;
  imuFault = true;
}

const char* modeName() {
  switch (controls.mode()) {
    case Mode::Scroll: return "scroll";
    case Mode::Pause: return "pause";
    default: return "pointer";
  }
}

void printStatus(const Link& link) {
  Serial.print("radio="); Serial.print(radioOk ? "ok" : "error");
  Serial.print(" firmware="); Serial.print(HeadMouseVersion);
  Serial.print(" link="); Serial.print(link.ready ? "hid" : (link.connected ? "connected" : "offline"));
  Serial.print(" imu="); Serial.print(imuFault ? "error" : (!imuOn ? "off" : (imuIdle ? "52Hz" : "104Hz")));
  Serial.print(" calibrated="); Serial.print(motion.calibrated());
  Serial.print(" locked="); Serial.print(locked);
  Serial.print(" temp_lock=1");
  Serial.print(" armed="); Serial.print(controls.armed());
  Serial.print(" mode="); Serial.print(modeName());
  Serial.print(" selector="); Serial.print(autoSelected ? "AUTO" : "JACK");
  Serial.print(" selector_source="); Serial.print(clickPolicy == DetectJacks ? "detect" : "override");
  Serial.print(" jack_a="); Serial.print(bool(jacksStable & JackA));
  Serial.print(" jack_b="); Serial.print(bool(jacksStable & JackB));
  Serial.print(" dwell_paused="); Serial.print(autoClick.paused());
  Serial.print(" sound="); Serial.print(autoSettings.sound ? "on" : "off");
  Serial.print(" action="); Serial.print(actions.name());
  Serial.print(" dragging="); Serial.print(actions.dragging());
  Serial.print(" scroll_active="); Serial.print(actions.scrolling());
  Serial.print(" palette="); Serial.print(paletteActive);
  Serial.print(" dirty="); Serial.print(settingsDirty);
  Serial.print(" neutral=");
  Serial.print(neutralGesture.capturing() ? "countdown" : (neutralGesture.holding() ? "holding" : neutralResult));
  Serial.print(" neutral_ms="); Serial.print(neutralGesture.remaining(millis()));
  Serial.print(" tilt="); Serial.print(motion.tiltDegrees(latestSample, profile) * response.rightTiltSign, 1);
  Serial.print(" movement="); Serial.print(settings.joystick.movement ? "joystick" : "direct");
  Serial.print(" joystick_ready="); Serial.print(motion.joystickReady());
  Serial.print(" head_x="); Serial.print(motion.headAngle(profile.axisX), 1);
  Serial.print(" head_y="); Serial.print(motion.headAngle(profile.axisY), 1);
  Serial.print(" mount=");
  Serial.print(!motion.calibrated() ? "pending" : profile.automaticAxes() ? "auto" : "manual");
  if (motion.calibrated()) {
    for (int axis = 0; axis < 2; ++axis) {
      Serial.print(axis ? " cursor_y=" : " cursor_x=");
      for (int i = 0; i < 3; ++i) {
        if (i) Serial.print(',');
        Serial.print(motion.axisComponent(axis ? profile.axisY : profile.axisX, i), 3);
      }
    }
  }
  Serial.print(" divider_mV="); Serial.print(batteryMv);
  Serial.print(" battery_pct="); Serial.print(reportedBatteryLevel());
  Serial.print(" power=");
  Serial.print(powerSource == PowerSource::Battery ? "battery" :
               powerSource == PowerSource::Charging ? "charging" : "usb");
  Serial.print(" BAS="); Serial.println(batteryEnabled ? batteryLevel : -1);
  Serial.print("profile "); Serial.print(int(profile.axisX)); Serial.print(' ');
  Serial.print(int(profile.axisY)); Serial.print(' '); Serial.print(profile.gainX); Serial.print(' ');
  Serial.print(profile.gainY); Serial.print(' '); Serial.print(profile.deadZone); Serial.print(' ');
  Serial.print(profile.filterMs); Serial.print(' '); Serial.println(profile.holdMs);
  Serial.print("auto "); Serial.print(autoSettings.dwellMs); Serial.print(' ');
  Serial.print(autoSettings.radius); Serial.print(' '); Serial.print(autoSettings.tiltDegrees);
  Serial.print(' '); Serial.println(autoSettings.holdMs);
  Serial.print("imu_sample_age_ms="); Serial.print(millis() - lastSample);
  Serial.print(" calibration_samples="); Serial.print(motion.calibrationSamples());
  Serial.print(" gyro_dps=");
  for (float value : latestSample.gyro) { Serial.print(value, 4); Serial.print(' '); }
  Serial.print("accel_g=");
  for (float value : latestSample.accel) { Serial.print(value, 4); Serial.print(' '); }
  Serial.println();
}

bool parseAuto(char* args, AutoSettings& next) {
  long values[4];
  for (long& value : values) {
    char* end;
    value = strtol(args, &end, 10);
    if (end == args || (*end && *end != ' ') || value < -32767 || value > 32767) return false;
    args = end;
  }
  while (*args == ' ') ++args;
  if (*args || values[0] < 0 || values[1] < 0 || values[3] < 0) return false;
  next.dwellMs = values[0];
  next.radius = values[1];
  next.tiltDegrees = values[2];
  next.holdMs = values[3];
  return true;
}

bool parseProfile(char* args, Profile& next) {
  float values[7];
  for (float& value : values) {
    char* end;
    value = strtof(args, &end);
    if (end == args || !isfinite(value) || (*end && *end != ' ')) return false;
    args = end;
  }
  while (*args == ' ') ++args;
  if (*args || fabsf(values[0]) > 3 || fabsf(values[1]) > 3
      || values[6] < 200 || values[6] > 2000) return false;
  next.axisX = int8_t(values[0]);
  next.axisY = int8_t(values[1]);
  next.gainX = values[2];
  next.gainY = values[3];
  next.deadZone = values[4];
  next.filterMs = values[5];
  next.holdMs = uint16_t(values[6]);
  return next.axisX == values[0] && next.axisY == values[1]
      && next.holdMs == values[6] && validProfile(next);
}

// Protocol 3 offsets for USB settings and the BLE configuration payload.
namespace Field {
enum Index : uint8_t {
  AxisX, AxisY, GainX, GainY, DeadZone, FilterMs, HoldMs, DwellMs, Radius,
  TiltDegrees, TiltHoldMs, Sound, Left, Right, Up, Down, Acceleration, AccelStart,
  AccelEnd, ScrollGain, RightTiltSign, StartupMode, Movement, DeadDegrees,
  FullDegrees, MaxSpeed, Curve, Count
};
}

void settingsValues(float (&out)[Field::Count]) {
  const ResponseSettings& r = settings.response;
  const JoystickSettings& j = settings.joystick;
  out[Field::AxisX] = profile.axisX; out[Field::AxisY] = profile.axisY;
  out[Field::GainX] = profile.gainX; out[Field::GainY] = profile.gainY;
  out[Field::DeadZone] = profile.deadZone; out[Field::FilterMs] = profile.filterMs;
  out[Field::HoldMs] = profile.holdMs;
  out[Field::DwellMs] = autoSettings.dwellMs; out[Field::Radius] = autoSettings.radius;
  out[Field::TiltDegrees] = abs(autoSettings.tiltDegrees);
  out[Field::TiltHoldMs] = autoSettings.holdMs; out[Field::Sound] = autoSettings.sound;
  out[Field::Left] = r.left; out[Field::Right] = r.right;
  out[Field::Up] = r.up; out[Field::Down] = r.down;
  out[Field::Acceleration] = r.acceleration;
  out[Field::AccelStart] = r.accelStart; out[Field::AccelEnd] = r.accelEnd;
  out[Field::ScrollGain] = r.scrollGain; out[Field::RightTiltSign] = r.rightTiltSign;
  out[Field::StartupMode] = r.startupMode; out[Field::Movement] = j.movement;
  out[Field::DeadDegrees] = j.deadDegrees; out[Field::FullDegrees] = j.fullDegrees;
  out[Field::MaxSpeed] = j.maxSpeed; out[Field::Curve] = j.curve;
}

void printSettings() {
  float values[Field::Count];
  settingsValues(values);
  Serial.print("settings");
  for (float value : values) { Serial.print(' '); Serial.print(value, 4); }
  Serial.println();
}

bool settingsFromValues(const float (&v)[Field::Count], DeviceSettings& next) {
  for (float value : v) if (!isfinite(value) || fabsf(value) > 10000) return false;
  const int integers[] = {Field::AxisX, Field::AxisY, Field::HoldMs, Field::DwellMs, Field::Radius,
    Field::TiltDegrees, Field::TiltHoldMs, Field::Sound, Field::RightTiltSign, Field::StartupMode, Field::Movement};
  for (int i : integers) if (v[i] != floorf(v[i])) return false;
  if (fabsf(v[Field::AxisX]) > 3 || fabsf(v[Field::AxisY]) > 3 || v[Field::HoldMs] < 0 || v[Field::DwellMs] < 0 || v[Field::Radius] < 0
      || v[Field::TiltDegrees] < 0 || v[Field::TiltHoldMs] < 0 || v[Field::Sound] < 0 || v[Field::Sound] > 1 || fabsf(v[Field::RightTiltSign]) != 1
      || v[Field::StartupMode] < 0 || v[Field::StartupMode] > 2 || v[Field::Movement] < 0 || v[Field::Movement] > 1) return false;
  Profile& p = next.profile;
  p.axisX = v[Field::AxisX]; p.axisY = v[Field::AxisY];
  p.gainX = v[Field::GainX]; p.gainY = v[Field::GainY];
  p.deadZone = v[Field::DeadZone]; p.filterMs = v[Field::FilterMs]; p.holdMs = v[Field::HoldMs];
  AutoSettings& a = next.automatic;
  a.dwellMs = v[Field::DwellMs]; a.radius = v[Field::Radius];
  a.tiltDegrees = v[Field::TiltDegrees]; a.holdMs = v[Field::TiltHoldMs];
  a.sound = v[Field::Sound];
  ResponseSettings& r = next.response;
  r.left = v[Field::Left]; r.right = v[Field::Right]; r.up = v[Field::Up]; r.down = v[Field::Down];
  r.acceleration = v[Field::Acceleration]; r.accelStart = v[Field::AccelStart];
  r.accelEnd = v[Field::AccelEnd]; r.scrollGain = v[Field::ScrollGain];
  r.rightTiltSign = v[Field::RightTiltSign]; r.startupMode = v[Field::StartupMode];
  next.joystick.movement = v[Field::Movement]; next.joystick.deadDegrees = v[Field::DeadDegrees];
  next.joystick.fullDegrees = v[Field::FullDegrees];
  next.joystick.maxSpeed = v[Field::MaxSpeed]; next.joystick.curve = v[Field::Curve];
  return validSettings(next);
}

bool parseSettings(char* args, DeviceSettings& next) {
  float v[Field::Count];
  for (float& value : v) {
    char* end;
    value = strtof(args, &end);
    if (end == args || !isfinite(value) || fabsf(value) > 10000 || (*end && *end != ' ')) return false;
    args = end;
  }
  while (*args == ' ') ++args;
  return !*args && settingsFromValues(v, next);
}

void applySettings(const DeviceSettings& next, uint32_t now) {
  bool axesChanged = profile.axisX != next.profile.axisX || profile.axisY != next.profile.axisY;
  settings = next;
  neutralGesture.cancel();
  if (axesChanged) motion.beginCalibration();
  clickPolicy = response.startupMode;
  const bool useAuto = selectedAutoMode();
  if (useAuto != autoSelected) selectClickMode(useAuto, now);
  else inhibit(now);  // Reset pending motion and dwell without resuming paused input.
}

void endPalette() {
  paletteActive = paletteInside = false;
  actions.cancel();
  controls.releaseAutoPress();
  autoClick.interrupt();
  motion.reset();
}

void executeCommand(const Link& link, uint32_t now) {
  // Existing USB clients require this exact greeting. Status reports the build.
  if (!strcmp(command, "hello")) { Serial.println("HEADMOUSE 3 0.8.0"); return; }
  if (!strcmp(command, "get")) {
    printSettings();
    printStatus(link);
    Serial.println("OK");
    return;
  }
  if (!strcmp(command, "status")) {
    printStatus(link);
    return;
  }
  if (!strcmp(command, "lock temporary") || !strcmp(command, "lock") || !strcmp(command, "unlock")) {
    bool temporary = !strcmp(command, "lock temporary");
    if (temporary && locked) { Serial.println("ERR already locked"); return; }
    locked = command[0] == 'l';
    usbLock = locked;
    temporaryUsbLock = temporary;
    usbLockStarted = now;
    neutralGesture.cancel();
    inhibit(now);
  } else if (!strncmp(command, "set ", 4)) {
    DeviceSettings next;
    if (!locked) { Serial.println("ERR lock first"); return; }
    if (!parseSettings(command + 4, next)) { Serial.println("ERR invalid settings"); return; }
    applySettings(next, now);
    settingsDirty = true;
  } else if (!strcmp(command, "save")) {
    if (!locked) { Serial.println("ERR lock first"); return; }
    if (!radioOk || !saveSettings(settings)) { Serial.println("ERR flash write"); return; }
    settingsDirty = false;
  } else if (!strcmp(command, "reload")) {
    if (!locked) { Serial.println("ERR lock first"); return; }
    DeviceSettings next;
    loadSettings(next);
    applySettings(next, now);
    settingsDirty = false;
  } else if (!strcmp(command, "palette off")) {
    if (overlayActive) { Serial.println("ERR Bluetooth overlay owns clicks"); return; }
    endPalette();
  } else if (!strcmp(command, "palette 0") || !strcmp(command, "palette 1")) {
    if (overlayActive) { Serial.println("ERR Bluetooth overlay owns clicks"); return; }
    bool inside = command[8] == '1';
    if (inside || inside != paletteInside) autoClick.interrupt();
    paletteActive = true;
    paletteInside = inside;
    paletteSeen = now;
  } else if (!strncmp(command, "action ", 7)) {
    if (overlayActive) { Serial.println("ERR Bluetooth overlay owns clicks"); return; }
    if (!autoModeAllowed() || !paletteActive || locked || neutralGesture.capturing() || !controls.armed()
        || !digitalRead(D0) || !digitalRead(D1)) { Serial.println("ERR action unavailable"); return; }
    if (!actions.select(command + 7)) { Serial.println("ERR invalid action"); return; }
    controls.inhibit(now);
    autoClick.interrupt();
    motion.reset();
    paletteSeen = now;
  } else if (!strcmp(command, "calibrate")) {
    neutralGesture.cancel();
    motion.beginCalibration();
    inhibit(now);
  } else if (!strcmp(command, "mode auto") || !strcmp(command, "mode jack")
          || !strcmp(command, "mode detect") || !strcmp(command, "mode switch")) {
    clickPolicy = !strcmp(command, "mode auto") ? ForceAuto : !strcmp(command, "mode jack") ? ForceJack : DetectJacks;
    selectClickMode(selectedAutoMode(), now);
  } else if (!strcmp(command, "sound off") || !strcmp(command, "sound on")) {
    DeviceSettings next = settings;
    next.automatic.sound = !strcmp(command, "sound on");
    if (!radioOk || !saveSettings(next)) { Serial.println("ERR flash write"); return; }
    settings = next;
    settingsDirty = false;
    if (!autoSettings.sound) silenceBuzzer();
  } else if (!strncmp(command, "auto ", 5)) {
    AutoSettings next = autoSettings;
    if (!locked && controls.mode() != Mode::Pause) { Serial.println("ERR lock or pause first"); return; }
    DeviceSettings candidate = settings;
    bool parsed = parseAuto(command + 5, next);
    candidate.automatic = next;
    if (!radioOk || !parsed || !saveSettings(candidate)) {
      Serial.println("ERR invalid auto settings or flash write");
      return;
    }
    autoSettings = next;
    settingsDirty = false;
    autoClick.interrupt();
  } else if (!strncmp(command, "profile ", 8)) {
    Profile next;
    if (!locked && controls.mode() != Mode::Pause) {
      Serial.println("ERR lock or pause first");
      return;
    }
    DeviceSettings candidate = settings;
    bool parsed = parseProfile(command + 8, next);
    candidate.profile = next;
    if (!radioOk || !parsed || !saveSettings(candidate)) {
      Serial.println("ERR invalid profile or flash write");
      return;
    }
    applySettings(candidate, now);
    settingsDirty = false;
  } else if (!strcmp(command, "forget")) {
    if (!locked) { Serial.println("ERR lock first"); return; }
    forgetPending = true;
    Serial.println("OK resetting pairing");
    return;
  } else {
    Serial.println("ERR unknown command (hello/get/set/save/reload/lock/unlock/status/calibrate/mode/palette/action/profile/auto/sound/forget)");
    return;
  }
  Serial.println("OK");
}

void serviceSerial(const Link& link, uint32_t now) {
  // A lost USB acknowledgement must not strand the user without a pointer.
  if (temporaryUsbLock && (!Serial || now - usbLockStarted >= 8000)) {
    temporaryUsbLock = usbLock = locked = false;
    inhibit(now);
  }
  if (!Serial || ((commandLength || discardLine) && now - commandReceived > 1000)) {
    commandLength = 0;
    discardLine = false;
  }
  if (!Serial) return;
  for (int i = 0; i < 64 && Serial.available(); ++i) {
    commandReceived = now;
    char ch = char(Serial.read());
    if (ch == '\r' || ch == '\n') {
      if (discardLine) Serial.println("ERR line too long");
      else if (commandLength) {
        command[commandLength] = 0;
        executeCommand(link, now);
      }
      commandLength = 0;
      discardLine = false;
    } else if (commandLength + 1 < sizeof(command) && !discardLine) {
      command[commandLength++] = ch;
    } else {
      discardLine = true;
    }
  }
}

void serviceSensor(const Link& link, uint32_t now, bool a, bool b) {
  if (!link.ready && !Serial) {
    powerDownImu();
    imuFault = false;
    return;
  }
  if (!imuOn) {
    if (imuFault && now - lastAttempt < 1500) return;
    imuOn = true;
    if (!startImu()) { sensorFailure(now); return; }
    lastSample = imuStarted = lastActivity = millis();
    imuFault = false;
    return;
  }
  if (now - imuStarted < 70) return;
  Sample sample;
  SampleResult result = readImu(sample);
  if (result == SampleResult::Error || (result == SampleResult::Waiting && now - lastSample > 150)) {
    sensorFailure(now);
    return;
  }
  if (result != SampleResult::Ready) return;
  latestSample = sample;
  lastSample = now;
  uint32_t timeUs = micros();
  if (!motion.calibrated()) {
    motion.calibrate(sample, timeUs, profile);
    neutralResult = "idle";
    lastActivity = now;
  } else {
    bool hadReference = motion.joystickReady();
    motion.updateOrientation(sample, timeUs);
    if (!cameraAllowed() || a || b || controls.buttons()) motion.stopCamera();
    motion.updateCamera(sample, timeUs, profile, settings.joystick.movement != 0);
    if (hadReference && !motion.joystickReady() && settings.joystick.movement) {
      inhibit(now);
      announce(Cue::Error, now);
    }
    if (a || b || motion.detectsMotion(sample, profile)) lastActivity = now;
    if (settings.joystick.movement && motion.joystickReady() && motion.joystickDeflected(profile, settings.joystick))
      lastActivity = now;
    const float tilt = motion.tiltDegrees(sample, profile) * response.rightTiltSign;
    // Allow small head movements during a hold, but require the stricter
    // stationary limit when actually recording a new neutral position.
    const bool steady = motion.stationary(sample, 10.0f);
    if (!locked && !a && !b) {
      auto event = neutralGesture.update(tilt, sample, motion.stationary(sample, 4.0f), now, steady);
      if (event == NeutralGesture::Event::Started) {
        inhibit(now);
        announce(Cue::NeutralStart, now);
      } else if (event == NeutralGesture::Event::Tick) announce(Cue::Tick, now);
      else if (event == NeutralGesture::Event::Ready || event == NeutralGesture::Event::Failed) {
        bool ok = event == NeutralGesture::Event::Ready && motion.setNeutral(neutralGesture.gravity(), profile);
        neutralResult = ok ? "saved" : "failed";
        neutralResultAt = now;
        inhibit(now);
        announce(ok ? Cue::NeutralDone : Cue::Error, now);
      }
    } else neutralGesture.cancel();
    bool exitScroll = actions.scrolling() && enabled && controls.armed() && !controls.muted()
        && !a && !b && !paletteInside && !neutralGesture.holding() && !neutralGesture.capturing();
    if (autoAvailable(a, b) || exitScroll) {
      AutoSettings pauseSettings = autoSettings;
      pauseSettings.tiltDegrees = -abs(autoSettings.tiltDegrees);
      if (autoClick.sampleTilt(tilt, now, pauseSettings, steady)) {
        if (exitScroll) { actions.cancel(); autoClick.select(); motion.reset(); }
        if (overlayActive && autoClick.paused()) {
          if (actions.busy() || actions.dragging()) controls.releaseAutoPress();
          actions.cancel(); overlayWheel = 0; motion.reset();
        }
        announce(autoClick.paused() ? Cue::Paused : Cue::Resumed, now);
      }
    }
    if (enabled && !bindingsOwnMovement() && !controls.muted() && !neutralGesture.capturing() && !overlayFrozen && !panelScan && !(overlayActive && actions.busy()))
      motion.integrate(sample, timeUs, (heldScroll || actions.scrolling()) ? Mode::Scroll : controls.mode(), profile, &response, &settings.joystick);
  }
  bool idle = motion.calibrated() && !neutralGesture.holding() && !neutralGesture.capturing() && now - lastActivity >= 10000;
  if (imuIdle != idle) {
    if (!setImuIdle(idle)) { sensorFailure(now); return; }
    imuIdle = idle;
    ble_gap_conn_params_t params{};
    params.min_conn_interval = idle ? 24 : 10;
    params.max_conn_interval = idle ? 40 : 16;
    params.conn_sup_timeout = 400;
    if (link.ready) sd_ble_gap_conn_param_update(link.handle, &params);
  }
}

void serviceReports(const Link& link, uint32_t now, bool allowAuto) {
  if (overlayActive) allowAuto = false;
  if (!link.ready) return;
  if (controls.hasEdge()) {
    MouseReport edge{controls.nextEdge(), 0, 0, 0};
    if (sendMouse(link, edge)) controls.sentEdge();
    else motion.reset();
    return;
  }
  if (!enabled || controls.muted() || now - lastReport < 14) return;
  bool joystickMoving = settings.joystick.movement && motion.joystickDeflected(profile, settings.joystick);
  // A very small held deflection may produce sparse HID counts. Count dwell
  // time only after returning inside neutral, never while still commanding motion.
  if (joystickMoving) autoClick.postpone(now);
  if (actions.busy()) {
    MouseReport edge{};
    if (actions.pending(now, edge) && sendMouse(link, edge)) actions.delivered(now);
    return;
  }
  if (overlayWheel) {
    MouseReport wheel{0, 0, 0, overlayWheel};
    if (sendMouse(link, wheel)) { overlayWheel = 0; lastReport = now; }
    return;
  }
  MouseReport report = motion.pending(controls.buttons() | actions.buttons());
  if (!report.x && !report.y && !report.wheel) {
    if (allowAuto && !joystickMoving && autoClick.due(now, autoSettings.dwellMs)) {
      actions.trigger();
    }
    return;
  }
  if (sendMouse(link, report)) {
    ++overlayActivity;
    motion.delivered(report);
    if (allowAuto) autoClick.delivered(report.x, report.y, now, autoSettings.radius);
    lastReport = now;
    blockedSince = 0;
  } else if (!blockedSince) {
    blockedSince = now;
    autoClick.interrupt();
  } else if (now - blockedSince >= 45) {
    motion.reset();
    blockedSince = 0;
  }
}

uint32_t packet32(const uint8_t* p) {
  return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}
void put32(uint8_t* p, uint32_t n) { for (int i=0; i<4; ++i) p[i] = n >> (i*8); }

// Configuration has a separate mailbox and never takes the overlay lease.
// One 20-byte ATT write fits even an unnegotiated connection (MTU 23).
enum ConfigOp : uint8_t { ReadConfig=1, BeginConfig, ConfigChunk, PreviewConfig,
                          SaveConfig, ReloadConfig, LockMouse, UnlockMouse, CalibrateMouse, ReadState };
struct ConfigUpload {
  uint32_t id = 0, generation = 0, revision = 0, lastChunkAt = 0;
  uint16_t received = 0;
  float values[Field::Count];
} upload;

uint32_t configRevision(const float (&values)[Field::Count]) {
  const uint8_t* bytes = reinterpret_cast<const uint8_t*>(values);
  uint32_t hash = 2166136261u;
  for (unsigned i = 0; i < sizeof(values); ++i) hash = (hash ^ bytes[i]) * 16777619u;
  return hash;
}

uint8_t handleConfigRequest(const uint8_t* p, const Link& link, uint32_t now, uint32_t revision) {
  const uint8_t op = p[1], chunk = p[2];
  const uint32_t id = packet32(p+4);
  if (!id) return 1;
  if (op == ReadConfig || op == ReadState) return 0;
  // A serial configuration client can hold the USB lock across several commands.
  if (temporaryUsbLock || (locked && usbLock && Serial)) return 5;
  if (op == BeginConfig) {
    if (packet32(p+8) != revision) return 2;
    upload.id = id;
    upload.generation = link.generation;
    upload.revision = revision;
    upload.lastChunkAt = now;
    upload.received = 0;
    return 0;
  }
  if (op == ConfigChunk || op == PreviewConfig || op == SaveConfig) {
    if (id != upload.id || upload.generation != link.generation || now - upload.lastChunkAt > 10000) return 3;
    if (op == ConfigChunk) {
      if (chunk >= 9) return 1;
      memcpy(upload.values + 3*chunk, p+8, 12);
      upload.received |= 1u << chunk;
      upload.lastChunkAt = now;
      return 0;
    }
    upload.id = 0;
    if (upload.received != 0x1ff) return 3;
    if (upload.revision != revision) return 2;
    DeviceSettings next;
    if (!settingsFromValues(upload.values, next)) return 1;
    if (op == SaveConfig && (!radioOk || !saveSettings(next))) return 4;
    applySettings(next, now);
    settingsDirty = op == PreviewConfig;
    return 0;
  }
  if (op == ReloadConfig) {
    DeviceSettings next;
    loadSettings(next);
    applySettings(next, now);
    settingsDirty = false;
    upload.id = 0;
    return 0;
  }
  if (op != LockMouse && op != UnlockMouse && op != CalibrateMouse) return 1;
  if (op == CalibrateMouse) motion.beginCalibration();
  else { locked = op == LockMouse; usbLock = false; }
  neutralGesture.cancel();
  inhibit(now);
  return 0;
}

void serviceConfiguration(const Link& link, uint32_t now) {
  uint8_t request[20];
  if (!takeConfigCommand(request, link)) return;
  float values[Field::Count];
  settingsValues(values);
  uint8_t reply[136] = {};
  memcpy(reply, request, 8);
  reply[3] = handleConfigRequest(request, link, now, configRevision(values));
  const uint8_t op = request[1];
  if (reply[3] || op == BeginConfig || op == ConfigChunk) {
    publishConfigReply(reply, 8);
    return;
  }
  settingsValues(values);
  put32(reply+8, configRevision(values));
  reply[12] = settingsDirty | (locked << 1) | (motion.calibrated() << 2) | (autoClick.paused() << 3)
            | (motion.joystickReady() << 4) | (autoSelected << 5) | (link.ready << 6) | (settings.joystick.movement << 7);
  reply[13] = neutralGesture.capturing() ? 2 : neutralGesture.holding() ? 1 :
              !strcmp(neutralResult, "saved") ? 3 : !strcmp(neutralResult, "failed") ? 4 : 0;
  uint16_t remaining = neutralGesture.remaining(now);
  memcpy(reply+14, &remaining, 2);
  const float angles[] = {motion.tiltDegrees(latestSample, profile) * response.rightTiltSign,
                          motion.headAngle(profile.axisX), motion.headAngle(profile.axisY)};
  memcpy(reply+16, angles, sizeof(angles));
  if (op != ReadState) {
    memcpy(reply+28, values, sizeof(values));
    publishConfigReply(reply, sizeof(reply));
  } else if (request[8] == 1) {
    // Optional extension. The original State request still gets 28 bytes.
    memcpy(reply+28, &batteryMv, sizeof(batteryMv));
    reply[30] = uint8_t(reportedBatteryLevel());  // 0xff when unknown
    reply[31] = uint8_t(powerSource);
    publishConfigReply(reply, 32);
  } else {
    publishConfigReply(reply, 28);
  }
}

bool overlayReady(const Link& link, bool a, bool b) {
  return !bindingsOwnMovement() && !heldScroll && autoModeAllowed() && link.ready && enabled && motion.calibrated() && imuOn && !imuFault && !locked
      && controls.armed() && !controls.muted() && !controls.hasEdge() && !controls.buttons()
      && !a && !b && controls.mode() == Mode::Pointer
      && !neutralGesture.holding() && !neutralGesture.capturing()
      && (!settings.joystick.movement || motion.joystickReady());
}

void serviceOverlay(const Link& link, uint32_t now, bool a, bool b) {
  if (overlayActive && (!link.ready || now - overlaySeen > 2500)) {
    panelScan = overlayActive = overlayFrozen = false;
    inhibit(now); // Releases HID buttons; standalone AUTO needs a new movement.
  }
  uint8_t p[12];
  if (!takeOverlayCommand(p, link)) return;
  uint32_t session = packet32(p+4);
  uint16_t sequence = uint16_t(p[8]) | uint16_t(p[9]) << 8;
  if (!session || (overlayActive && session != overlaySession)) return;
  if (p[2] == 1) {
    if (!overlayActive) {
      overlaySession = session;
      overlayActive = true;
      endPalette();
      inhibit(now);
    }
    bool scan = p[3] & 4;
    if (scan != panelScan) {
      inhibit(now);
      panelScan = scan;
      scanReleased = false;
      scanRaw = scanStable = (a ? 1 : 0) | (b ? 2 : 0);
      scanChanged = now;
    }
    bool freeze = (p[3] & 1) && autoModeAllowed();
    if (p[3] & 2) {
      if (actions.busy() || actions.dragging()) controls.releaseAutoPress();
      actions.cancel(); overlayWheel = 0; autoClick.interrupt(); motion.reset();
    }
    if (freeze != overlayFrozen) motion.reset();
    overlayFrozen = freeze;
    overlaySeen = now;
    overlayResult = 0;
  } else if (!overlayActive || session != overlaySession) return;
  else if (p[2] == 2) {
    panelScan = overlayActive = overlayFrozen = false;
    inhibit(now);
    overlayResult = 0;
  } else {
    // Never replay an action after an uncertain transport result.
    if (sequence == overlaySequence) return;
    overlaySeen = now;
    overlayResult = 1;
    if (overlayFrozen && overlayReady(link, a, b) && !autoClick.paused() && !actions.busy() && !overlayWheel) {
      if (p[10] <= 3 && (!actions.dragging() || p[10] == 3)) {
        const char* names[] = {"left", "right", "double", "drag"};
        if (!actions.dragging()) actions.select(names[p[10]]);
        actions.trigger();
        overlayResult = 0;
      } else if ((p[10] == 4 || p[10] == 5) && !actions.dragging()) {
        overlayWheel = p[10] == 4 ? 3 : -3;
        overlayResult = 0;
      } else if (p[10] == 6 && !actions.dragging()) {
        actions.select("scroll");
        actions.trigger();
        overlayResult = 0;
      }
    }
  }
  overlaySequence = sequence;
}

void reportOverlay(const Link& link, uint32_t now, bool a, bool b) {
  bool ready = overlayReady(link, a, b) && !actions.scrolling();
  bool dwell = ready && !autoClick.paused() && !actions.busy()
      && (settings.joystick.movement ? !motion.joystickDeflected(profile, settings.joystick)
                                    : !motion.detectsMotion(latestSample, profile));
  uint8_t p[20] = {'H', 1};
  p[2] = (overlayActive ? 1 : 0) | (ready ? 2 : 0) | (dwell ? 4 : 0)
       | (autoClick.paused() ? 8 : 0) | ((a || b) ? 16 : 0)
       | (overlayFrozen ? 32 : 0) | (actions.dragging() ? 64 : 0) | ((actions.busy() || overlayWheel) ? 128 : 0);
  p[3] = !autoModeAllowed() ? 8 : !motion.calibrated() ? 1 : settings.joystick.movement && !motion.joystickReady() ? 2
       : neutralGesture.holding() || neutralGesture.capturing() ? 4 : autoClick.paused() ? 5
       : a || b ? 6 : actions.scrolling() ? 9 : controls.mode() == Mode::Scroll ? 7 : !ready ? 3 : 0;
  put32(p+4, overlaySession);
  p[8] = overlaySequence; p[9] = overlaySequence >> 8; p[10] = overlayResult;
  p[11] = 0x40 | ((neutralGesture.remaining(now) + 999) / 1000);  // shared GATT capability
  put32(p+12, now);
  if (panelScan) {
    p[11] |= 0x80;
    put32(p+16, uint32_t(scanPressA) | (uint32_t(scanPressB) << 16));
  } else put32(p+16, overlayActivity);
  publishOverlayStatus(p);
}

void clearBindings(uint32_t now) {
  if (bindingMode) inhibit(now);
  bindingMode = 0;
  bindingSession = 0;
  heldScroll = false;
  motion.useRanges(nullptr);
}

// M1 extension. A legacy reader sees BindActive with an invalid hold < 200 ms
// and ignores the packet. Never acquire a profile, switch or click lease here.
void serviceCamera(const uint8_t* p, uint32_t now, bool contact) {
  static uint32_t owner = 0, stamp = 0;
  uint32_t session = packet32(p + 4);
  if (!session || p[3] > 4 || p[15] || (p[14] != 0 && p[14] != 1 && p[14] != 3)) return;
  bool recent = session == owner && packet32(p + 8) == stamp && now - stamp <= 400;
  bool joystick = settings.joystick.movement != 0;
  bool ready = cameraAllowed() && !contact && !controls.buttons() && now - lastSample < 80;
  bool accepted = ready && recent && p[3] >= 1 && p[3] <= 3;
  if (accepted) motion.cameraRest(micros(), p[3], p[14] & 1, p[14] & 2);
  else motion.stopCamera();
  owner = session;
  stamp = now;
  uint8_t reply[20] = {'M', 1};
  reply[2] = 0x80 | (ready ? 1 : 0) | (accepted ? 2 : 0) | (joystick ? 4 : 0)
      | (motion.cameraHelping() ? 8 : 0);
  if (ready && joystick && p[14] == 3 &&
      (fabsf(motion.headAngle(profile.axisX) - motion.cameraTrim(0)) > 6 ||
       fabsf(motion.headAngle(profile.axisY) - motion.cameraTrim(1)) > 6)) reply[2] |= 16;
  put32(reply + 4, session);
  reply[8] = p[12]; reply[9] = p[13];
  put32(reply + 10, stamp);
  int16_t trim[] = {int16_t(lroundf(motion.cameraTrim(0) * 100)), int16_t(lroundf(motion.cameraTrim(1) * 100))};
  memcpy(reply + 14, trim, 4);
  publishBindingStatus(reply);
}

void serviceBindings(const Link& link, uint32_t now, bool& a, bool& b) {
  static uint8_t context = 0;
  if (bindingMode && (!link.ready || now - bindingSeen > 1000)) clearBindings(now);
  uint8_t p[16] = {};
  bool request = takeBindingCommand(p, link);
  uint32_t session = packet32(p + 4);
  if (request && (!session || (bindingSession && session != bindingSession))) request = false;
  if (request && (p[2] & 0x80)) {
    if (p[2] == 0x81) serviceCamera(p, now, a || b);
    request = false;
  }
  bool center = false;
  if (request) {
    uint8_t mode = p[2] & 63;
    uint16_t hold = uint16_t(p[14]) | (uint16_t(p[15]) << 8);
    if (!(mode & BindActive)) clearBindings(now);
    else {
      if (hold < 200 || hold > 2000) return;
      for (int i = 8; i < 12; ++i) if (p[i] > 90 || p[i] == 1) return;
      if (session != bindingSession || mode != bindingMode || context != p[3]) {
        inhibit(now);
        switches[0].reset(a, now); switches[1].reset(b, now);
        heldScroll = false;
      }
      context = p[3]; bindingMode = mode; bindingSession = session; bindingSeen = now;
      bindingHold = hold;
      motion.useRanges(p + 8);
      if ((mode & Monitor) && (p[2] & Center) && controls.armed() && !panelScan && !overlayFrozen &&
          !locked && !imuFault && motion.stationary(latestSample)
          && imuOn && now - lastSample < 100 && !neutralGesture.capturing()) {
        motion.centerJoystick(latestSample);
        center = motion.joystickReady();
      }
    }
  }
  bool available = bindingMode && link.ready && imuOn && !imuFault && motion.calibrated()
      && !locked && !panelScan && !overlayFrozen && !paletteInside
      && !neutralGesture.holding() && !neutralGesture.capturing() && controls.armed()
      && controls.mode() == Mode::Pointer && !actions.busy() && !actions.dragging() && !actions.scrolling();
  if (bindingMode) {
    if (available) {
      switches[0].update(a, now, bindingHold); switches[1].update(b, now, bindingHold);
    } else {
      switches[0].reset(a, now); switches[1].reset(b, now);
    }
    bool scroll = available && (bindingMode & HoldScroll) && switches[0].held;
    if (scroll != heldScroll) { heldScroll = scroll; motion.reset(); autoClick.interrupt(); }
    if (!panelScan) {
      if (bindingMode & BindA) a = false;
      if (bindingMode & BindB) b = false;
    }
  }
  bool oriented = available && motion.joystickReady();
  float x = oriented ? motion.headAngle(profile.axisX) : 0;
  float y = oriented ? motion.headAngle(profile.axisY) : 0;
  int8_t sx = lroundf(127 * motion.axisFraction(x, 0, settings.joystick));
  int8_t sy = lroundf(127 * motion.axisFraction(y, 1, settings.joystick));
  if (request) {
    uint8_t reply[20] = {'M', 1};
    reply[2] = (available ? 1 : 0) | (oriented ? 2 : 0) | (center ? 4 : 0);
    reply[3] = (switches[0].down ? 1 : 0) | (switches[1].down ? 2 : 0);
    put32(reply + 4, session); reply[8] = p[12]; reply[9] = p[13];
    int16_t angles[] = {int16_t(lroundf(x * 10)), int16_t(lroundf(y * 10))};
    memcpy(reply + 10, angles, 4);
    reply[14] = switches[0].taps; reply[15] = switches[0].holds;
    reply[16] = switches[1].taps; reply[17] = switches[1].holds;
    reply[18] = uint8_t(sx); reply[19] = uint8_t(sy);
    publishBindingStatus(reply);
  }
  if (!(bindingMode & Stick)) sx = sy = 0;
  if (link.ready && now - lastStickReport >= 15 && (sx != lastStickX || sy != lastStickY ||
      ((bindingMode & Stick) && now - lastStickReport >= 250))) {
    if (sendStick(link, sx, sy)) { lastStickX = sx; lastStickY = sy; lastStickReport = now; }
  }
}

void indicate(const Link& link, uint32_t now) {
  uint32_t phase = now % 3000;
  bool error = !radioOk || imuFault;
  bool paused = locked || controls.mode() == Mode::Pause;
  bool busy = link.ready && !motion.calibrated();
  bool lowBattery = batteryEnabled && batteryLevel <= 10 && now % 10000 < 80;
  uint32_t pulses = !link.ready ? 2 : (paused ? 3 : 1);
  bool flash = phase < pulses * 165 && phase % 165 < 45;
  digitalWrite(LED_RED, ((error || paused) && flash) || lowBattery ? LOW : HIGH);
  digitalWrite(LED_BLUE, !error && !paused && (!link.ready || busy || controls.mode() == Mode::Scroll) && flash ? LOW : HIGH);
  digitalWrite(LED_GREEN, !error && !paused && link.ready && !busy && flash ? LOW : HIGH);
}

void maybeSleep(uint32_t now, const Link& link, bool a, bool b) {
  if (link.connected || a || b || locked) { lastConnected = now; return; }
  if (!radioOk || now - lastConnected < 900000 || usbPresent()) return;
  if (!Bluefruit.Advertising.stop()) return; // a connection may have won the race
  pinMode(D0, INPUT_PULLUP_SENSE);
  pinMode(D1, INPUT_PULLUP_SENSE);
  pinMode(D6, (jacksStable & JackA) ? INPUT_SENSE_HIGH : INPUT_SENSE_LOW);
  pinMode(D7, (jacksStable & JackB) ? INPUT_SENSE_HIGH : INPUT_SENSE_LOW);
  if (!Bluefruit.connected() && digitalRead(D0) && digitalRead(D1) && readJacks() == jacksStable) {
    silenceBuzzer();
    digitalWrite(LED_BLUE, HIGH);
    digitalWrite(LED_RED, HIGH);
    digitalWrite(LED_GREEN, HIGH);
    sd_power_system_off();
  }
  pinMode(D0, INPUT_PULLUP);
  pinMode(D1, INPUT_PULLUP);
  pinMode(D6, INPUT);
  pinMode(D7, INPUT);
  if (!Bluefruit.connected()) Bluefruit.Advertising.start(0);
  lastConnected = now;
}
}

void startHeadMouse() {
  loopTask = xTaskGetCurrentTaskHandle();
  pinMode(D0, INPUT_PULLUP);
  pinMode(D1, INPUT_PULLUP);
  pinMode(D6, INPUT);
  pinMode(D7, INPUT);
  startBuzzer();
  pinMode(PIN_PDM_PWR, OUTPUT);
  digitalWrite(PIN_PDM_PWR, LOW);
  pinMode(PIN_LSM6DS3TR_C_POWER, OUTPUT);
  digitalWrite(PIN_LSM6DS3TR_C_POWER, LOW);
  pinMode(PIN_LSM6DS3TR_C_INT1, INPUT);
  attachInterrupt(D0, wakeLoop, CHANGE);
  attachInterrupt(D1, wakeLoop, CHANGE);
  attachInterrupt(D6, wakeLoop, CHANGE);
  attachInterrupt(D7, wakeLoop, CHANGE);
  attachInterrupt(PIN_LSM6DS3TR_C_INT1, wakeLoop, RISING);
  Serial.begin(115200);
  analogReference(AR_INTERNAL_2_4);
  analogReadResolution(12);
  analogSampleTime(40);
  pinMode(ChargeStatusPin, INPUT_PULLUP);
  batteryEnabled = !usbPresent();
  batteryObserved = batteryEnabled;
  powerSource = batteryEnabled ? PowerSource::Battery : PowerSource::Usb;
  batteryMv = readBatteryMv();
  batteryLevel = estimateBattery(batteryMv);
  radioOk = startRadio(batteryEnabled, batteryLevel);
  if (radioOk) loadSettings(settings);
  jacksStable = jacksRaw = readJacks();
  clickPolicy = response.startupMode;
  selectClickMode(selectedAutoMode(), millis());
}

void serviceHeadMouse() {
  uint32_t now = millis();
  Link link = currentLink();
  if (link.generation != previousLink.generation || link.ready != previousLink.ready) {
    clearBindings(now);
    panelScan = overlayActive = overlayFrozen = false;
    neutralGesture.cancel();
    inhibit(now);
    powerDownImu();
    motion.beginCalibration();
    lastConnected = now;
  }
  previousLink = link;
  serviceJackDetection(now);
  serviceBattery(now);
  serviceSerial(link, now);
  serviceConfiguration(link, now);
  if (paletteActive && (!Serial || now - paletteSeen > 1500)) endPalette();
  if (now - neutralResultAt > 4000) neutralResult = "idle";
  uint8_t present = jacksRaw & jacksStable;
  bool a = (present & JackA) && !digitalRead(D0);
  bool b = (present & JackB) && !digitalRead(D1);
  serviceOverlay(link, now, a, b);
  bool physicalA = a, physicalB = b;
  serviceBindings(link, now, a, b);
  if (!panelScan && (physicalA || physicalB) && (actions.busy() || actions.dragging())) inhibit(now);
  if (panelScan) {
    uint8_t buttons = (a ? 1 : 0) | (b ? 2 : 0);
    if (buttons != scanRaw) { scanRaw = buttons; scanChanged = now; }
    if (now - scanChanged >= 25) {
      if (!buttons) scanReleased = true;
      if (scanReleased && !locked && !neutralGesture.capturing()) {
        if ((buttons & ~scanStable) & 1) ++scanPressA;
        if ((buttons & ~scanStable) & 2) ++scanPressB;
      }
      scanStable = buttons;
    }
    // The panel owns both switch edges until the lease ends.
    a = b = false;
  }
  if (a || b) {
    if (actions.busy() || actions.dragging()) inhibit(now);
    else if (actions.scrolling()) { actions.cancel(); motion.reset(); }
    else actions.cancel();
  }
  Mode oldMode = controls.mode();
  bool wasMuted = controls.muted();
  if (link.ready && motion.calibrated() && !locked && !neutralGesture.capturing() && imuOn && !imuFault) {
    if (!enabled) { inhibit(now); enabled = true; }
    controls.update(a, b, now, profile.holdMs);
    if (controls.mode() != oldMode) {
      actions.cancel();
      Cue cue = Cue::Resumed;
      if (controls.mode() == Mode::Pause || (controls.mode() == Mode::Pointer && autoSelected && autoClick.paused()))
        cue = Cue::Paused;
      if (controls.mode() == Mode::Scroll) cue = Cue::Scroll;
      announce(cue, now);
    }
    if (controls.muted() || wasMuted || controls.mode() != oldMode) motion.reset();
  }
  bool scrollGesture = actions.scrolling() && enabled && controls.armed() && !controls.muted()
      && !a && !b && !paletteInside && !neutralGesture.holding() && !neutralGesture.capturing();
  if (!autoAvailable(a, b) && !scrollGesture) autoClick.interrupt();
  serviceSensor(link, now, panelScan ? a : physicalA, panelScan ? b : physicalB);
  serviceReports(link, now, autoAvailable(a, b) && !physicalA && !physicalB);
  reportOverlay(link, now, panelScan ? a : physicalA, panelScan ? b : physicalB);
  if (forgetPending && (!link.ready || !controls.hasEdge())) {
    forgetPending = false;
    if (!forgetHost()) Serial.println("ERR clearing host");
  }
  indicate(link, now);
  serviceBuzzer(now);
  maybeSleep(now, link, a, b);
  ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(link.connected ? (imuIdle ? 21 : 15) : 40));
}
