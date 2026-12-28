// SPDX-FileCopyrightText: 2026 Michał Maciak (pirAACi)
// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <stdint.h>

enum class Cue { Jack, Auto, Paused, Resumed, Scroll, NeutralStart, Tick, NeutralDone, Error };
void startBuzzer();
void playCue(Cue cue, uint32_t now);
void serviceBuzzer(uint32_t now);
void silenceBuzzer();
