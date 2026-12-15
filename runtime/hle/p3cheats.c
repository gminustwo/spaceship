// Pikmin 3 Deluxe's cheats (Cheats tab), done from outside the game once a frame (runtime/hle/game.c game_pace_present).
//
// Stop the clock: the day's clock is the share of the day gone by, a float at +0x44 of the object a global points to
// (main 0x20a24dc). The day's timer (main 0xa57d3c) is made from it - +0xe4 the minutes in a day, +0x44 that share -
// and the sun, the light and the sunset are its: held at 0.995 the "Hurry up!" and the sunset's countdown came at once.
// Held where it was when the cheat went on; a share that drops (a new day: the pause menu's End Day, or back to the
// ship) is held from there.
//
// The addresses are 1.1.3's (main d467f5ad367bbee8): the code that reads them is checked word for word first, and with
// other code (another version's) nothing is touched.
#include <math.h>
#include <string.h>

#include "../hle.h"
#include "../rt.h"
#include "../settings.h"
#include "../title.h"

#define DAY_GLOBAL 0x20a24dcu  // (main: the pointer to the object holding the day's share at +0x44)
#define DAY_SHARE 0x44u

static bool code_matches(void) {
    static const struct { uint32_t at, word; } k_code[] = {  // main 0xa57d3c: the day's timer made from the global
        {0xa57d3c, 0xe59f1044}, {0xa57d40, 0xe79f1001}, {0xa57d44, 0xe5911000},
        {0xa57d48, 0xed910a39}, {0xa57d60, 0xed911a11},
    };
    for (size_t i = 0; i < sizeof k_code / sizeof *k_code; i++)
        if (*(const uint32_t *)(uintptr_t)g2h(k_code[i].at) != k_code[i].word) return false;
    return true;
}

void p3_cheats_frame(void) {
    if (!title_now()->a32) return;
    static int ok = -1;
    if (ok < 0) {
        ok = code_matches();
        if (!ok) LOG("[cheat] Pikmin 3: not the 1.1.3 code the cheats were made for - they do nothing\n");
    }
    if (!ok) return;

    static uint32_t held_obj;
    static float held;
    extern const char *game_level_name(void);
    const char *place = game_level_name();
    bool in_area = strcmp(place, "-") && strcmp(place, "the title");
    uint32_t obj = *(const uint32_t *)(uintptr_t)g2h(DAY_GLOBAL);
    if (!g_settings.cheat_stop_day || !in_area || !obj) {
        held_obj = 0;
        return;
    }
    volatile float *share = (volatile float *)(uintptr_t)g2h(obj + DAY_SHARE);
    float now = *share;
    if (!(now >= 0 && now <= 1.5f)) return;  // (not a share: leave it)
    if (held_obj != obj || now < held - 0.01f) {  // (just turned on, another object, or a new day)
        held_obj = obj, held = now;
        LOG("[cheat] the day's clock held at %.1f%% of the day\n", (double)now * 100);
        return;
    }
    *share = held;
}
