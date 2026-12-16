// Terrain: one modulation LFO, stepped once a millisecond. Output -1..+1. The same LFO as the other plug-ins
// (Mist's lfo.h) without the audio-rate mode.
// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TERRAIN_LFO_H_
#define TERRAIN_LFO_H_

#include <math.h>
#include <stdint.h>

#include "terrain_params.h"

namespace terrain {

inline float FreeHz(float speed01) { return kFreeMinHz * powf(kFreeMaxHz / kFreeMinHz, speed01); }
inline int DivisionIndex(float speed01) { return static_cast<int>(speed01 * (kNumDivisions - 1) + 0.5f); }

struct Lfo {
  // Settings.
  int dest = DEST_NONE, shape = SHAPE_SINE, mode = MODE_FREE;
  float speed = kDefaultLfoSpeed;    // 0..100
  float amount = kDefaultLfoAmount;  // 0..100

  // State.
  double phase = 0.0;   // 0..1
  float held = 0.0f;    // sample and hold value
  uint32_t random = 1;
  float value = 0.0f;

  void Seed(uint32_t seed) { random = seed; held = NextRandom(); phase = 0.0; value = 0.0f; }

  float NextRandom() {
    random = random * 1664525u + 1013904223u;
    return static_cast<float>(random >> 8) * (2.0f / 16777216.0f) - 1.0f;
  }

  // dt: seconds since the last call; bpm: tempo; song_beats: the song position while the transport runs, else < 0.
  void Step(float dt, float bpm, double song_beats) {
    const float x = speed * 0.01f;
    if (mode == MODE_SYNC && song_beats >= 0.0) {
      const double cycles = song_beats / kDivisions[DivisionIndex(x)].beats;
      const double next = cycles - floor(cycles);
      if (next < phase - 0.5) held = NextRandom();
      phase = next;
      value = Shape01(static_cast<float>(phase));
      return;
    }
    value = Shape01(static_cast<float>(phase));
    const float hz = mode == MODE_SYNC ? bpm / 60.0f / kDivisions[DivisionIndex(x)].beats : FreeHz(x);
    phase += static_cast<double>(hz) * dt;
    if (phase >= 1.0) {
      phase -= floor(phase);
      held = NextRandom();
    }
  }

  float Shape01(float p) const {
    switch (shape) {
      case SHAPE_TRIANGLE: return p < 0.25f ? 4.0f * p : (p < 0.75f ? 2.0f - 4.0f * p : 4.0f * p - 4.0f);
      case SHAPE_SQUARE: return p < 0.5f ? 1.0f : -1.0f;
      case SHAPE_SAW: return 2.0f * p - 1.0f;
      case SHAPE_SH: return held;
      default: return sinf(6.28318530718f * p);
    }
  }
};

}  // namespace terrain

#endif  // TERRAIN_LFO_H_
