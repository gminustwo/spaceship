// More frames than the game draws, for NVN games: Pikmin 3 Deluxe's world steps 30 times a second (as Pikmin 1 and 2's,
// runtime/hle/gvk_frames.c, which does this for Hagi's Vulkan). The game itself goes on as it is; what's added is a
// picture between each two of its frames, drawn by running the frame's command lists again (exec.c, g_frames_replay)
// with its constant buffers - the matrices that place everything - part of the way back to the frame before.
//
// Pairing: the game writes its constant buffers into two areas taken in turn (2 MB apart), each frame's in the same
// order as two frames before's - 80-90% of a frame's ranges are where the same range was two frames before, against
// 2-3% for the frame before. So a range is paired with the one at its address two frames before, and the picture half
// a frame back is three quarters of the way from that one to this frame's: as steady motion goes, the frame before's
// place and this one's halfway. A range whose words jump too far (another object there now; a cut to another view)
// stays as it is; when most do, the frame isn't blended at all.
//
// Shown: this frame's picture is set aside (exec.c vk_hold_image), the in-between one drawn into the window's texture
// and shown, then half the game's frame later this frame's put back and shown - the picture half a frame later than the
// game's. Not replayed: compute (its effects on the game's buffers happened once), fences, reports and timings, copies
// into the game's memory (exec.c exec_list).
//
// (test) LARECOMP_FRAMES=0/1: off / on whatever the Video tab's frame rate; LARECOMP_FRAMES_STATS=1: [frames] lines.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL_timer.h>

#include "vk.h"
#include "../../settings.h"
#include "../../title.h"

volatile bool g_frames_replay;  // (exec.c: the command lists are running again for an in-between picture)
bool g_frames_skip = true;      // (exec.c: the commands not run again are skipped; LARECOMP_FRAMES_NOSKIP=1: all run)

typedef struct { uint64_t key; uint32_t off, size; } Ent;
typedef struct {
    Ent *ent;
    size_t cap, n;          // (open addressing; key 0 = empty)
    uint8_t *arena;
    size_t arena_cap, used;
} Snap;
static Snap g_snap[3];      // (frames by count mod 3: this one, and the two before)
static uint64_t g_frame;    // (frames presented since the start)
static int g_stats = -1;

static uint64_t range_key(uint64_t addr, uint64_t size) { return (addr << 16 | (size & 0xFFFF)) | 1; }

// The k-th copy of a range in a frame: the game rewrites some ranges between draws (UpdateUniformBuffer in its lists),
// each draw seeing its own contents - so a range is known by its place among its copies, counted alike in the game's
// run and the replay
typedef struct { uint64_t key; uint32_t n; } Count;
typedef struct { Count *c; size_t cap, n; } Counts;
static Counts g_counts;  // (this run of the lists: the game's, or a replay's)
static uint32_t count_next(Counts *m, uint64_t key) {
    if ((m->n + 1) * 2 > m->cap) {
        size_t cap = m->cap ? m->cap * 2 : 4096;
        Count *c = calloc(cap, sizeof *c);
        for (size_t i = 0; i < m->cap; i++)
            if (m->c[i].key) {
                size_t j = (size_t)((m->c[i].key * 0x9E3779B97F4A7C15ull) >> 40) & (cap - 1);
                while (c[j].key) j = (j + 1) & (cap - 1);
                c[j] = m->c[i];
            }
        free(m->c), m->c = c, m->cap = cap;
    }
    size_t i = (size_t)((key * 0x9E3779B97F4A7C15ull) >> 40) & (m->cap - 1);
    while (m->c[i].key && m->c[i].key != key) i = (i + 1) & (m->cap - 1);
    if (!m->c[i].key) m->c[i].key = key, m->n++;
    return m->c[i].n++;
}
static void counts_clear(Counts *m) { if (m->c) memset(m->c, 0, m->cap * sizeof *m->c); m->n = 0; }
static uint64_t copy_key(uint64_t addr, uint64_t size) {
    uint64_t k = range_key(addr, size);
    uint32_t nth = count_next(&g_counts, k);
    return nth ? (k ^ ((uint64_t)nth * 0xD6E8FEB86659FD93ull)) | 1 : k;
}
static size_t slot_of(uint64_t k, size_t cap) { return (size_t)((k * 0x9E3779B97F4A7C15ull) >> 40) & (cap - 1); }

static const Ent *snap_find(const Snap *s, uint64_t k) {
    if (!s->cap) return NULL;
    for (size_t i = slot_of(k, s->cap);; i = (i + 1) & (s->cap - 1)) {
        if (!s->ent[i].key) return NULL;
        if (s->ent[i].key == k) return &s->ent[i];
    }
}

