// Which games this build runs and what it's called (Makefile PACKAGE). Spaceship ships as two programs:
//   PACKAGE=12   "Spaceship"   - Pikmin 1 and 2 (spaceship.exe, Spaceship-<version>-windows.zip, ~/.local/share/spaceship)
//   PACKAGE=3    "Spaceship 3" - Pikmin 3 Deluxe (spaceship3.exe, Spaceship3-<version>-windows.zip, ~/.local/share/spaceship3),
//                with a start screen of its own (runtime/ui/launcher.mm: one game, its 3 in red flowers)
//   PACKAGE=all  (a source checkout's default) all three, as one program - the tests' build
// Each keeps its own data: on Windows next to its program, elsewhere in its own data folder.
#pragma once

#ifndef SPACESHIP_PACKAGE
#define SPACESHIP_PACKAGE 0
#endif

#if SPACESHIP_PACKAGE == 3
#define PKG_NAME "Spaceship 3"        // windows, message boxes, the start screen
#define PKG_FILE "Spaceship3"         // release files: <PKG_FILE>-<version>-windows.zip / -linux-x86_64.AppImage
#define PKG_DATA "spaceship3"         // Linux: $XDG_DATA_HOME/<PKG_DATA>
#define PKG_EXE "spaceship3"          // the program: spaceship3.exe, usr/bin/spaceship3 in the AppImage
#define PKG_REPO "gminustwo/spaceship3"  // its GitHub repository: releases (runtime/update.c), bug reports (report.c)
#define PKG_TITLES 0x4u             // (1 << TITLE_PIKMIN3)
#elif SPACESHIP_PACKAGE == 12
#define PKG_NAME "Spaceship"
#define PKG_FILE "Spaceship"
#define PKG_DATA "spaceship"
#define PKG_EXE "spaceship"
#define PKG_REPO "gminustwo/spaceship"
#define PKG_TITLES 0x3u             // (1 << TITLE_PIKMIN1) | (1 << TITLE_PIKMIN2)
#else
#define PKG_NAME "Spaceship"
#define PKG_FILE "Spaceship"
#define PKG_DATA "spaceship"
#define PKG_EXE "spaceship"
#define PKG_REPO "gminustwo/spaceship"
#define PKG_TITLES 0x7u
#endif
#define PKG_ONE_GAME (PKG_TITLES == 0x1u || PKG_TITLES == 0x2u || PKG_TITLES == 0x4u)  // (a start screen for one)
