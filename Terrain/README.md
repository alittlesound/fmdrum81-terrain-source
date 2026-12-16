# Terrain 1.1.1 for macOS and Windows

Topographic drum pattern generator: a MIDI effect that plays kick, snare and hat notes from a map of drum patterns,
or three Euclidean loops, in time with the song. Eight LFOs. VST3, Audio Unit (MIDI FX) and CLAP; Apple Silicon and
Intel, macOS 11 or later.

Its pattern engine is the open-source code of a Eurorack topographic drum sequencer, ported with as few changes as
possible and checked against the original, step for step (`tests/compare_original.cc`).

- **Map X, Map Y**: move across the map of drum patterns; the pattern view shows where you are and the bar it
  plays. **Chaos** adds random variation, new each bar. **Fill** sets how many hits each drum plays.
- **Euclidean mode**: the top three knobs become the three loops' lengths (1 to 32 sixteenths) and the fills their
  number of hits, spread evenly.
- **Swing** (Drums mode): the second sixteenth of each eighth comes late; Chaos sets how late.
- **Notes**: Short (10 ms) or Gate (a step long). **MIDI out**: a note and channel per drum (C1, D1, F#1 on
  channel 10 to start with), and the velocities of ordinary hits and accents.
- **Clock**: DAW (in time with the song while it plays, at ½, 1 or 2 times the speed) or Free (its own tempo,
  running even when the DAW is stopped).
- **Reset** button, and **Reset from**: MIDI notes on a channel you pick send the pattern back to its first step.
  Other MIDI passes through to the instrument.
- **LFOs**: in a drawer under the panel (click **LFOs**). They reach the module's CV inputs: Map X, Map Y, Chaos
  (the loop lengths in Euclidean mode), the three fills and Reset. The names in the drawer's bar switch all the
  LFOs aimed at a control off and on; numbered squares next to a knob show which LFOs move it (grey: switched off).
- **Live modulation**: while the DAW runs the plug-in, a light dot rides each modulated knob's ring where its LFOs
  push it now, over a faint band showing how far they can reach; a dot rides each LFO's shape button.

![Terrain](docs/terrain.png)

Install: see [INSTALL-mac.txt](INSTALL-mac.txt) (where it goes in Logic and in Ableton Live). Build it yourself:
`./build-mac.sh` (needs the Xcode Command Line Tools, CMake and Ninja). Tests without a DAW: `tests/run_tests.sh`.

Windows (64-bit Windows 10 or 11, VST3 and CLAP): see [INSTALL-windows.txt](INSTALL-windows.txt) (in Ableton Live,
load the VST3 on a MIDI track and set another track's MIDI From to it). It is built and tested by
`.github/workflows/terrain-windows.yml` (MSVC; the engine tests run there too).

Licence: GPL-3.0 ([LICENSE](LICENSE)), because the pattern engine it is built on is GPL; third-party code and
credits: [NOTICE.md](NOTICE.md).
