// What the Discord status says in the game (runtime/discord.c status_now): the place Mario is in, by the game's own
// name in the game's own language ("Overlook Tower"), and "In battle" in one.
//
// The names are the player's game files': msg/<language>/glossary.msbt, the one the game itself reads (its path noted
// as it does: presence_romfs_read), has each place's name by its code - the first part of its maps' names ("W1C4" for
// W1C4_FirstFloor) - and names of their own for the desert's parts, the sea's islands and Origami Castle. Which maps
// those go with: the pause menu's map of the world (data_ui's s_menuData, the maps each place lists) and the scripts'
// own calls that show a place's name (ui::hud::OpenCaption), 2026-12-12.
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../rt.h"

typedef struct GameFiles GameFiles;  // (runtime/services/fs.c)
GameFiles *game_files_open(void);
bool game_files_read(GameFiles *g, const char *path, uint64_t off, void *dst, uint64_t n);
int64_t game_files_size(GameFiles *g, const char *path);
void game_files_close(GameFiles *g);
const char *game_map_now(void);  // (runtime/hle/game.c: the field map, "-" before the first)
bool game_in_battle(void);

// Maps whose place isn't their code's. "": a room there are several of, behind doors all over the world, made from one
// map's files (all the cafes are W7C2_CafeRoomA here): the place it was entered from goes on.
static const struct { const char *map, *label; } k_places[] = {
    {"W0C2_VolcanoCastle", "W0C1"},
    {"W3G2_DesertRuin", "W3G2_Map_1"}, {"W3G2_RuinLeft", "W3G2_Map_2"}, {"W3G2_RuinRight", "W3G2_Map_3"},
    {"W3G2_OasisLeft", "W3G2_Map_4"}, {"W3G2_OasisRight", "W3G2_Map_5"},
    {"W3G2_KinopioTop", ""}, {"W3G2_KinopioTopRe", ""},
    {"W4G1_DokuroIsland", "W4G1_Map_1"}, {"W4G1_DokuroFirst", "W4G1_Map_1"}, {"W4G1_DokuroSecond", "W4G1_Map_1"},
    {"W4G1_HeartIsland", "W4G1_Map_2"}, {"W4G1_CloverIsland", "W4G1_Map_3"}, {"W4G1_SpadeIsland", "W4G1_Map_4"},
    {"W4G1_HatenaIsland", "W4G1_Map_5"}, {"W4G1_HammerIsland", "W4G1_Map_6"}, {"W4G1_KinokoIsland", "W4G1_Map_7"},
    {"W4G1_KinopioHouse", "W4G1_Map_7"}, {"W4G1_BasementStair", "W4G1_Map_7"}, {"W4G1_OrigamiStudio", "W4G1_Map_7"},
    {"W4G1_RingIsland", "W4G1_Map_10"},  // (W4G1_MoonIsland: renamed in the story, Map_8 to Map_9 - the sea's name)
    {"W7C1_KinopioHouse", "W1G2"},
    {"W7C1_KinokoRoomA", ""}, {"W7C1_RadarTutorialA", ""}, {"W7C2_CafeRoomA", ""},
};
// Peach's Castle over the volcano, until the story makes it Origami Castle (Switch::GF Ext::change_origami_castle, set
// in W6C2_OrigamiCastle): the maps before that. The gate can be come back to after it: Origami Castle then, if this
// session has been past the change.
static const char *const k_before_change[] = {"W6C2_CastleGate", "W6C2_CollapsedWall", "W6C2_GrowRoom"};

// ------------------------------------------------------------------ the names
static char g_path[2][96];  // glossary.msbt's path, as the game read it (the second written, then g_path_cur)
static _Atomic int g_path_cur;

// Each file the game reads from its RomFS (runtime/hle/game.c game_romfs_read)
void presence_romfs_read(const char *path) {
    const char *f = strrchr(path, '/');
    if (strncmp(path, "msg/", 4) || !f || strcmp(f, "/glossary.msbt") || !strcmp(path, g_path[g_path_cur])) return;
    int next = !g_path_cur;
    if (snprintf(g_path[next], sizeof g_path[0], "%s", path) < (int)sizeof g_path[0]) g_path_cur = next;
}

typedef struct { char label[16], name[96]; } Place;
static Place g_places[96];
static int g_nplaces;

static uint32_t u16_at(const uint8_t *p) { return (uint32_t)(p[0] | p[1] << 8); }
static uint32_t u32_at(const uint8_t *p) { return u16_at(p) | u16_at(p + 2) << 16; }

// A message's UTF-16 as UTF-8, in one line, its control tags (0x0E: group, type, their size, them; 0x0F: a closing
// one) and the private use area's button pictures left out
static void message_text(const uint8_t *p, size_t n, char *out, size_t cap) {
    size_t o = 0;
    for (size_t i = 0; i + 1 < n && o + 5 < cap;) {
        uint32_t c = u16_at(p + i);
        if (!c) break;
        if (c == 0x0E) {
            if (i + 8 > n) break;
            i += 8 + u16_at(p + i + 6);
            continue;
        }
        if (c == 0x0F) { i += 6; continue; }
        i += 2;
        if (c >= 0xD800 && c < 0xDC00 && i + 1 < n) c = 0x10000 + ((c - 0xD800) << 10) + (u16_at(p + i) - 0xDC00), i += 2;
        if (c >= 0xE000 && c < 0xF900) continue;
        if (c < 0x20) c = ' ';
        if (c < 0x80) out[o++] = (char)c;
        else if (c < 0x800) out[o++] = (char)(0xC0 | c >> 6), out[o++] = (char)(0x80 | (c & 0x3F));
        else if (c < 0x10000)
            out[o++] = (char)(0xE0 | c >> 12), out[o++] = (char)(0x80 | (c >> 6 & 0x3F)), out[o++] = (char)(0x80 | (c & 0x3F));
        else
            out[o++] = (char)(0xF0 | c >> 18), out[o++] = (char)(0x80 | (c >> 12 & 0x3F)),
            out[o++] = (char)(0x80 | (c >> 6 & 0x3F)), out[o++] = (char)(0x80 | (c & 0x3F));
    }
    out[o] = 0;
}