static void snap_clear(Snap *s) {
    if (s->ent) memset(s->ent, 0, s->cap * sizeof *s->ent);
    s->n = 0, s->used = 0;
}

static void snap_put(Snap *s, uint64_t k, const void *data, uint32_t size) {
    if ((s->n + 1) * 2 > s->cap) {
        size_t cap = s->cap ? s->cap * 2 : 4096;
        Ent *e = calloc(cap, sizeof *e);
        for (size_t i = 0; i < s->cap; i++)
            if (s->ent[i].key) {
                size_t j = slot_of(s->ent[i].key, cap);
                while (e[j].key) j = (j + 1) & (cap - 1);
                e[j] = s->ent[i];
            }
        free(s->ent), s->ent = e, s->cap = cap;
    }
    size_t i = slot_of(k, s->cap);
    while (s->ent[i].key) {
        if (s->ent[i].key == k) return;
        i = (i + 1) & (s->cap - 1);
    }
    if (s->used + size > s->arena_cap) {
        size_t cap = s->arena_cap ? s->arena_cap * 2 : (size_t)8 << 20;
        while (cap < s->used + size) cap *= 2;
        uint8_t *a = realloc(s->arena, cap);
        if (!a) return;
        s->arena = a, s->arena_cap = cap;
    }
    memcpy(s->arena + s->used, data, size);
    s->ent[i] = (Ent){k, (uint32_t)s->used, size};
    s->used += (size + 15) & ~(size_t)15;
    s->n++;
}

// On (the Video tab's frame rate above 30, a 32-bit NVN game)
bool frames_on(void) {
    static int env = -2;
    if (env == -2) env = getenv("LARECOMP_FRAMES") ? atoi(getenv("LARECOMP_FRAMES")) : -1;
    if (env >= 0) return env != 0;
    return title_now()->a32 && g_settings.frame_rate > 30;
}

// A draw's constant buffer as the GPU gets it (exec.c cbuf_info), in the game's own run of the lists: kept
void frames_cbuf(uint64_t addr, uint64_t size) {
    if (g_frames_replay || !frames_on() || !addr || !size || size > 0x10000) return;
    snap_put(&g_snap[g_frame % 3], copy_key(addr, size), (const void *)(uintptr_t)addr, (uint32_t)size);
}

static uint64_t g_lerp_tried, g_lerp_kept;  // (this replay's ranges looked up, and those left as they were)

static bool float_like(uint32_t w) {
    uint32_t e = (w >> 23) & 0xFF;
    return w == 0 || w == 0x80000000u || (e >= 100 && e <= 150);  // (|x| about 1e-8 .. 1e7: no integer's or flag's bits)
}

// In the replay: the range's words part of the way back (w: the weight of this frame's against two frames before's),
// into out; false: not blended (blend false: a 2D draw's; no partner; or it jumped)
bool frames_cbuf_lerp(uint64_t addr, uint64_t size, float w, bool blend, void *out) {
    static int nolerp = -1;  // (test) LARECOMP_FRAMES_NOLERP=1: the replay with the game's own buffers
    if (nolerp < 0) nolerp = getenv("LARECOMP_FRAMES_NOLERP") != NULL;
    if (nolerp || !addr || !size || size > 0x10000) return false;
    uint64_t k = copy_key(addr, size);  // (counted for every draw, blended or not: the copies' places stay in step)
    if (!blend) return false;
    const Ent *a = snap_find(&g_snap[g_frame % 3], k), *b = snap_find(&g_snap[(g_frame + 1) % 3], k);
    if (!a || !b || a->size != b->size) return false;
    g_lerp_tried++;
    const uint32_t *now = (const uint32_t *)(g_snap[g_frame % 3].arena + a->off);
    const uint32_t *then = (const uint32_t *)(g_snap[(g_frame + 1) % 3].arena + b->off);
    uint32_t *o = out;
    size_t n = a->size / 4, changed = 0, jumped = 0;
    for (size_t i = 0; i < n; i++) {
        uint32_t x = now[i], y = then[i];
        o[i] = x;
        if (x == y || !float_like(x) || !float_like(y)) continue;
        float fx, fy;
        memcpy(&fx, &x, 4), memcpy(&fy, &y, 4);
        changed++;
        float d = fx - fy, m = fmaxf(fabsf(fx), fabsf(fy));
        if (fabsf(d) > fmaxf(4.0f, 0.5f * m)) { jumped++; continue; }  // (another thing there, or a cut)
        float f = fy + d * w;
        memcpy(&o[i], &f, 4);
    }
    if (changed && jumped * 8 > changed) {  // (too much of it jumped: this frame's as it is)
        memcpy(out, now, a->size);
        g_lerp_kept++;
        return false;
    }
    return true;
}

