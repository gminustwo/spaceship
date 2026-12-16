# Spaceship on Linux (x86-64)

Spaceship comes as two AppImages, one per program:

| Program | Games | AppImage | Its folder |
|---|---|---|---|
| Spaceship | Pikmin 1 and Pikmin 2 | `Spaceship-<version>-linux-x86_64.AppImage` | `~/.local/share/spaceship` |
| Spaceship 3 | Pikmin 3 Deluxe | `Spaceship3-<version>-linux-x86_64.AppImage` | `~/.local/share/spaceship3` |

One game is enough: each game is set up and played on its own, from your own game files. The x86-64 AppImages are
played on a Steam Deck (SteamOS, RADV) and built in WSL2 (Ubuntu). Desktop Linux with other GPUs has had less testing:
reports are welcome.

## Steam Deck
The Steam Deck runs the x86-64 AppImages. Set a game up once in Desktop Mode; play it from Game Mode afterwards:

1. In Desktop Mode, copy the AppImage somewhere in your home folder (for example `~/Games/Spaceship/`). In Dolphin:
   right-click it -> Properties -> Permissions -> "Is executable" (or `chmod +x` in Konsole).
2. Copy your own game files (the folder holding `exefs` and `romfs`) onto the Deck or its SD card.
3. Start the AppImage. On the start screen pick the game, pick that folder under Game files folder, then **Set up game
   files**. It copies the game files into the program's folder (above) and builds the game's code for the Deck; that
   takes several minutes. Your copied game files can be deleted afterwards.
4. Add it to Steam: Steam (desktop) -> Games -> Add a Non-Steam Game to My Library -> Browse, set the file type to
   "All Files", pick the AppImage. It then shows up in Game Mode. For Pikmin 1 and 2 as separate library entries, add
   the Spaceship AppImage twice and give one the launch option `--title=spaceship1`, the other `--title=spaceship2`.
5. In Game Mode the Deck's controls arrive as Steam's Xbox controller: A confirms in menus. The Spaceship menu opens in
   game with View+Menu (Back+Start) or both stick presses together.

The Deck's 16:10 screen is filled: with Video -> Aspect ratio on Unlocked (the default), all three games show more
above and below than on a 16:9 screen, as wide as before, their HUDs kept in shape. On Fixed 16:9 the picture has
bars above and below instead.

To keep the game files on the SD card instead, move the program's folder there before the setup and leave a link in
its place (`ln -s /run/media/deck/<card name>/spaceship ~/.local/share/spaceship`). The folder picker is a desktop file
dialog, which is why the setup is done in Desktop Mode (in Game Mode, type the folder's path in **Or type its path**
with the on-screen keyboard instead). Each start writes a log in `user/logs` in the program's folder, named by its
date and time (the newest 10 are kept): attach the one from the session with the problem to bug reports.

Video -> **Show FPS** shows the frame rate and what a frame takes: the game's update, the drawing on the CPU and the
GPU. The largest is the limit: a lower internal resolution helps only when the GPU's is the largest.

## Running the AppImage
    chmod +x Spaceship-<version>-linux-x86_64.AppImage
    ./Spaceship-<version>-linux-x86_64.AppImage

Needs: a distribution with glibc 2.35 or newer (Ubuntu 22.04, Debian 12, Fedora 36, Arch, ...), a Vulkan 1.1 driver or
newer (Mesa RADV / ANV / NVK, or NVIDIA's), and a CPU with AVX2 (2013 or newer). The start screen asks for the folder
with your own game files and sets them up.

The folder picker is your desktop's file chooser: SDL asks the desktop portal (`xdg-desktop-portal` with a backend for
your desktop, such as `xdg-desktop-portal-gtk`, `-gnome` or `-kde`) and falls back to `zenity`. With neither installed
nothing opens: the start screen says so, and the log has the reason (`[launcher] the file picker didn't open: ...`).
Install one of them, type the path in **Or type its path**, or drag the folder onto the window.

Everything a program writes lives in its folder (`$XDG_DATA_HOME/spaceship` or `spaceship3`): game files (`extracted/`),
saves, settings (`user/spaceship.ini`), shader caches and logs (`user/logs`). Started from a folder that has
`extracted/` in it, that folder is used instead. `LARECOMP_DATA_ROOT=<dir>` uses another folder.

Controllers work as on Windows (SDL3, bundled): Xbox, PlayStation, Switch Pro / Joy-Con, 8BitDo and other pads,
plugged in or paired while the game runs. For SDL's own drivers (rumble, LEDs and gyro on PlayStation / Switch pads)
the user needs access to `/dev/hidraw*`, which most distributions give with Steam's udev rules (`steam-devices`, or
Steam installed). Started from Steam with Steam Input on, the game sees Steam's virtual Xbox controller.

If the AppImage won't start with a FUSE error, install your distribution's `fuse3` package, or run it with
`--appimage-extract-and-run`.

## Building from source
Ubuntu / Debian packages (other distributions: the same libraries under their names; SDL3 3.2 or newer):

    sudo apt install clang lld make pkg-config python3-venv libsdl3-dev libavformat-dev libavcodec-dev \
        libavutil-dev libswscale-dev libvulkan-dev libshaderc-dev libvulkan-memory-allocator-dev glslc vulkan-tools

Then from the repo root, with your game files in `extracted/<game>/` (`spaceship1`, `spaceship2`, `spaceship3`):

    python3 -m venv tools/venv && tools/venv/bin/pip install lz4 capstone unicorn
    make gen-all    # once: recompile the games whose files are there (the others are left out)
    make -j games   # the program and their game code libraries

Run `./build/spaceship` from the repo root: with `extracted/` in the starting folder it uses that folder for everything
(dev mode). `PACKAGE=12` or `PACKAGE=3` builds one of the two programs instead of the development build with all three.

## AppImages
Needs podman (`sudo apt install podman`).

    make appimage PACKAGE=12   # -> build/dist/Spaceship-<version>-linux-x86_64.AppImage
    make appimage PACKAGE=3    # -> build/dist/Spaceship3-<version>-linux-x86_64.AppImage

Everything is built in Ubuntu 22.04 containers (`tools/linux/Containerfile`), so the result runs on glibc 2.35+: SDL3,
an LGPL-only FFmpeg and shaderc from pinned sources (`tools/linux/build_deps.sh`), then the program against them
(`tools/linux/package.sh`). The game code generator (`tools/linux/gen_helper.sh`, PyInstaller) is frozen in a
container too. No game code goes in: the start screen's setup generates and compiles it on the player's machine
(`spaceshipgen`, `zig cc`). From Windows, the same works inside WSL2 (Ubuntu with podman installed; build from a copy of
the checkout on the WSL file system, not under `/mnt`).

An AppImage holds its program, `spaceshipgen/`, `zig/`, the start screen's font and the bundled libraries (SDL3, FFmpeg,
shaderc). Not bundled: glibc, libstdc++, the Vulkan loader and the GPU drivers (always the system's). No game files.

## Differences from Windows
- Platform layer `runtime/platform/linux.c`: the guest's memory is one read/write mapping (`MAP_NORESERVE`); crashes
  are caught with `sigaction` on an alternate stack and logged with a backtrace.
- The HLE / service tables are ELF sections found through the linker's `__start_` / `__stop_` symbols.
- Renderer: the Windows Vulkan code unchanged.
