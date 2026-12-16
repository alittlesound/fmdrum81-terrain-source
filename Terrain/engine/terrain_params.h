// Terrain: the engine's settings, option lists and LFO tables, shared by the engine, the plug-in and the tests.
// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TERRAIN_PARAMS_H_
#define TERRAIN_PARAMS_H_

namespace terrain {

static const int kNumParts = 3;                    // BD, SD, HH: the module's three outputs
static const char* const kPartNames[kNumParts] = { "BD", "SD", "HH" };

// LFO destinations: the module's CV inputs. In Euclidean mode the first three are the loop lengths (the module's
// X, Y and Chaos inputs set them), and the panel names them so.
enum Destination {
  DEST_NONE, DEST_X, DEST_Y, DEST_CHAOS, DEST_FILL_BD, DEST_FILL_SD, DEST_FILL_HH, DEST_RESET,
  DEST_LAST
};
static const char* const kDestNames[DEST_LAST] = {
  "None", "Map X", "Map Y", "Chaos", "Fill BD", "Fill SD", "Fill HH", "Reset"
};
static const char* const kDestNamesEuclidean[DEST_LAST] = {
  "None", "Length BD", "Length SD", "Length HH", "Fill BD", "Fill SD", "Fill HH", "Reset"
};

enum Shape { SHAPE_SINE, SHAPE_TRIANGLE, SHAPE_SQUARE, SHAPE_SAW, SHAPE_SH, SHAPE_LAST };
static const char* const kShapeNames[SHAPE_LAST] = { "Sine", "Triangle", "Square", "Saw", "S&H" };

// No audio-rate mode: the module reads its CV inputs a few hundred times a second, and its pattern changes once
// a step.
enum LfoMode { MODE_FREE, MODE_SYNC, MODE_LAST };
static const char* const kLfoModeNames[MODE_LAST] = { "Free", "Sync" };

static const int kNumLfos = 8;

// Tempo-synced cycle lengths in quarter notes, slowest first (as on the other plug-ins).
struct Division { const char* name; float beats; };
static const Division kDivisions[] = {
  { "8 bars", 32.0f }, { "4 bars", 16.0f }, { "2 bars", 8.0f }, { "1 bar", 4.0f },
  { "1/2.", 3.0f }, { "1/2", 2.0f }, { "1/4.", 1.5f }, { "1/2T", 4.0f / 3.0f },
  { "1/4", 1.0f }, { "1/8.", 0.75f }, { "1/4T", 2.0f / 3.0f }, { "1/8", 0.5f },
  { "1/16.", 0.375f }, { "1/8T", 1.0f / 3.0f }, { "1/16", 0.25f }, { "1/16T", 1.0f / 6.0f },
  { "1/32", 0.125f },
};
static const int kNumDivisions = sizeof(kDivisions) / sizeof(kDivisions[0]);

static const float kFreeMinHz = 0.02f, kFreeMaxHz = 30.0f;
static const float kDefaultLfoSpeed = 50.0f;
static const float kDefaultLfoAmount = 50.0f;

// Clock speed: the pattern (32 steps) lasts two bars, one bar or half a bar.
static const char* const kSpeedNames[3] = { "1/2\xC3\x97", "1\xC3\x97", "2\xC3\x97" };   // 1/2× 1× 2×
static const float kSpeedFactor[3] = { 0.5f, 1.0f, 2.0f };

// MIDI note names as Logic and Live show them: 60 = C3, 36 = C1.
inline const char* NoteLetter(int note) {
  static const char* const kNotes[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
  return kNotes[note % 12];
}

}  // namespace terrain

#endif  // TERRAIN_PARAMS_H_
