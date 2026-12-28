// SPDX-FileCopyrightText: 2026 Michał Maciak (pirAACi)
// SPDX-License-Identifier: MPL-2.0
#include <Arduino.h>
#include <Wire.h>
#include <LSM6DS3.h>
#include "Imu.h"

namespace {
constexpr uint8_t address = 0x6A;
LSM6DS3 imu(I2C_MODE, address);

bool readBytes(uint8_t reg, uint8_t* out, size_t size) {
  Wire1.beginTransmission(address);
  Wire1.write(reg);
  if (Wire1.endTransmission() || Wire1.requestFrom(address, size) != size) return false;
  for (size_t i = 0; i < size; ++i) out[i] = Wire1.read();
  return true;
}

bool writeByte(uint8_t reg, uint8_t value) {
  Wire1.beginTransmission(address);
  Wire1.write(reg);
  Wire1.write(value);
  return Wire1.endTransmission() == 0;
}

int16_t wordAt(const uint8_t* data) {
  return static_cast<int16_t>(data[0] | (uint16_t(data[1]) << 8));
}
}

bool startImu() {
  imu.settings.gyroRange = 245;
  imu.settings.accelRange = 2;
  if (imu.beginCore() != IMU_SUCCESS) return false;
  Wire1.setClock(400000);
  uint8_t id = 0;
  return readBytes(0x0F, &id, 1) && id == 0x6A
      && writeByte(0x12, 0x44)  // BDU and auto-increment
      && writeByte(0x10, 0x40)  // 104 Hz, +/-2 g
      && writeByte(0x11, 0x40)  // 104 Hz, 8.75 mdps/LSB
      && writeByte(0x0D, 0x02); // gyro data-ready on INT1
}

void stopImu() {
  Wire1.end();
  pinMode(PIN_WIRE1_SDA, INPUT);
  pinMode(PIN_WIRE1_SCL, INPUT);
  digitalWrite(PIN_LSM6DS3TR_C_POWER, LOW);
}

bool setImuIdle(bool idle) {
  // XL_HM_MODE and G_HM_MODE select normal/low-power at 52 Hz.
  uint8_t rate = idle ? 0x30 : 0x40;
  return writeByte(0x10, rate) && writeByte(0x11, rate)
      && writeByte(0x15, idle ? 0x10 : 0) && writeByte(0x16, idle ? 0x80 : 0);
}

SampleResult readImu(Sample& sample) {
  uint8_t status;
  if (!readBytes(0x1E, &status, 1)) return SampleResult::Error;
  if (!(status & 0x02)) return SampleResult::Waiting;
  uint8_t frame[12];
  if (!readBytes(0x22, frame, sizeof(frame))) return SampleResult::Error;
  for (int i = 0; i < 3; ++i) {
    sample.gyro[i] = imu.calcGyro(wordAt(frame + 2 * i));
    sample.accel[i] = imu.calcAccel(wordAt(frame + 6 + 2 * i));
  }
  return SampleResult::Ready;
}
