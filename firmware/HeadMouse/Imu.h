// SPDX-FileCopyrightText: 2026 Michał Maciak (pirAACi)
// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "Motion.h"

enum class SampleResult { Waiting, Ready, Error };
bool startImu();
bool setImuIdle(bool idle);
void stopImu();
SampleResult readImu(Sample& sample);
