// Which games this build runs and what it's called (Makefile PACKAGE). Liftoff ships as two programs:
//   PACKAGE=12   "Liftoff"   - Pikmin 1 and 2 (liftoff.exe, Liftoff-<version>-windows.zip, ~/.local/share/liftoff)
//   PACKAGE=3    "Liftoff 3" - Pikmin 3 Deluxe (liftoff3.exe, Liftoff3-<version>-windows.zip, ~/.local/share/liftoff3),
//                with a start screen of its own (runtime/ui/launcher.mm: one game, its 3 in red flowers)
//   PACKAGE=all  (a source checkout's default) all three, as one program - the tests' build
// Each keeps its own data: on Windows next to its program, elsewhere in its own data folder.
#pragma once

#ifndef LIFTOFF_PACKAGE
#define LIFTOFF_PACKAGE 0
#endif

#if LIFTOFF_PACKAGE == 3
#define PKG_NAME "Liftoff 3"        // windows, message boxes, the start screen
#define PKG_FILE "Liftoff3"         // release files: <PKG_FILE>-<version>-windows.zip / -linux-x86_64.AppImage
#define PKG_DATA "liftoff3"         // Linux: $XDG_DATA_HOME/<PKG_DATA>
#define PKG_EXE "liftoff3"          // the program: liftoff3.exe, usr/bin/liftoff3 in the AppImage
#define PKG_TITLES 0x4u             // (1 << TITLE_PIKMIN3)
#elif LIFTOFF_PACKAGE == 12
#define PKG_NAME "Liftoff"
#define PKG_FILE "Liftoff"
#define PKG_DATA "liftoff"
#define PKG_EXE "liftoff"
#define PKG_TITLES 0x3u             // (1 << TITLE_PIKMIN1) | (1 << TITLE_PIKMIN2)
#else
#define PKG_NAME "Liftoff"
#define PKG_FILE "Liftoff"
#define PKG_DATA "liftoff"
#define PKG_EXE "liftoff"
#define PKG_TITLES 0x7u
#endif
#define PKG_ONE_GAME (PKG_TITLES == 0x1u || PKG_TITLES == 0x2u || PKG_TITLES == 0x4u)  // (a start screen for one)
