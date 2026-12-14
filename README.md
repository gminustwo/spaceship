# StarshipRecomp

**StarshipRecomp** (working name) runs *Pikmin 1* and *Pikmin 2* (Nintendo Switch, 2023) natively on a PC: the games'
code is statically recompiled, and their own Vulkan drawing runs on the computer's graphics driver. *Pikmin 3 Deluxe*
is planned.

> **No game files are included.** You need your own copies, version **1.1.0** of each (the game with its update),
> extracted: a folder holding `exefs` and `romfs`. Nothing from the games is in this repository.

Status (2026-12-13): both games boot and reach play (Pikmin 1: day 1 at The Impact Site; Pikmin 2: day 1 in the Valley
of Repose), with sound, movies and saves. The start screen and menus are still the ones of the port this started from.

## Building and running (Windows)

[docs/BUILD-windows.md](docs/BUILD-windows.md) has the tools. With the games in `extracted/pikmin1/` and
`extracted/pikmin2/`:

    make gen-all    # recompiles the games' code into generated/
    make games      # the program and each game's library, in build/
    build/starshiprecomp.exe --play --title=pikmin1    # or pikmin2

Saves are in `user/<game>/save`, settings in `user/starshiprecomp.ini`.

## How it works

- `tools/gen.py` turns each game's ARM64 code into C; `tools/patches.py` has the few instructions changed, by game.
- `runtime/title.c` lists the games. Each has its own library; they share the SDK module's code.
- `runtime/hle/gvk.c` is the games' Vulkan: they were built on Nintendo's Hagi library, which draws what the GameCube
  and Wii code asks for with Vulkan, so its calls go to the computer's driver instead of being translated.

## Credits and license

MIT (see [LICENSE](LICENSE)). Built on OrigamiRecomp, and through it TTYDRecomp, PrimeRecomp and LAS Recomp (Peiikai).
