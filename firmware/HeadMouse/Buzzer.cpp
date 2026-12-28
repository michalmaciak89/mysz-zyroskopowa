// SPDX-FileCopyrightText: 2026 Michał Maciak (pirAACi)
// SPDX-License-Identifier: MPL-2.0
#include <Arduino.h>
#include "Buzzer.h"

namespace {
struct Pattern { uint16_t first, second, duration; };
Pattern pattern{};
enum class Phase { Silent, First, Gap, Second };
Phase phase = Phase::Silent;
uint32_t since = 0;
}

void startBuzzer() {
  digitalWrite(D3, LOW);
  pinMode(D3, OUTPUT);
}

void silenceBuzzer() {
  if (phase != Phase::Silent) noTone(D3);
  digitalWrite(D3, LOW);
  phase = Phase::Silent;
}

void playCue(Cue cue, uint32_t now) {
  silenceBuzzer();
  switch (cue) {
    case Cue::Jack:    pattern = {1900,    0,  65}; break;
    case Cue::Auto:    pattern = {1900, 1900,  65}; break;
    case Cue::Paused:  pattern = {1300,    0, 180}; break;
    case Cue::Resumed: pattern = {1300, 2500,  70}; break;
    case Cue::Scroll:  pattern = {2500, 1300,  70}; break;
    case Cue::NeutralStart: pattern = {1800, 1800, 180}; break;
    case Cue::Tick: pattern = {1800, 0, 35}; break;
    case Cue::NeutralDone: pattern = {1700, 2900, 160}; break;
    case Cue::Error: pattern = {600, 600, 250}; break;
  }
  phase = Phase::First;
  since = now;
  tone(D3, pattern.first, pattern.duration);
}

void serviceBuzzer(uint32_t now) {
  if (phase == Phase::Silent) return;
  if (phase == Phase::Gap) {
    if (now - since < 85) return;
    tone(D3, pattern.second, pattern.duration);
    since = now;
    phase = Phase::Second;
  } else if (now - since >= pattern.duration) {
    bool another = phase == Phase::First && pattern.second;
    silenceBuzzer();
    if (another) {
      phase = Phase::Gap;
      since = now;
    }
  }
}
