# Liftoff

**Liftoff** runs *Pikmin 1*, *Pikmin 2* (Nintendo Switch, 2023) and *Pikmin 3 Deluxe* (Nintendo Switch, 2020) natively on
a PC, as **Liftoff 1**, **Liftoff 2** and **Liftoff 3**: the games' code is statically recompiled. It comes as two programs:
**Liftoff** for Pikmin 1 and 2, and **Liftoff 3** for Pikmin 3 Deluxe, each with its own start screen, saves and settings.
Either one sets up only the games you have. Pikmin 1 and 2 draw with
Vulkan themselves (Nintendo's Hagi library), which runs on the computer's graphics driver; Pikmin 3 Deluxe draws with the
Switch's NVN, translated to Vulkan.

> **No game files are included.** You need your own copies - Pikmin 1 and 2 version **1.1.0**, Pikmin 3 Deluxe version
> **1.1.3** (each game with its update) - extracted: a folder holding `exefs` and `romfs`. One game is enough: the others'
> bubbles just wait for their files. Nothing from the games is in this repository.

Status (2026-12-15):
- Pikmin 1 and 2 boot and reach play (Pikmin 1: day 1 at The Impact Site; Pikmin 2: day 1 in the Valley of Repose), with
  sound, movies and saves; 60 to 144 fps with the pictures in between.
- Pikmin 3 Deluxe boots, plays its movies and reaches play in its areas, with sound and saves; 4K, ultrawide screens
  (the HUD at the window's sides), button prompts for the controller in use, and 60, 90, 120 or 144 fps with pictures
  between the game's (its world steps 30 times a second). Cheats: stop the clock.
- All three: *Gamma* in the Video tab brightens or darkens the game's midtones (1.00 is the game's own picture).
- All three fill a 16:10 screen (a Steam Deck's 1280 x 800): the view as wide as on 16:9 and taller, the HUD kept in
  shape in the middle 16:9 band. [docs/linux.md](docs/linux.md) has the Linux AppImages and the Steam Deck.

The start screen has a bubble for each game: its number is spelled in flowers when it's ready to play, in buds when its
game code needs building again, in leaves until you add your own game files.

## Building and running (Windows)

[docs/BUILD-windows.md](docs/BUILD-windows.md) has the tools. With the games in `extracted/liftoff1/`,
`extracted/liftoff2/` and `extracted/liftoff3/`:

    make gen-all    # recompiles the games' code into generated/
    make games      # the program and each game's library, in build/
    build/liftoff.exe    # the start screen; --play --title=liftoff1 (liftoff2, liftoff3) goes straight into a game

`gen-all` and `games` take the games whose files are in `extracted/` and leave the others out (they say so). That build
runs all three games in one program; the two release programs are `make PACKAGE=12` (Liftoff, `build/pkg12/liftoff.exe`)
and `make PACKAGE=3` (Liftoff 3, `build/pkg3/liftoff3.exe`), packed by `make dist PACKAGE=12` / `PACKAGE=3` (Windows) and
`make appimage PACKAGE=12` / `PACKAGE=3` (Linux).

Saves are in `user/<game>/save`, settings in `user/liftoff.ini`, next to each program (Linux: `~/.local/share/liftoff`
and `~/.local/share/liftoff3`).

## Texture packs

Pikmin 1 and 2 still draw the GameCube's textures, so packs made for the GameCube and Wii games in Dolphin work: put the
pack's folder in `mods/` (PNG or DDS, named `tex1_...`). The Mods tab turns them on and off, can load a pack ahead of time,
and *Dump textures* saves what the game draws to `dump/<game>/` under the names a pack uses. Where the games come with a
sharper picture of their own, a pack's is drawn instead. Pikmin 3 Deluxe's textures are replaced by files named after its
own (`tex_<width>x<height>_<key>`, as *Dump textures* names them), any size.

## Button prompts

The buttons the games show - in menus, in messages and on their Controls pages - are drawn for whatever you used last:
Xbox, PlayStation, Switch, GameCube and Wii Remote buttons, keyboard keys or mouse buttons, after your own bindings. The
Controls tab's *Button icons* picks one for good. They're drawn for 4K screens. In menus A or Cross confirms; in play the
buttons sit where the Switch has them.

## How it works

- `tools/gen.py` turns Pikmin 1 and 2's ARM64 code into C, `tools/gen32.py` Pikmin 3 Deluxe's 32-bit ARM code;
  `tools/patches.py` and gen32's `HOOKS` have the few places the runtime steps in, by game.
- `runtime/ui/liftoff_ui.mm` draws the start screen's flowers, leaves and bubbles; the grounds behind them are read from
  your own game files.
- `runtime/title.c` lists the games. Each has its own library; Pikmin 1 and 2 share the SDK module's code.
- `runtime/hle/gvk.c` is Pikmin 1 and 2's Vulkan: they were built on Nintendo's Hagi library, which draws what the GameCube
  and Wii code asks for with Vulkan, so its calls go to the computer's driver instead of being translated.
- `runtime/arm32.c` and `runtime/nvn` run Pikmin 3 Deluxe: its 32-bit addresses, system calls and NVN graphics.

## Credits and license

MIT (see [LICENSE](LICENSE)). Built on OrigamiRecomp, and through it TTYDRecomp, PrimeRecomp and LAS Recomp (Peiikai).
