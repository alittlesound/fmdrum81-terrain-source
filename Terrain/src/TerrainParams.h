// Terrain - the plug-in's parameters: their order (saved in projects: only ever add at the end) and how each is shown.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cmath>
#include <cstdio>
#include "terrain_params.h"
#include "lfo.h"

namespace terrainplug {

using namespace terrain;

enum EParams {
  kMapX = 0,           // Drums: map X; Euclidean: BD loop length (the module's X input does both)
  kMapY,               // ... map Y; SD loop length
  kChaos,              // ... chaos (or the swing amount when Swing is on); HH loop length
  kFillBD, kFillSD, kFillHH,
  kTempo,              // FREE clock, BPM
  kClock,              // 0: DAW, 1: FREE
  kSpeed,              // ½×, 1×, 2×
  kMode,               // 0: Drums, 1: Euclidean
  kSwing,
  kNotes,              // 0: Short, 1: Gate
  kNoteBD, kNoteSD, kNoteHH,
  kChanBD, kChanSD, kChanHH,
  kVelNormal, kVelAccent,
  kResetFrom,          // 0: off, 1: any channel, 2..17: channels 1..16
  kResetButton,              // the RESET button
  kLfoFirst,
  kDestOnFirst = kLfoFirst + kNumLfos * 5,
  kNumParams = kDestOnFirst + DEST_LAST - 1
};

enum ELfoField { kLfoDest = 0, kLfoShape, kLfoMode, kLfoSpeed, kLfoAmount, kLfoFields };
inline int LfoParam(int lfo, int field) { return kLfoFirst + lfo * kLfoFields + field; }
inline int DestOnParam(int dest) { return kDestOnFirst + dest - 1; }       // dest 1 .. DEST_LAST - 1
inline int FillParam(int part) { return kFillBD + part; }
inline int NoteParam(int part) { return kNoteBD + part; }
inline int ChanParam(int part) { return kChanBD + part; }
// The knob a destination moves (-1 for Reset, a gate).
inline int DestKnobParam(int dest) { return dest >= DEST_X && dest <= DEST_FILL_HH ? kMapX + dest - DEST_X : -1; }
inline int KnobDest(int idx) { return idx >= kMapX && idx <= kFillHH ? DEST_X + idx - kMapX : -1; }

inline const char* DestName(int dest, bool euclidean) {
  return dest >= 0 && dest < DEST_LAST ? (euclidean ? kDestNamesEuclidean[dest] : kDestNames[dest]) : "";
}

// "C1 · 36": a note as Logic and Live name it, and its number.
inline void NoteText(int note, char* buf, int len) {
  snprintf(buf, len, "%s%d \xC2\xB7 %d", NoteLetter(note), note / 12 - 2, note);
}

inline void SpeedText(double speed, int mode, char* buf, int len) {
  const float x = (float)speed * 0.01f;
  if (mode == MODE_SYNC) snprintf(buf, len, "%s", kDivisions[DivisionIndex(x)].name);
  else snprintf(buf, len, "%.2f Hz", FreeHz(x));
}

inline const char* SpeedCaption(int mode) { return mode == MODE_SYNC ? "DIVISION" : "SPEED"; }

}  // namespace terrainplug
