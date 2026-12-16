# Terrain - copyright, licence and trademark notice

Terrain is free software under the **GNU General Public License, version 3 or later**; the text is in
[LICENSE](LICENSE). It comes with no warranty. Its source code is at <https://github.com/alittlesound/fmdrum81-terrain-source>
(folder `Terrain`).

## Who wrote what

- **Pattern engine** (`engine/grids`): Copyright 2011-2012 Emilie Gillet, GPL-3.0 or later, from
  <https://github.com/pichenettes/eurorack> (`grids/`). The changes for the Mac (one engine per plug-in instance,
  settings from the plug-in instead of the EEPROM) are listed in [engine/engine-changes.diff](engine/engine-changes.diff)
  and explained in [engine/PORTING.md](engine/PORTING.md).
- **AVR library** (`engine/avrlib`: `base.h`, `op.h`, `random.h`): Copyright 2009 Emilie Gillet, GPL-3.0, from
  <https://github.com/pichenettes/avril> (commit `276b2887e4110ca913294fcbb313163dfb28a448`, the one the module's
  code uses), with the changes listed in the same file.
- **Terrain** (the module's main loop for the Mac in `engine/terrain_module.h`, based on the module's `grids.cc`;
  the DAW clock, LFOs and MIDI notes in `engine/terrain_engine.*`; this plug-in and its user interface): Copyright
  2026 alittlesound, GPL-3.0 or later.

## Not official, not affiliated

Terrain is an independent project, based on the open-source code of a Eurorack drum sequencer module. It is not
made, approved or supported by the module's maker, and its panel is its own design.

## Third-party components in the plug-in

| Component | Licence | Text |
|---|---|---|
| iPlug2 (plug-in framework) | zlib-style | [licenses/iPlug2-LICENSE.txt](licenses/iPlug2-LICENSE.txt) |
| Steinberg VST 3 SDK | MIT | [licenses/VST3_SDK-LICENSE.txt](licenses/VST3_SDK-LICENSE.txt) |
| CLAP | MIT | [licenses/CLAP-LICENSE.txt](licenses/CLAP-LICENSE.txt) |
| NanoVG (drawing) | zlib | [licenses/NanoVG-LICENSE.txt](licenses/NanoVG-LICENSE.txt) |
| Titillium Web font | SIL Open Font License 1.1 | [licenses/TitilliumWeb-OFL.txt](licenses/TitilliumWeb-OFL.txt) |

VST is a trademark of Steinberg Media Technologies GmbH. Audio Units is a trademark of Apple Inc.
