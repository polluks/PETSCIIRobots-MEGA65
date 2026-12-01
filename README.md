# Attack of the PETSCII Robots - MEGA65 Port

Ported to the MEGA65 from the Amiga version (https://github.com/zeropolis79/PETSCIIRobots-Amiga).

## Features
- **VIC-IV Display**: 40-column, 16-bit character/text mode with separate colour RAM and palette registers ($D100-$D3FF) for Amiga-like visuals. Screen RAM lives in extended chip RAM so it does not overlap the program's BSS.
- **Raw screen loading**: Intro, Game and GameOver screens are loaded from `introscreen.iff`, `gamescreen.iff` and `gameover.iff`. The `.iff` names are historical; the port copies the raw screen data into extended RAM.
- **Audio**: MOD music is played through the [peppito](https://github.com/M3wP/Manche) MOD playback driver via the MEGA65 audio DMA (multiplier, divider and crossbar registers). The MOD files are loaded from the D81 and sequenced by peppito at 50 Hz. Sound effects use a SID voice through the MEGA65 audio crossbar, and `playNote()` uses the 45GS02 hardware multiplier.
- **peppito**: The MOD driver is based on peppito by Daniel England (Ecclestial Solutions, https://github.com/M3wP/Manche). It uses 45GS02 instructions and is integrated for builds with the current cc65 `mega65` target; `DEF_PEP_SHOWRASTER` is set to `0` so the player does not toggle the border colour for raster timing.
- **Dual Compiler Support**: Builds with **oscar64** (`oscar64`) as the default compiler, with optional **cc65** (`cl65`) support (older toolchains fall back to the C64 target).
- **D81 Disk Image Generation**: Packaged onto a `.d81` disk with `cc1541`, then verified with VICE's `c1541`.

## Requirements
- **oscar64** (default): `oscar64 -tm=mega65`, for example with `-i=/usr/local/include/oscar64 -i=include -i=include/mega65`.
- **cc65 with the `mega65` target** (current upstream master; the `V2.19` release tag predates the target). Check with `cl65 --list-targets | grep mega65`. Older toolchains fall back to the C64 target and are not recommended, and then link with `c64.lib`.
- **cc1541 4.0 or newer with D81 support** (4.2 recommended) for D81 creation.
- **VICE `c1541`** to verify the resulting disk directory.

The bundled `lib/libmega65.a` was built from MEGA65 libc with an older cc65. `mega65.cfg` provides a zeropage alias so the archive links with current cc65. The MOD playback driver (`src/peppito.s`) is assembled with the current cc65 `mega65` target; the optional oscar64 and old-cc65 builds keep the built-in music engine. New code should prefer the `mega65` target runtime.

## Required game assets

The binary assets are not tracked in this repository. Copy the following files into `assets/` before building a disk image:

- Maps: `level-a`, `level-b`, `level-c`, `level-d`, `level-e`, `level-f`, `level-g`, `level-h`, `level-i`, `level-j`, `level-k`, `level-l`, `level-m`, `level-n`
- Screens: `introscreen.iff`, `gamescreen.iff`, `gameover.iff`
- Music/SFX: `mod.soundfx`, `mod.metal heads`, `mod.win`, `mod.lose`, `mod.get psyched`, `mod.metallic bop`, `mod.robot attack`, `mod.rushin in`

Run `make fetch-assets` to download the maps, raw screens and MOD files from the upstream Amiga repository. Use `make ASSET_DIR=/path/to/assets` if the files live elsewhere. The maps and screens are required at runtime; the MOD files are packaged and loaded, but sample playback is still a work in progress.

## Building

### Build with oscar64 (default):
```bash
make
```
This builds `PETRobots.prg` and `PETRobots.d81`. The D81 contains the program plus every asset listed above.

### Build with cc65:
```bash
make COMPILER=cc65
```

### Build a release image:
```bash
make release
```
This writes and verifies `release/PETRobots.d81`.

### Verify the disk image manually:
```bash
c1541 -attach PETRobots.d81 -list
```
If the tools are not on `PATH`, override them, for example `make C1541=/usr/sbin/c1541 CC1541=/usr/local/bin/cc1541`.

### Clean:
```bash
make clean
```
This also removes `release/`.

## Running
On MEGA65 hardware or in an emulator such as Xemu (`xmega65`):
- Mount `PETRobots.d81`; the game starts automatically from `AUTOBOOT.C65`.
- Alternatively, run `PETRobots.prg` if the assets are already present on the mounted disk.

## Controls
- **Movement**: `I` `J` `K` `L` or Joystick Port 2
- **Fire**: `W` `A` `S` `D`
- **Actions**:
  - `Z`: Search
  - `M`: Move
  - `Space`: Use item
  - `1`: Cycle weapon
  - `2`: Cycle item
  - `Tab`: Live Map
  - `ESC`: Pause
  - `F6`: Toggle Music

## Credits
- **peppito MOD playback driver**: Daniel England, Ecclestial Solutions (https://github.com/M3wP/Manche), LGPL release. Integrated into this port via `src/peppito.s` and the `PLATFORM_MODULE_BASED_AUDIO` build path.
- **Original game**: Attack of the PETSCII Robots, Amiga version by zeropolis79 (https://github.com/zeropolis79/PETSCIIRobots-Amiga), ported to the MEGA65 with cc65.