// (test) LARECOMP_FRAMES_SHOTS=<frame>: that frame's and the next two's pictures saved, the in-between one (a) and the
// game's (b): build/fr_<frame>_<a|b>.png
static void frames_test_shot(char which) {
    static long from = -2;
    if (from == -2) from = getenv("LARECOMP_FRAMES_SHOTS") ? atol(getenv("LARECOMP_FRAMES_SHOTS")) : -1;
    extern uint64_t renderer_present_count(void);
    extern char g_window_shot_request[256];
    long f = (long)g_frame;
    if (from >= 0 && f >= from && f < from + 3) snprintf(g_window_shot_request, 256, "build/fr_%ld_%c.png", f, which);
}

// The game presents its frame (objects.c nvnQueuePresentTexture): the frame's pacing (game.c game_pace_present: its
// deadline) and its picture - with an in-between one when on:
//   this call: the frame before's own picture, half a frame after its in-between one (the game is most of the way
//   through this frame by then: a short wait at most); this frame's set aside; the in-between one drawn (the lists
//   again, ~5 ms); the pacing's wait for this frame's deadline; the in-between one shown. This frame's own picture is
//   shown at the start of the next call, put back into the window texture it came from - the game draws the next
//   frame into the other one (a window has two). So the game's frame time isn't cut into: its own wait for the
//   deadline was there already.
// lists / n: the frame's command lists; window: the texture it presents.
static NvnTexture *g_held;  // (this frame's picture, set aside, shown at the next call)
static uint64_t g_held_due;
void frames_present(NvnTexture *window, const uint64_t *lists, int n, int interval) {
    extern void backend_present(NvnTexture *t);
    extern void backend_present_window(NvnTexture *t);
    extern void vk_hold_image(NvnTexture *t, bool back);
    extern void vk_replay_lists(const uint64_t *lists, int n);
    extern void game_pace_present(int interval);
    if (g_stats < 0) g_stats = getenv("LARECOMP_FRAMES_STATS") != NULL;
    double period = (interval > 0 ? interval : 2) * 1e9 / 60.0;
    if (g_held) {  // the frame before's own picture, at its time
        while (SDL_GetTicksNS() + 1000000 < g_held_due) SDL_DelayNS(500000);
        if (g_held != window) {
            frames_test_shot('b');
            vk_hold_image(g_held, true);
            backend_present(g_held);
        } else {
            backend_present(g_held);  // (one window texture for both: shown as it is now)
        }
        g_held = NULL;
    }
    bool on = frames_on() && window && n > 0 && g_frame >= 2 && g_snap[(g_frame + 1) % 3].n;
    bool cut = false;
    uint64_t t0 = SDL_GetTicksNS(), t1 = t0;
    if (on) {
        vk_hold_image(window, false);
        g_lerp_tried = g_lerp_kept = 0;
        counts_clear(&g_counts);  // (the replay counts its copies afresh)
        g_frames_replay = true;
        vk_replay_lists(lists, n);
        g_frames_replay = false;
        cut = g_lerp_tried && g_lerp_kept * 2 > g_lerp_tried;
        t1 = SDL_GetTicksNS();
        if (cut) vk_hold_image(window, true);  // (a cut: no in-between picture, this frame's as it was)
    }
    game_pace_present(interval);  // (the frame's deadline)
    if (on && !cut) {
        frames_test_shot('a');
        backend_present_window(window);  // (the in-between picture; this frame's own at the next call)
        g_held = window, g_held_due = SDL_GetTicksNS() + (uint64_t)(period / 2);
    } else {
        backend_present(window);
    }
    if (on && g_stats > 0 && g_frame % 30 == 0)
        LOG("[frames] frame %llu: %d lists again in %.1f ms, %llu ranges blended of %llu paired%s\n",
            (unsigned long long)g_frame, n, (t1 - t0) / 1e6, (unsigned long long)(g_lerp_tried - g_lerp_kept),
            (unsigned long long)g_lerp_tried, cut ? " - a cut: not shown" : "");
    g_frame++;
    snap_clear(&g_snap[g_frame % 3]);
    counts_clear(&g_counts);  // (the next frame's run of the lists)
}
