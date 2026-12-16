// Terrain: the module's main program (grids/grids.cc) for one plug-in instance: its timer interrupt (clock and reset
// inputs, the RESET button, the 1 ms triggers) and its pot scanning, on the pattern generator and clock in grids/.
//
// The code is grids.cc's, with the hardware taken out: the inputs come in as levels, the knobs as the 8-bit values
// the module's ADC would read, and the outputs go back as the byte the module writes to its shift register. What is
// left out, and why, is in engine/PORTING.md (the settings menu, tap tempo, MIDI clock in, the LEDs).
// tests/compare_original.cc runs this and the unchanged grids.cc code side by side and checks they agree.
//
// Copyright 2012 Emilie Gillet (grids.cc); Mac version 2026 alittlesound.
// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TERRAIN_MODULE_H_
#define TERRAIN_MODULE_H_

#include "avrlib/op.h"
#include "grids/clock.h"
#include "grids/pattern_generator.h"

namespace terrain {

using grids::Clock;
using grids::Options;
using grids::PatternGenerator;
using grids::PatternGeneratorSettings;

class Module {
 public:
  // The timer interrupt runs at 8 kHz (grids.cc: F_CPU / 32 / kUpdatePeriod).
  static const int kIsrRate = 8000;

  // grids.cc's Init() and main(), with the settings the plug-in chose instead of the EEPROM's.
  void Init(const Options& options) {
    pattern_generator.Init(options);
    clock.Init();
    clock.Update(120, pattern_generator.clock_resolution());
  }

  // What the module's jacks and button see during one interrupt. clock and reset: the CLOCK and RESET inputs are
  // high. button: the RESET/TAP button is held.
  struct Inputs {
    bool clock;
    bool reset;
    bool button;
  };

  // grids.cc ScanPots(), outside the settings menu: the 8-bit knob values (the module's ADC reading, already
  // inverted the way ScanPots inverts it) and the tempo knob in BPM (below 40 = follow the CLOCK input).
  void Pots(uint8_t x, uint8_t y, uint8_t randomness, const uint8_t* density, uint8_t bpm) {
    if (bpm != clock.bpm() && !clock.locked()) {
      clock.Update(bpm, pattern_generator.clock_resolution());
    }
    PatternGeneratorSettings* settings = pattern_generator.mutable_settings();
    settings->options.drums.x = x;
    settings->options.drums.y = y;
    settings->options.drums.randomness = randomness;
    settings->density[0] = density[0];
    settings->density[1] = density[1];
    settings->density[2] = density[2];
  }

  // grids.cc's timer interrupt (ISR TIMER2_COMPA_vect): one call per 1/8000 s. Returns the outputs (the shift
  // register byte: see the table at the top of grids/pattern_generator.h).
  uint8_t Isr(const Inputs& in) {
    played_step_ = false;
    ++switch_debounce_prescaler_;
    if (switch_debounce_prescaler_ >= 10) {
      HandleTapButton(in.button);
      switch_debounce_prescaler_ = 0;
    }
    HandleClockResetInputs(in);
    pattern_generator.IncrementPulseCounter();
    return pattern_generator.state();
  }

  // Terrain additions, for the plug-in (they change nothing the module does):
  // the CLOCK input's level as last read (set when the DAW's song position jumps, so the jump makes no edge)...
  void SetClockLevel(bool high) {
    previous_inputs_ = high ? (previous_inputs_ | grids::INPUT_CLOCK) : (previous_inputs_ & ~grids::INPUT_CLOCK);
  }
  // ...and whether the last interrupt played a step (evaluated the pattern at a step's first pulse), and which.
  bool played_step() const { return played_step_; }
  uint8_t played_step_index() const { return played_step_index_; }

  PatternGenerator pattern_generator;
  Clock clock;

 private:
  void Played() {
    if (pattern_generator.pulse() == 0) {
      played_step_ = true;
      played_step_index_ = pattern_generator.step();
    }
  }

  enum SwitchState {
    SWITCH_STATE_JUST_PRESSED = 0xfe,
    SWITCH_STATE_PRESSED = 0x00,
    SWITCH_STATE_JUST_RELEASED = 0x01,
    SWITCH_STATE_RELEASED = 0xff
  };

  // grids.cc HandleClockResetInputs(), without the MIDI input (the plug-in takes its clock from the DAW).
  void HandleClockResetInputs(const Inputs& in) {
    static const uint8_t ticks_granularity[] = { 6, 3, 1 };
    uint8_t inputs_value = (in.clock ? grids::INPUT_CLOCK : 0) | (in.reset ? grids::INPUT_RESET : 0);
    uint8_t num_ticks = 0;
    uint8_t increment = ticks_granularity[pattern_generator.clock_resolution()];

    // CLOCK
    if (clock.bpm() < 40 && !clock.locked()) {
      if ((inputs_value & grids::INPUT_CLOCK) && !(previous_inputs_ & grids::INPUT_CLOCK)) {
        num_ticks = increment;
      }
      if (!(inputs_value & grids::INPUT_CLOCK) && (previous_inputs_ & grids::INPUT_CLOCK)) {
        pattern_generator.ClockFallingEdge();
      }
    } else {
      clock.Tick();
      clock.Wrap(swing_amount_);
      if (clock.raising_edge()) {
        num_ticks = increment;
      }
      if (clock.past_falling_edge()) {
        pattern_generator.ClockFallingEdge();
      }
    }

    // RESET
    if ((inputs_value & grids::INPUT_RESET) && !(previous_inputs_ & grids::INPUT_RESET)) {
      pattern_generator.Reset();
      if (pattern_generator.factory_testing() ||
          clock.bpm() >= 40 ||
          clock.locked()) {
        Played();
        pattern_generator.Retrigger();
        clock.Reset();
      }
    }
    previous_inputs_ = inputs_value;

    if (num_ticks) {
      swing_amount_ = pattern_generator.swing_amount();
      Played();
      pattern_generator.TickClock(num_ticks);
    }
  }

  // grids.cc HandleTapButton(), with tap tempo off (the plug-in has no tap tempo) and no settings menu.
  void HandleTapButton(bool held) {
    switch_state_ = switch_state_ << 1;
    if (!held) {
      switch_state_ |= 1;
    }
    if (switch_state_ == SWITCH_STATE_JUST_PRESSED) {
      if (!pattern_generator.tap_tempo()) {
        pattern_generator.Reset();
        if (pattern_generator.factory_testing() ||
            clock.bpm() >= 40 ||
            clock.locked()) {
          clock.Reset();
        }
      }
    }
  }

  int8_t swing_amount_ = 0;
  uint8_t previous_inputs_ = 0;
  uint8_t switch_debounce_prescaler_ = 0;
  uint8_t switch_state_ = 0xff;
  bool played_step_ = false;
  uint8_t played_step_index_ = 0;
};

}  // namespace terrain

#endif  // TERRAIN_MODULE_H_
