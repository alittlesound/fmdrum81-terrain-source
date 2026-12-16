// Terrain engine. See terrain_engine.h; what differs from the module, and why, is in PORTING.md.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "terrain_engine.h"

#include <math.h>
#include <string.h>

#include "grids/resources.h"

namespace terrain {

using namespace grids;
using avrlib::U8U8MulShift8;

namespace {
// A SHORT note lasts as long as the module's trigger (1 ms) but at least this long, so instruments catch it.
const int kMinShortIsrs = Module::kIsrRate / 100;         // 10 ms
const int kButtonIsrs = Module::kIsrRate * 30 / 1000;     // a RESET press: 30 ms
const int kResetPulseIsrs = Module::kIsrRate * 2 / 1000;  // a Reset From note: a 2 ms pulse on RESET
const int kTicksPerQuarter = 24;                          // the CLOCK input at 24 ppqn (the module's resolution)

int64_t FloorDiv(int64_t a, int64_t b) { int64_t q = a / b; if ((a % b) && ((a < 0) != (b < 0))) --q; return q; }
int64_t FloorMod(int64_t a, int64_t b) { return a - FloorDiv(a, b) * b; }
}  // namespace

int EuclideanHits(uint8_t length_byte, uint8_t density) {
  const int length = EuclideanLength(length_byte);
  const uint32_t bits = pgm_read_dword(grids::lut_res_euclidean + (length - 1) * 32 + (density >> 3));
  int n = 0;
  for (int i = 0; i < length; i++) n += (bits >> i) & 1;
  return n;
}

int Preview(bool euclidean, const uint8_t* knobs, const uint8_t* density, int part, uint8_t* steps) {
  if (euclidean) {
    // pattern_generator.cc EvaluateEuclidean: the three lengths share the X, Y and Chaos inputs.
    const int length = EuclideanLength(knobs[part]);
    const uint32_t bits = pgm_read_dword(grids::lut_res_euclidean + (length - 1) * 32 + (density[part] >> 3));
    for (int i = 0; i < length; i++) steps[i] = (bits >> i) & 1 ? (i == 0 ? 2 : 1) : 0;
    return length;
  }
  for (int st = 0; st < grids::kStepsPerPattern; st++) {
    const uint8_t level = grids::PatternGenerator::ReadDrumMap(static_cast<uint8_t>(st), static_cast<uint8_t>(part), knobs[0], knobs[1]);
    const uint8_t threshold = ~density[part];
    steps[st] = level > threshold ? (level > 192 ? 2 : 1) : 0;
  }
  return grids::kStepsPerPattern;
}

Engine::Engine(double rate) {
  SetRate(rate);
  uint32_t seed = 0x2545F491u;
  for (int l = 0; l < kNumLfos; l++) lfo_[l].Seed(seed += 0x9E3779B9u);
  module_.Init(ModuleOptions());
  was_free_ = s_.free_clock;
}

void Engine::SetRate(double rate) { if (rate > 0) rate_ = rate; }

Options Engine::ModuleOptions() const {
  Options o;
  o.clock_resolution = CLOCK_RESOLUTION_24_PPQN;
  o.output_mode = s_.euclidean ? OUTPUT_MODE_EUCLIDEAN : OUTPUT_MODE_DRUMS;
  o.output_clock = false;
  o.tap_tempo = false;
  o.gate_mode = s_.gate;
  o.swing = s_.swing;
  return o;
}

void Engine::Set(const Settings& s) {
  s_ = s;
  for (int l = 0; l < kNumLfos; l++) {
    lfo_[l].dest = s.lfo[l].dest;
    lfo_[l].shape = s.lfo[l].shape;
    lfo_[l].mode = s.lfo[l].mode;
    lfo_[l].speed = s.lfo[l].speed;
    lfo_[l].amount = s.lfo[l].amount;
  }
  // The module's settings menu sets these straight into the pattern generator (grids.cc ScanPots).
  PatternGenerator& pg = module_.pattern_generator;
  pg.set_output_mode(s.euclidean ? OUTPUT_MODE_EUCLIDEAN : OUTPUT_MODE_DRUMS);
  pg.set_swing(s.swing);
  pg.set_gate_mode(s.gate);
}

void Engine::PressReset() { button_hold_ = kButtonIsrs; }

bool Engine::IsResetNote(uint8_t status, uint8_t velocity) const {
  if (s_.reset_from == 0) return false;
  const int type = status & 0xF0;
  if (type != 0x90 && type != 0x80) return false;
  (void)velocity;
  return s_.reset_from == 1 || (status & 0x0F) == s_.reset_from - 2;
}

void Engine::ResetNote(int offset) { (void)offset; reset_pulse_ = kResetPulseIsrs; }

// The song position in CLOCK ticks (24 a quarter note, times the speed). With swing on in Drums mode, the ticks of
// each eighth note's first half are stretched and its second half's squeezed, as the module's own clock does it
// (grids/clock.h Wrap): the amount comes from Chaos (pattern_generator.cc swing_amount).
double Engine::VirtualTicks(double ppq) const {
  // (A hair later than the exact position: an interrupt that falls on a tick, as they often do, counts as after it
  // whatever the rounding of the song position.)
  const double u = ppq * kTicksPerQuarter * kSpeedFactor[s_.speed] + 1e-6;
  if (!s_.swing || s_.euclidean) return u;
  const double k = U8U8MulShift8(value_[DEST_CHAOS], 42 + 1) / 128.0;
  const double g = floor(u / 12.0), r = u - 12.0 * g;
  const double first = 6.0 * (1.0 + k);
  const double vr = r < first ? r / (1.0 + k) : 6.0 + (r - first) / (1.0 - k);
  return 12.0 * g + vr;
}

// The song position jumped (play, a loop, a click on the ruler): put the pattern where the DAW is, as if the module
// had been clocked from the start of the song.
void Engine::Locate(double v) {
  const double n0 = floor(v);
  const double f = v - n0;
  int64_t n = static_cast<int64_t>(n0);
  // Within one interrupt after a tick counts as on it (the first interrupt can come a few frames into the block).
  const double per_isr = bpm_ / 60.0 * kTicksPerQuarter * kSpeedFactor[s_.speed] / Module::kIsrRate;
  if (f > per_isr * 1.01 + 1e-4) {
    ++n;                                // mid-tick: the next rising edge plays the next tick
    clock_level_ = f < 0.5;
  } else {
    clock_level_ = false;               // on a tick: its rising edge comes now
  }
  const int64_t steps = FloorDiv(n, grids::kPulsesPerStep);
  const uint8_t step = static_cast<uint8_t>(FloorMod(steps, grids::kStepsPerPattern));
  const uint8_t pulse = static_cast<uint8_t>(FloorMod(n, grids::kPulsesPerStep));
  // TickClock moves each Euclidean loop on when it leaves an even step: after `steps` steps, ceil(steps / 2) times.
  const int64_t sixteenths = -FloorDiv(-steps, 2);
  uint8_t euclid[kNumParts];
  const uint8_t lengths[kNumParts] = { value_[DEST_X], value_[DEST_Y], value_[DEST_CHAOS] };
  for (int i = 0; i < kNumParts; i++) euclid[i] = static_cast<uint8_t>(FloorMod(sixteenths, EuclideanLength(lengths[i])));
  module_.pattern_generator.Locate(step, pulse, euclid);
}

// Once a millisecond: the LFOs, and the CV inputs they move (grids.cc ScanPots reads the pots and CVs continuously).
void Engine::ControlRate(double ppq, double bpm, bool playing) {
  for (int d = 0; d < DEST_LAST; d++) sum_[d] = 0.f;
  for (int l = 0; l < kNumLfos; l++) {
    Lfo& L = lfo_[l];
    L.Step(0.001f, static_cast<float>(bpm), playing ? ppq : -1.0);
    if (L.dest > DEST_NONE && L.dest < DEST_LAST && s_.dest_on[L.dest]) sum_[L.dest] += L.value * L.amount * 0.01f;
  }
  // Each CV adds to its knob, as the module's input does.
  const float knobs[DEST_LAST] = { 0.f, s_.x, s_.y, s_.chaos, s_.fill[0], s_.fill[1], s_.fill[2], 0.f };
  for (int d = DEST_X; d <= DEST_FILL_HH; d++) value_[d] = KnobByte(knobs[d] + sum_[d] * 100.f);
  lfo_gate_ = sum_[DEST_RESET] > 0.f;

  // FREE: the tempo knob, times the speed (the module follows its CLOCK input below 40 BPM, so not lower).
  // DAW: below 40, so the module follows the CLOCK input the engine makes from the song position.
  int bpm_knob = 20;
  if (s_.free_clock) {
    bpm_knob = static_cast<int>(lround(s_.tempo * kSpeedFactor[s_.speed]));
    if (bpm_knob < 40) bpm_knob = 40;
    if (bpm_knob > 255) bpm_knob = 255;
  }
  const uint8_t density[kNumParts] = { value_[DEST_FILL_BD], value_[DEST_FILL_SD], value_[DEST_FILL_HH] };
  module_.Pots(value_[DEST_X], value_[DEST_Y], value_[DEST_CHAOS], density, static_cast<uint8_t>(bpm_knob));
}

void Engine::Isr(int offset, double ppq, bool playing, std::vector<MidiOut>& out) {
  if ((isr_count_++ & 7) == 0) ControlRate(ppq, bpm_, playing);

  Module::Inputs in;
  in.button = button_hold_ > 0;
  if (button_hold_ > 0) --button_hold_;
  in.reset = lfo_gate_ || reset_pulse_ > 0;
  if (reset_pulse_ > 0) --reset_pulse_;
  in.clock = false;
  if (!s_.free_clock && playing) {
    const double v = VirtualTicks(ppq);
    if (need_locate_ || fabs(v - last_v_) > 2.0) {
      ReleaseAll(offset, out);
      Locate(v);
      module_.SetClockLevel(clock_level_);
      need_locate_ = false;
    }
    last_v_ = v;
    in.clock = v - floor(v) < 0.5;
  }

  PatternGenerator& pg = module_.pattern_generator;
  const uint8_t state = module_.Isr(in);
  const bool boundary = module_.played_step();
  if (boundary) {
    shown_step_ = module_.played_step_index();
    for (int i = 0; i < kNumParts; i++) shown_euclid_[i] = pg.euclidean_step(i);
  }
  last_state_ = state;
  ++now_;
  Notes(offset, state, boundary, out);
}

void Engine::Process(int frames, double ppq, double bpm, bool playing, std::vector<MidiOut>& out) {
  if (bpm > 0) bpm_ = bpm;
  // Stopped (DAW clock), or the clock source changed: let go of the notes, and find the song position again.
  if (s_.free_clock != was_free_) {
    ReleaseAll(0, out);
    need_locate_ = true;
    was_free_ = s_.free_clock;
  }
  if (!s_.free_clock && !playing && was_playing_) {
    ReleaseAll(0, out);
    shown_step_ = -1;
  }
  if (!s_.free_clock && playing && !was_playing_) need_locate_ = true;
  was_playing_ = playing;
  running_ = s_.free_clock || playing;

  // The interrupts that fall in this block, each at the first frame at or after its time.
  const double frames_per_isr = rate_ / Module::kIsrRate;
  const double ppq_per_frame = bpm_ / 60.0 / rate_;
  for (int i = 0; i < frames; i++) {
    while (next_isr_ <= i) {
      Isr(i, ppq + next_isr_ * ppq_per_frame, playing, out);
      next_isr_ += frames_per_isr;
    }
  }
  next_isr_ -= frames;
}

// ---------------------------------------------------------------- notes

void Engine::NoteOn(int offset, int part, uint8_t velocity, std::vector<MidiOut>& out) {
  const int note = s_.note[part] & 0x7F, ch = s_.channel[part] & 0x0F;
  // One note-off for each note-on: a note already sounding on the same key and channel stops first.
  for (int p = 0; p < kNumParts; p++)
    if (held_note_[p] == note && held_channel_[p] == ch) NoteOff(offset, p, out);
  out.push_back({ offset, static_cast<uint8_t>(0x90 | ch), static_cast<uint8_t>(note), velocity });
  held_note_[part] = note;
  held_channel_[part] = ch;
  held_since_[part] = now_;
  ++notes_sent_;
}

void Engine::NoteOff(int offset, int part, std::vector<MidiOut>& out) {
  if (held_note_[part] < 0) return;
  out.push_back({ offset, static_cast<uint8_t>(0x80 | held_channel_[part]), static_cast<uint8_t>(held_note_[part]), 0 });
  held_note_[part] = -1;
}

void Engine::ReleaseAll(int offset, std::vector<MidiOut>& out) {
  for (int p = 0; p < kNumParts; p++) NoteOff(offset, p, out);
  prev_bits_ = 0;
}

// The module's three outputs, and their accents, as notes. A rising output starts a note. SHORT: it ends when the
// output falls (the 1 ms trigger), but not before 10 ms. GATE: it lasts until the next step.
// Accent: Drums mode's accent outputs; in Euclidean mode, the first step of each loop (the module's reset outputs).
void Engine::Notes(int offset, uint8_t state, bool boundary, std::vector<MidiOut>& out) {
  for (int p = 0; p < kNumParts; p++) {
    const bool bit = (state >> p) & 1, was = (prev_bits_ >> p) & 1;
    if (held_note_[p] >= 0) {
      if (s_.gate ? boundary : (!bit && now_ - held_since_[p] >= kMinShortIsrs)) NoteOff(offset, p, out);
    }
    if (bit && !was) {
      const bool accent = (state >> (3 + p)) & 1;
      NoteOn(offset, p, static_cast<uint8_t>(accent ? s_.vel_accent : s_.vel_normal), out);
    }
  }
  prev_bits_ = state & 0x07;
}

}  // namespace terrain
