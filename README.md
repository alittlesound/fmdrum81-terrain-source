# FMDrum81 and Terrain: source code

This repository holds the complete source code of two plug-ins by alittlesound studios LLC that are released
under the GNU General Public License, version 3:

| Plug-in | Version | Tag | What it is | Licence |
|---|---|---|---|---|
| [FMDrum81](FMDrum81/) | 1.4.2 | `fmdrum81-v1.4.2` | FM / virtual-analog drum machine based on the open-source LXR-02 firmware | GPL-3.0-only |
| [Terrain](Terrain/) | 1.1.1 | `terrain-v1.1.1` | Drum pattern generator based on the open-source Grids module code | GPL-3.0-or-later |

Both are built for macOS (VST3, Audio Unit, CLAP; Apple Silicon and Intel) and Windows (x64: VST3, CLAP).

This is the source of exactly those releases. Each later release is added as a new commit with its own tag, so
the source of every released version stays available.

## What is in here

```
FMDrum81/         the plug-in, its engine (engine/firmware: the ported LXR-02 firmware), tests, licence and notices
Terrain/          the plug-in, its engine (engine/grids, engine/avrlib), tests, licence and notices
tools/licence/    licence keys and demo mode, linked into both plug-ins
tools/cmake/      a small CMake helper both plug-ins use (release build or side-by-side test build)
LICENSE           the GNU General Public License, version 3
```

Who wrote what, and the licences of the third-party parts, are in each plug-in's `NOTICE.md`.

**Licences.** FMDrum81 is GPL-3.0-only, with the additional permission and terms in
[FMDrum81/engine/firmware/NOTICE.md](FMDrum81/engine/firmware/NOTICE.md). Terrain is GPL-3.0-or-later. The code in
`tools/` is released here under GPL-3.0-or-later. Third-party components (iPlug2, the VST 3 SDK, CLAP, NanoVG and the
fonts) keep their own permissive licences, listed in each plug-in's `NOTICE.md` and `licenses/` folder.

**Not official.** FMDrum81 is not official Erica Synths software, and Terrain is not made or supported by the maker of
the module it is based on. "Erica Synths", "LXR" and "LXR-02" are trademarks of Erica Synths; see the notices for
the terms on their use.

## Changes from the released files

- `FMDrum81/config.h` and `Terrain/config.h`: the released builds seal the small file that records a computer's
  activation with a private value (`ALS_LICENCE_SECRET`). That value is not published; these files use a placeholder
  instead. A plug-in built from this source works the same way, demo mode and licence keys included, but a computer
  that was activated with a released build has to be activated again with a self-built one.
- `tools/licence/*`: the header now states the GPL licence these files are released under here.
- This README, the top-level `LICENSE` and `.gitignore` were added.

## Building

Every build needs iPlug2 at commit `bae0ef8dae862d181e19abfbe38fcab24e36db8e`, in a folder named `iPlug2` next to
`FMDrum81` and `Terrain`, with its VST 3 and CLAP SDKs downloaded. The Mac build scripts fetch it for you.

### macOS

Needs the Xcode Command Line Tools (`xcode-select --install`), CMake and Ninja (`brew install cmake ninja`) and
Python 3.

```bash
./FMDrum81/build-mac.sh
```

```bash
./Terrain/build-mac.sh
```

Each builds a universal (Apple Silicon + Intel) VST3, Audio Unit and CLAP, signs it ad hoc, installs it in
`~/Library/Audio/Plug-Ins` and checks the Audio Unit with `auval`. (The released downloads are also signed with
alittlesound's Apple Developer ID; that signature is not part of the source.)

### Windows (x64)

Needs Visual Studio 2022 (Desktop development with C++), CMake, Ninja, Python 3 and Git for Windows (for Git Bash).
FMDrum81 also needs LLVM for Windows (x64; `clang-cl` and `llvm-objcopy`), which builds its engine copies.

In Git Bash, once:

```bash
git clone https://github.com/iPlug2/iPlug2.git iPlug2
git -C iPlug2 checkout bae0ef8dae862d181e19abfbe38fcab24e36db8e
(cd iPlug2/Dependencies/IPlug && ./download-vst3-sdk.sh && ./download-clap-sdks.sh)
```

Then, in this folder in an "x64 Native Tools Command Prompt for VS 2022", for FMDrum81:

```bat
cmake -S FMDrum81 -B build-win\FMDrum81 -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl -DIPLUG2_DIR=%CD%\iPlug2 -DIPLUG_DEPLOY_PLUGINS=OFF
cmake --build build-win\FMDrum81 --target FMDrum81-vst3 FMDrum81-clap
```

and the same with `Terrain` for Terrain. The plug-ins are in `build-win/<Name>/out`; copy the `.vst3` folder to
`C:\Program Files\Common Files\VST3` and the `.clap` file to `C:\Program Files\Common Files\CLAP`.

### Tests

FMDrum81's engine tests are in `FMDrum81/tests` and `FMDrum81/engine/test`; Terrain's run with
`Terrain/tests/run_tests.sh`. The licence code's tests are in `tools/licence/tests`.

## Copyright

FMDrum81 and Terrain plug-in code and `tools/`: Copyright (C) 2026 alittlesound studios LLC. Engine code: see each
plug-in's `NOTICE.md`. This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY;
see the GNU General Public License for more details.
