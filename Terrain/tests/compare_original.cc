// Terrain: checks that the Mac engine's module (engine/terrain_module.h on the ported engine/grids/) behaves exactly
// like the original code.
//
// The original (tests/reference/: Emilie Gillet's grids/ and avrlib/, unchanged apart from the two op.h lines
// PORTING.md lists, driven by grids.cc's own interrupt code) and the Mac version get the same inputs, 8000 times a
// simulated second: the knobs and CVs (X, Y, Chaos, the three fills, tempo), the settings (Drums or Euclidean,
// swing, gate mode, clock resolution), the CLOCK input from an outside clock or the internal one, RESET pulses and
// RESET button presses. Their outputs (the byte the module writes to its eight jacks) must be the same every time.
#include <stdint.h>
#include <stdio.h>

#include "reference/grids_driver.h"
#include "terrain_module.h"

static uint32_t g_rand = 12345;
static uint32_t Rand() { g_rand = g_rand * 1103515245u + 12345u; return g_rand >> 8; }

static uint8_t OptionsByte(int resolution, bool drums, bool swing, bool gate) {
  grids::Options o;
  o.clock_resolution = static_cast<grids::ClockResolution>(resolution);
  o.output_mode = drums ? grids::OUTPUT_MODE_DRUMS : grids::OUTPUT_MODE_EUCLIDEAN;
  o.output_clock = false;
  o.tap_tempo = false;
  o.gate_mode = gate;
  o.swing = swing;
  return o.pack();
}

int main() {
  int failures = 0;
  const int kScenarios = 40;
  const long kIsrsPerScenario = 8000L * 60;    // a minute each
  const uint8_t first = OptionsByte(2, true, false, false);
  RefInit(first);
  terrain::Module mac;
  {
    grids::Options o; o.unpack(first);
    mac.Init(o);
  }
  long total = 0, hits = 0, resets = 0, presses = 0;
  int ext_scenarios = 0, int_scenarios = 0;
  for (int sc = 0; sc < kScenarios && failures < 10; sc++) {
    // Settings for this stretch (the module's settings menu changes them while it runs).
    const bool drums = Rand() % 3 != 0, swing = Rand() % 2, gate = Rand() % 3 == 0;
    const int resolution = Rand() % 3;
    const uint8_t ob = OptionsByte(resolution, drums, swing, gate);
    RefOptions(ob);
    {
      grids::Options o; o.unpack(ob);
      mac.pattern_generator.set_output_mode(o.output_mode);
      mac.pattern_generator.set_swing(o.swing);
      mac.pattern_generator.set_gate_mode(o.gate_mode);
    }
    // Clock: outside (tempo knob down) or internal; the outside clock's period in interrupts, with some jitter.
    const bool external = sc % 2 == 0;
    external ? ext_scenarios++ : int_scenarios++;
    const int period = 20 + Rand() % 400;
    uint8_t tempo_adc = external ? Rand() % 18 : 40 + Rand() % 216;   // 20..39 BPM = follow CLOCK
    uint8_t knobs[6];
    for (int k = 0; k < 6; k++) knobs[k] = Rand() & 0xff;
    long next_edge = 0;
    bool clock_high = false;
    int reset_left = 0, button_left = 0;
    for (long t = 0; t < kIsrsPerScenario; t++) {
      // The pots and CVs, read between interrupts (ScanPots runs in the main loop).
      if (Rand() % 200 == 0) {
        knobs[Rand() % 6] = Rand() & 0xff;
        if (!external && Rand() % 20 == 0) tempo_adc = 40 + Rand() % 216;
      }
      const uint8_t density[3] = { knobs[3], knobs[4], knobs[5] };
      const uint8_t bpm = avrlib::U8U8MulShift8(tempo_adc, 220) + 20;
      RefPots(knobs[0], knobs[1], knobs[2], density, tempo_adc);
      mac.Pots(knobs[0], knobs[1], knobs[2], density, bpm);
      // CLOCK: square wave, half high.
      if (t >= next_edge) {
        clock_high = !clock_high;
        next_edge = t + (clock_high ? period / 2 : period - period / 2) + (Rand() % 3) - 1;
      }
      // RESET pulses and button presses, now and then.
      if (reset_left == 0 && Rand() % 40000 == 0) { reset_left = 5 + Rand() % 50; resets++; }
      if (button_left == 0 && Rand() % 60000 == 0) { button_left = 150 + Rand() % 400; presses++; }
      const bool reset = reset_left > 0, button = button_left > 0;
      if (reset_left) reset_left--;
      if (button_left) button_left--;
      const bool clk = external ? clock_high : false;
      const uint8_t a = RefIsr(clk, reset, button);
      const uint8_t b = mac.Isr({ clk, reset, button });
      total++;
      if (a & 7) hits++;
      if (a != b) {
        if (failures < 10) printf("FAIL scenario %d interrupt %ld: original %02x, Mac %02x\n", sc, t, a, b);
        failures++;
        break;
      }
    }
  }
  printf("compare_original: %ld interrupts (%d scenarios on an outside clock, %d on the internal one), %ld with a "
         "drum output high, %ld RESET pulses, %ld button presses: %s\n",
         total, ext_scenarios, int_scenarios, hits, resets, presses, failures ? "DIFFERENT" : "identical");
  return failures ? 1 : 0;
}
