# Spaceship

[![release](https://img.shields.io/github/v/release/gminustwo/spaceship?filter=v%2A&sort=semver&display_name=tag&label=release&color=orange)](https://github.com/gminustwo/spaceship/releases/latest)
[![downloads](https://img.shields.io/github/downloads/gminustwo/spaceship/total?label=downloads&color=brightgreen)](https://github.com/gminustwo/spaceship/releases)
[![Buy Me a Coffee](https://img.shields.io/badge/Buy%20Me%20a%20Coffee-support-FFDD00?logo=buymeacoffee&logoColor=black)](https://buymeacoffee.com/rengar)

**Spaceship** runs *Pikmin 1* and *Pikmin 2* (Nintendo Switch, 2023) natively on Windows, Linux and the Steam Deck: the
games' code is statically recompiled, not emulated. Its sibling **[Spaceship 3](https://github.com/gminustwo/spaceship3)**
runs *Pikmin 3 Deluxe*; both are built from this source.

> **No game files are included.** You need your own copy of Pikmin 1 or Pikmin 2 (or both), version **1.1.0** (each game
> with its update), extracted: a folder holding `exefs` and `romfs`. One game is enough. Nothing from the games is in this
> repository or its downloads.

## Playing

1. Download the newest release from [Releases](https://github.com/gminustwo/spaceship/releases/latest):
   `Spaceship-<version>-windows.zip` (unzip it anywhere and start `spaceship.exe`) or
   `Spaceship-<version>-linux-x86_64.AppImage` (Linux and the Steam Deck: [docs/linux.md](docs/linux.md)).
2. On the start screen pick the game's bubble, then the folder with your game's `exefs` and `romfs`, then **Set up game
   files**. Spaceship copies them and builds the game's code for your computer, once: a few minutes.
3. Press Play. New versions show up on the start screen and install themselves; your saves, settings and game files stay.

The start screen has a bubble for each game: its number is spelled in flowers when it's ready to play, in buds when its
game code needs building again, in leaves until you add your game files. `spaceship.exe --title=spaceship1` (or
`spaceship2`) starts with that game picked, `--play` goes straight into it: one Steam shortcut per game.

Saves, settings and logs are in `user/` next to the program (Linux: `~/.local/share/spaceship/user`).

## What it does

- Both games reach play with sound, movies and saves.
- 60, 90, 120 or 144 fps, with pictures drawn between the games' own.
- Any resolution up to 4K; ultrawide screens (21:9, 32:9) and the Steam Deck's 16:10 filled, the HUD kept in shape.
- *Gamma* in the Video tab brightens or darkens the games' midtones (1.00 is the games' own picture).
- Controllers: Xbox, PlayStation, Switch, GameCube and Wii Remote layouts, keyboard and mouse, rebinding; the buttons
  the games show are drawn for what you used last (below).
- Texture packs (below) and cheats.

### Texture packs

Pikmin 1 and 2 still draw the GameCube's textures, so packs made for the GameCube and Wii games in Dolphin work: put the
pack's folder in `mods/` (PNG or DDS, named `tex1_...`). The Mods tab turns them on and off, can load a pack ahead of time,
and *Dump textures* saves what the game draws to `dump/<game>/` under the names a pack uses. Where the games come with a
sharper picture of their own, a pack's is drawn instead.

### Button prompts

The buttons the games show - in menus, in messages and on their Controls pages - are drawn for whatever you used last:
Xbox, PlayStation, Switch, GameCube and Wii Remote buttons, keyboard keys or mouse buttons, after your own bindings. The
Controls tab's *Button icons* picks one for good. They're drawn for 4K screens. In menus A or Cross confirms; in play the
buttons sit where the Switch has them.

## Reporting a problem

Bugs go to [Issues](https://github.com/gminustwo/spaceship/issues/new?template=bug_report.yml) (Pikmin 3 Deluxe's to
[Spaceship 3's](https://github.com/gminustwo/spaceship3/issues)); ideas and requests to
[Discussions > Feature Requests](https://github.com/gminustwo/spaceship/discussions/categories/feature-requests).

**Attach the log of the play session where the problem happened.** Every start of Spaceship writes a new log, named by
the date and time it started (`spaceship_2026-12-04_09-56-39.log`), and keeps the newest 10: a later start doesn't
overwrite it, but if you played again after the problem, the newest log is from that later start - pick the one from the
session where it happened, by its date and time.

- **Windows**: the `user\logs` folder next to `spaceship.exe`
- **Steam Deck / Linux**: `~/.local/share/spaceship/user/logs`

Your home folder is written as `~` (`%USERPROFILE%` on Windows) in it, so you can attach it as it is. **Report a bug** in
Spaceship's menu (F1, or Back+Start on a controller) opens the form with your answers filled in, and the log's folder
beside it.

## Building from source

[docs/BUILD-windows.md](docs/BUILD-windows.md) has the tools (Linux: [docs/linux.md](docs/linux.md)). With the games in
`extracted/spaceship1/`, `extracted/spaceship2/` and `extracted/spaceship3/`:

    make gen-all    # recompiles the games' code into generated/
    make games      # the program and each game's library, in build/
    build/spaceship.exe    # the start screen; --play --title=spaceship1 (spaceship2, spaceship3) goes straight into a game

`gen-all` and `games` take the games whose files are in `extracted/` and leave the others out (they say so). That build
runs all three games in one program; the two release programs are `make PACKAGE=12` (Spaceship, `build/pkg12/spaceship.exe`)
and `make PACKAGE=3` (Spaceship 3, `build/pkg3/spaceship3.exe`), packed by `make dist PACKAGE=12` / `PACKAGE=3` (Windows)
and `make appimage PACKAGE=12` / `PACKAGE=3` (Linux).

### How it works

- `tools/gen.py` turns Pikmin 1 and 2's ARM64 code into C, `tools/gen32.py` Pikmin 3 Deluxe's 32-bit ARM code;
  `tools/patches.py` and gen32's `HOOKS` have the few places the runtime steps in, by game.
- `runtime/ui/spaceship_ui.mm` draws the start screen's flowers, leaves and bubbles; the grounds behind them are read from
  your own game files.
- `runtime/title.c` lists the games, `runtime/package.h` which of them each program runs. Each game has its own library;
  Pikmin 1 and 2 share the SDK module's code.
- `runtime/hle/gvk.c` is Pikmin 1 and 2's Vulkan: they were built on Nintendo's Hagi library, which draws what the GameCube
  and Wii code asks for with Vulkan, so its calls go to the computer's driver instead of being translated.
- `runtime/arm32.c` and `runtime/nvn` run Pikmin 3 Deluxe: its 32-bit addresses, system calls and NVN graphics.

## Credits and license

MIT (see [LICENSE](LICENSE)). Built on OrigamiRecomp, and through it TTYDRecomp, PrimeRecomp and LAS Recomp (Peiikai).
Pikmin is a trademark of Nintendo; Spaceship isn't affiliated with or endorsed by Nintendo.
