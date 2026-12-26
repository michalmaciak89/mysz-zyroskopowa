#pragma once

#include "Motion.h"

enum class SampleResult { Waiting, Ready, Error };
bool startImu();
bool setImuIdle(bool idle);
void stopImu();
SampleResult readImu(Sample& sample);
