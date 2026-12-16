# Terrain engine: how the module's code was ported

The pattern engine is the module's own code (`grids/` in <https://github.com/pichenettes/eurorack>, with the AVR
library it uses, <https://github.com/pichenettes/avril> at `276b2887e4110ca913294fcbb313163dfb28a448`). There is no
MPC version of this module, so the reference is the original code itself. Every change is in
[engine-changes.diff](engine-changes.diff); this note says why.

## What changed in the module's files

- **One engine per plug-in instance.** On the module the pattern generator, the clock and avrlib's random generator
  are classes of static members (one of each per program). A DAW can run several copies of the plug-in at once, on
  different threads, so they became ordinary objects: `static` removed from their members, the out-of-class
  definitions of the statics removed, and the members start at zero as the statics did. `Random::` calls in
  `pattern_generator.cc` became calls to the generator's own `random_` (seeded with the module's first value, 0x21).
- **Settings from the plug-in.** `PatternGenerator::Init` took the settings byte from the EEPROM and counted
  power-ons there (the factory-test behaviour of the first five power-ons). It now takes the settings from the
  plug-in, and the power-on count is the one after the factory test (normal behaviour). `LoadSettings` and
  `SaveSettings` are gone.
- **Additions for the plug-in**, which change nothing the module does: `ReadDrumMap` is public (the panel draws the
  map's pattern with it); `Locate` puts the pattern where the DAW's song position is after a jump; `pulse()`,
  `euclidean_step()` and `options()` read state for the panel.
- **avrlib/op.h**: the module builds the AVR assembly versions of the arithmetic (`USE_OPTIMIZED_OP`). Elsewhere
  op.h has the same arithmetic in C, so the define is now only made when compiling for an AVR. The C versions of
  the three functions Grids uses (`U8Mix`, `U8U8MulShift8`, `U8U8Mul`) compute exactly what the assembly does.
  The C section had never been compiled: `U24Sub` named a variable `sum` that is called `difference` there, a
  compile error on any other processor. It is fixed (Grids doesn't use the function).
- **grids/resources.cc** (Windows only): MSVC rejects an empty array, so with MSVC the unused
  `lookup_table_table` gets one null entry. Nothing changes on the Mac.
- **avr/pgmspace.h, avrlib/resources_manager.h, grids/hardware_config.h**: stand-ins. The tables are ordinary
  constant arrays; the resource manager and the module's pins, ADC and serial port aren't used.

## The module's main loop

`grids.cc` (the module's program: its 8 kHz timer interrupt and its pot scanning) is `terrain_module.h`, with the
hardware taken out: inputs come in as levels, the knobs as the ADC's 8-bit values, and the outputs go back as the
byte the module writes to its eight jacks. Left out: the settings menu (a long press on the button; the plug-in has
buttons for these), tap tempo, MIDI clock in, the LEDs.

`tests/compare_original.cc` runs the unchanged originals (`tests/reference/`, with only the op.h define above
changed so they build on a Mac, and `grids.cc`'s interrupt and pot-scanning code copied as it is) next to the Mac
version, 8000 times a simulated second for 40 minutes of changing knobs, settings, outside and internal clocks,
RESET pulses and button presses: the outputs must be the same every time.

## Around the module (the Mac's own)

`terrain_engine.cc`, which the comparison doesn't cover and `tests/engine_test.cc` tests:

- **DAW clock.** The module runs at its own rate (8000 interrupts a second) inside each host block. With the DAW
  clock, the engine makes the CLOCK input the module would get from a 24 ppqn clock (high for the first half of
  each tick) from the song position, so the pattern lines up with the song: step 1 on each bar (at 1×). When the
  song position jumps, the pattern is put where it would be had the module been clocked from the start of the song.
  Speed ½× and 2× scale the clock. The FREE clock is the module's own (the tempo knob, times the speed).
- **Swing on the DAW clock.** The module swings only its internal clock. With the DAW clock the engine stretches
  and squeezes the CLOCK ticks of each eighth note the same way (`clock.h` Wrap), by the same amount (Chaos).
- **LFOs** add to the knobs, as the module's CV inputs add to its pots, and are read once a millisecond. An LFO
  aimed at Reset is a gate on the RESET input (high while the LFOs aimed there add up to more than zero).
- **MIDI.** A rising output starts a note on its drum's note and channel, at the velocity for accents when that
  drum's accent output (Drums) or loop-start output (Euclidean) is high too. Short notes end when the output falls
  (the module's 1 ms trigger) but not before 10 ms, so instruments catch them; Gate notes last until the next step.
  Notes on the Reset From channel make a 2 ms pulse on RESET and aren't passed on; other MIDI passes through.
  Stopping the transport, a jump or a change of clock ends every note.
