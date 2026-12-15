# Liftoff

**Liftoff** runs *Pikmin 3 Deluxe* (Nintendo Switch, 2020) natively on a PC: the game's 32-bit ARM code is statically
recompiled to C, and its NVN drawing is translated to Vulkan. For *Pikmin 1* and *Pikmin 2*, see
[Open Nectar](https://github.com/SSunnKing/Open-Nectar---Pikmin-Native-PC-Mobile-Port), a native port of the GameCube
games.

> **No game files are included.** You need your own copy, version **1.1.3** (the game with its update), extracted: a
> folder holding `exefs` and `romfs`. Nothing from the game is in this repository.

Status (2026-12-14): in progress. The game's code runs: the system library starts, the services answer, the graphics
and the audio renderer are set up and the first frames are presented, but nothing playable yet.

## Building and running (Windows)

[docs/BUILD-windows.md](docs/BUILD-windows.md) has the tools. With the game in `extracted/liftoff3/`:

    make gen    # recompiles the game's code into generated/
    make        # the program and the game's library, in build/
    build/liftoff.exe    # the start screen; --play goes straight into the game

Saves are in `user/liftoff3/save`, settings in `user/liftoff.ini`.

## How it works

- `tools/lifter32.py` turns each 32-bit ARM instruction (with VFP and NEON) into C; `tools/test_lift32.py` checks it
  against Unicorn. `tools/gen32.py` finds the functions (the unwind table, calls, code addresses, jump tables) and writes
  each one as a C function.
- `runtime/arm32.c` runs a 32-bit game on a runtime made for 64-bit ones: its memory is the guest window's first 4 GB,
  and its system calls and calls of host functions have their arguments copied over (`runtime/sig32.inc`).
- `runtime/nvn` implements NVN on the host and draws with Vulkan, shaders translated from the Switch's GPU code.

## Credits and license

MIT (see [LICENSE](LICENSE)). Built on OrigamiRecomp, and through it TTYDRecomp, PrimeRecomp and LAS Recomp (Peiikai).
