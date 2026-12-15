// The games this program runs (runtime/title.h).
#include "title.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Pikmin 3 Deluxe (2020): 32-bit ARM code drawing with NVN (runtime/arm32.c, runtime/nvn). (Pikmin 1 and 2 were here
// too until 2026-12-14; the player plays those with Open Nectar now.)
const Title k_titles[TITLE_COUNT] = {
    [TITLE_PIKMIN3] = {"liftoff3", "Liftoff", "Pikmin 3 Deluxe", "1.1.3", 0x0100F4C009322000ull,
                       {0xd4, 0x67, 0xf5, 0xad, 0x36, 0x7b, 0xbe, 0xe8}, true, "CMCmn", true},
};

static int g_index = -1;
static bool g_given;

int title_find(const char *key) {
    for (int i = 0; key && i < TITLE_COUNT; i++)
        if (!strcmp(k_titles[i].key, key)) return i;
    return -1;
}

int title_index(void) {
    if (g_index < 0) {
        int e = title_find(getenv("LARECOMP_TITLE"));
        g_index = e >= 0 ? e : TITLE_PIKMIN3;
    }
    return g_index;
}

const Title *title_now(void) { return &k_titles[title_index()]; }
void title_set(int index) { if (index >= 0 && index < TITLE_COUNT) g_index = index, g_given = true; }
bool title_given(void) { return g_given || title_find(getenv("LARECOMP_TITLE")) >= 0; }

const char *title_root(int index) {
    static char root[TITLE_COUNT][64];
    if (index < 0 || index >= TITLE_COUNT) index = title_index();
    snprintf(root[index], sizeof root[index], "extracted/%s", k_titles[index].key);
    return root[index];
}
