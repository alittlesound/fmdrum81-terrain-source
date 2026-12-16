// Terrain engine: the module (terrain_module.h) driven by the DAW, with eight LFOs on its CV inputs, and its three
// outputs turned into MIDI notes. No plug-in framework code: tests/engine_test.cc runs it on its own.
// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TERRAIN_ENGINE_H_
#define TERRAIN_ENGINE_H_

#include <stdint.h>
#include <vector>

#include "lfo.h"
#include "terrain_module.h"
#include "terrain_params.h"

namespace terrain {

struct LfoSettings {
  int dest = DEST_NONE, shape = SHAPE_SINE, mode = MODE_FREE;
  float speed = kDefaultLfoSpeed, amount = kDefaultLfoAmount;   // 0..100
};

// Everything on the panel, as the plug-in's parameters have it.
struct Settings {
  float x = 50.f, y = 50.f, chaos = 0.f;           // 0..100 (in Euclidean mode: the three loop lengths)
  float fill[kNumParts] = { 50.f, 50.f, 50.f };    // 0..100
  int tempo = 120;                                 // FREE clock, BPM (40..240)
  bool free_clock = false;                         // false: follow the DAW
  int speed = 1;                                   // 0: ½×, 1: 1×, 2: 2×
  bool euclidean = false, swing = false, gate = false;
  int note[kNumParts] = { 36, 38, 42 };
  int channel[kNumParts] = { 9, 9, 9 };            // 0..15 (shown as 1..16)
  int vel_normal = 96, vel_accent = 127;
  int reset_from = 0;                              // 0: off, 1: any channel, 2..17: channels 1..16
  bool dest_on[DEST_LAST] = { true, true, true, true, true, true, true, true };
  LfoSettings lfo[kNumLfos];
};

struct MidiOut { int offset; uint8_t status, data1, data2; };

// The knob value (0..100) as the module's 8-bit ADC reading.
inline uint8_t KnobByte(float v) {
  const float b = v * 2.55f + 0.5f;
  return b <= 0.f ? 0 : (b >= 255.f ? 255 : static_cast<uint8_t>(b));
}
// A Euclidean loop's length for a knob byte (grids/pattern_generator.cc).
inline int EuclideanLength(uint8_t b) { return (b >> 3) + 1; }

// The pattern the panel draws for a part: 32 steps (Drums: the map's step levels against the fill; 0 = none,
// 1 = a hit, 2 = an accent; Chaos left out) or one Euclidean loop (its length; the first step is the accent).
// knobs: X, Y and Chaos as the module reads them (in Euclidean mode, the three lengths). Returns the length.
int Preview(bool euclidean, const uint8_t* knobs, const uint8_t* density, int part, uint8_t* steps);
int EuclideanHits(uint8_t length_byte, uint8_t density);

class Engine {
 public:
  explicit Engine(double rate = 44100.0);

  void SetRate(double rate);
  void Set(const Settings& s);

  // The panel's RESET button (held for 30 ms, so the module's button debouncing sees it).
  void PressReset();
  // A MIDI note-on for the Reset From channel? The plug-in hands those to Reset() and passes the rest through.
  bool IsResetNote(uint8_t status, uint8_t velocity) const;
  void ResetNote(int offset);

  // One host block. ppq: song position at its first frame (quarter notes); bpm: tempo; playing: the transport
  // runs. Notes go to out with their frame offsets, in order.
  void Process(int frames, double ppq, double bpm, bool playing, std::vector<MidiOut>& out);
  // Note-offs for every note still held (bypass, the plug-in going away), at the given offset.
  void ReleaseAll(int offset, std::vector<MidiOut>& out);

  // ---- for the panel (read after Process, on the audio thread)
  int ShownStep() const { return shown_step_; }        // the step last played (Drums) or -1 when stopped
  int ShownEuclideanStep(int part) const { return shown_euclid_[part]; }
  bool Running() const { return running_; }
  uint8_t Value(int dest) const { return value_[dest]; }   // the CV inputs as the module reads them now (DEST_X..DEST_FILL_HH)
  float ModSum(int dest) const { return sum_[dest]; }      // the LFOs aimed at a destination, added (-n..n)
  float LfoPhase(int l) const { return static_cast<float>(lfo_[l].phase); }
  float LfoValue(int l) const { return lfo_[l].value; }
  int64_t NotesSent() const { return notes_sent_; }

  // For the tests: the module's outputs at the last interrupt.
  uint8_t LastState() const { return last_state_; }
  Module& module() { return module_; }

 private:
  void ControlRate(double ppq, double bpm, bool playing);
  void Isr(int offset, double ppq, bool playing, std::vector<MidiOut>& out);
  double VirtualTicks(double ppq) const;
  void Locate(double v);
  void Notes(int offset, uint8_t state, bool boundary, std::vector<MidiOut>& out);
  void NoteOn(int offset, int part, uint8_t velocity, std::vector<MidiOut>& out);
  void NoteOff(int offset, int part, std::vector<MidiOut>& out);
  Options ModuleOptions() const;

  Settings s_;
  Module module_;
  Lfo lfo_[kNumLfos];
  double rate_ = 44100.0;
  double next_isr_ = 0.0;          // when the next interrupt is due, in frames from the block start
  uint32_t isr_count_ = 0;
  int64_t now_ = 0;                // interrupts since the start
  double bpm_ = 120.0;

  // inputs
  bool clock_level_ = false;
  bool need_locate_ = true;
  bool was_playing_ = false;
  double last_v_ = 0.0;
  bool lfo_gate_ = false;
  int reset_pulse_ = 0;            // interrupts left of a Reset From note's pulse
  int button_hold_ = 0;            // interrupts left of a RESET press
  bool was_free_ = false;

  // what the module reads now
  uint8_t value_[DEST_LAST] = {};
  float sum_[DEST_LAST] = {};
  uint8_t last_state_ = 0;
  uint8_t prev_bits_ = 0;

  // notes held: the note and channel each part's note-on used, and when it started
  int held_note_[kNumParts] = { -1, -1, -1 };
  int held_channel_[kNumParts] = { 0, 0, 0 };
  int64_t held_since_[kNumParts] = { 0, 0, 0 };
  int64_t notes_sent_ = 0;

  int shown_step_ = -1;
  int shown_euclid_[kNumParts] = { -1, -1, -1 };
  bool running_ = false;
};

}  // namespace terrain

#endif  // TERRAIN_ENGINE_H_