// The places' names from a glossary.msbt (MsgStdBn, little-endian UTF-16: LBL1 the labels with each one's message
// number, TXT2 the messages)
static void take_names(const uint8_t *b, size_t n) {
    if (n < 0x20 || memcmp(b, "MsgStdBn\xFF\xFE", 10) || b[0xC] != 1) return;
    const uint8_t *lbl = NULL, *txt = NULL;
    size_t lbl_n = 0, txt_n = 0, at = 0x20;
    for (uint32_t s = u16_at(b + 0xE); s && at + 16 <= n; s--) {
        size_t size = u32_at(b + at + 4);
        if (size > n - at - 16) break;
        if (!memcmp(b + at, "LBL1", 4)) lbl = b + at + 16, lbl_n = size;
        if (!memcmp(b + at, "TXT2", 4)) txt = b + at + 16, txt_n = size;
        at = (at + 16 + size + 15) & ~(size_t)15;
    }
    if (lbl_n < 4 || txt_n < 4) return;
    uint32_t groups = u32_at(lbl), msgs = u32_at(txt);
    if (msgs > txt_n / 4 - 1) return;
    for (uint32_t g = 0; g < groups && 12 + 8 * (size_t)g <= lbl_n; g++) {
        size_t q = u32_at(lbl + 8 + 8 * g);
        for (uint32_t k = u32_at(lbl + 4 + 8 * g); k && q < lbl_n; k--) {
            size_t len = lbl[q];
            const char *name = (const char *)lbl + q + 1;
            if (q + 1 + len + 4 > lbl_n) return;
            uint32_t msg = u32_at(lbl + q + 1 + len);
            q += 1 + len + 4;
            // ("W1C4", "W4G1_Map_10")
            if (len < 4 || len >= sizeof g_places[0].label || name[0] != 'W' || name[1] < '0' || name[1] > '9' ||
                (len > 4 && name[4] != '_') || msg >= msgs || g_nplaces == (int)(sizeof g_places / sizeof *g_places))
                continue;
            size_t a = u32_at(txt + 4 + 4 * msg), e = msg + 1 < msgs ? u32_at(txt + 8 + 4 * msg) : txt_n;
            if (a > e || e > txt_n) continue;
            Place *p = &g_places[g_nplaces++];
            snprintf(p->label, sizeof p->label, "%.*s", (int)len, name);
            message_text(txt + a, e - a, p->name, sizeof p->name);
        }
    }
}

// The names in the language the game runs in: read as first asked for, and again when the game's language changed
static void read_names(void) {
    static char from[96];
    const char *path = g_path[g_path_cur];
    if (!*path || !strcmp(path, from)) return;
    snprintf(from, sizeof from, "%s", path);
    g_nplaces = 0;
    GameFiles *gf = game_files_open();
    int64_t size = gf ? game_files_size(gf, from) : -1;
    uint8_t *b = size > 0 && size < (16 << 20) ? malloc((size_t)size) : NULL;
    if (b && game_files_read(gf, from, 0, b, (uint64_t)size)) take_names(b, (size_t)size);
    free(b);
    if (gf) game_files_close(gf);
    LOG("[discord] %d place names read from %s\n", g_nplaces, from);
}

static const char *name_of(const char *label) {
    for (int i = 0; i < g_nplaces; i++)
        if (!strcmp(g_places[i].label, label) && g_places[i].name[0]) return g_places[i].name;
    return NULL;
}

// ------------------------------------------------------------------ the status (the Discord status' thread)
bool game_presence(char *details, size_t dcap, char *state, size_t scap) {  // false: no game going yet
    static char here[16];         // the place's label
    static bool castle_changed;   // (k_before_change)
    const char *map = game_map_now();
    if (!strcmp(map, "-")) {
        here[0] = 0, castle_changed = false;
        return false;
    }
    char label[16];
    snprintf(label, sizeof label, "%.4s", map);
    for (size_t i = 0; i < sizeof k_places / sizeof *k_places; i++)
        if (!strcmp(map, k_places[i].map) && (k_places[i].label[0] || here[0]))
            snprintf(label, sizeof label, "%s", k_places[i].label[0] ? k_places[i].label : here);
    if (!strncmp(map, "W6C2_", 5)) {
        bool before = false;
        for (size_t i = 0; i < sizeof k_before_change / sizeof *k_before_change; i++)
            before |= !strcmp(map, k_before_change[i]);
        if (!before) castle_changed = true;
        snprintf(label, sizeof label, "%s", castle_changed ? "W6C2_Map_2" : "W0C1");
    }
    read_names();
    const char *name = name_of(label);
    if (name) snprintf(here, sizeof here, "%s", label);
    else name = name_of(here);  // (a map without a place of its own)
    snprintf(details, dcap, "%s", name ? name : "In the game");
    snprintf(state, scap, "%s", game_in_battle() ? "In battle" : "");
    return true;
}
