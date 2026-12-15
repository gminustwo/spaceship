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
// 90, 120 and 144: a thread of its own shows several pictures between two frames (the presenter, below).
//
// (test) LARECOMP_FRAMES=<n>: 0 off, 1 as 60, else that many a second, whatever the Video tab's frame rate;
// LARECOMP_FRAMES_STATS=1: [frames] lines; LARECOMP_FRAMES_LOG=<frame>: the steps and pictures of 4 frames from then;
// LARECOMP_FRAMES_SHOTS=<frame>: at 60 the pictures of 3 frames saved (build/fr_<frame>_<a|b>.png), above 60 the next
// 12 shown (build/frm_<n>.png - saving one stalls the game's thread: the pictures after it come without time to draw).
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL_timer.h>

#include "vk.h"
#include "../../settings.h"
#include "../../title.h"

volatile bool g_frames_replay;  // (exec.c: the command lists are running again for an in-between picture)
float g_frames_w = 0.75f;       // (exec.c: the weight of this frame's buffers against two frames before's in it)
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

// The pictures a second wanted: the Video tab's frame rate above 30, for a 32-bit NVN game, not fast-forwarding; 0: off.
// (test) LARECOMP_FRAMES=<n>: 0 off, 1 as 60, else n a second
static int frames_rate(void) {
    extern _Atomic int g_game_turbo;  // (runtime/hle/game.c: fast-forward)
    static int env = -2;
    if (env == -2) env = getenv("LARECOMP_FRAMES") ? atoi(getenv("LARECOMP_FRAMES")) : -1;
    if (g_game_turbo) return 0;
    if (env >= 0) return env == 0 ? 0 : env == 1 ? 60 : env;
    return title_now()->a32 && g_settings.frame_rate > 30 ? g_settings.frame_rate : 0;
}
bool frames_on(void) { return frames_rate() > 0; }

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

// ------------------------------------------------------------------ 90, 120, 144: the presenter thread
// More than one picture between two of the game's frames, each shown at its moment while the game is already at work on
// its next frame: a thread of its own shows them (as runtime/hle/gvk_frames.c's for Pikmin 1 and 2), through the
// renderer's lock (exec.c vk_render_lock) - the game's thread draws through the same command buffer. The moments are
// steady steps of the display rate (1/90, 1/120, 1/144 s); the picture at each is the world that much of the way from
// the frame before to this one, shown a game frame late - so all of a frame's pictures come after its deadline, and
// they're drawn (the lists again, ~5 ms each) in the time the game would otherwise wait for that deadline. When that
// time runs out a step shows the picture before it again, and the game's frames keep their time.
typedef struct { int pic; uint64_t at; } Show;
enum { QN = 64 };
static Show g_q[QN];
static int g_qh, g_qn;
static bool g_qbusy;  // (the presenter is showing one now)
static pthread_mutex_t g_qmu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_qcond = PTHREAD_COND_INITIALIZER;
static NvnTexture *volatile g_sizes;  // (the game's window texture: the pictures' size as the game sees it)
static bool g_presenter;              // (the thread is running)
static uint64_t g_tick;               // (the next step on the screen, plat_now_ns's clock)
static _Atomic uint32_t g_shown, g_late;

bool frames_presenting(void) {  // (device.c backend_represent: the presenter shows the pictures, not the game's present)
    pthread_mutex_lock(&g_qmu);
    bool b = g_qn > 0 || g_qbusy;
    pthread_mutex_unlock(&g_qmu);
    return b;
}

static void *presenter(void *arg) {
    (void)arg;
    extern void plat_thread_realtime(uint64_t period_ns);
    extern void plat_sleep_until_ns(uint64_t t);
    extern uint64_t plat_now_ns(void);
    extern void vk_pic_show(int slot, NvnTexture *sizes);
    extern void vk_pic_release(int slot);
    plat_thread_realtime(1000000000ull / 144);
    pthread_mutex_lock(&g_qmu);
    for (;;) {
        while (!g_qn) pthread_cond_wait(&g_qcond, &g_qmu);
        Show sh = g_q[g_qh];
        g_qh = (g_qh + 1) % QN, g_qn--;
        // (well past its moment with the next one due as well: skipped, the screen catches up)
        bool skip = g_qn && plat_now_ns() > g_q[g_qh].at;
        g_qbusy = !skip;
        pthread_mutex_unlock(&g_qmu);
        if (!skip) {
            plat_sleep_until_ns(sh.at);
            if (plat_now_ns() > sh.at + 2000000) g_late++;
            g_shown++;
            {
                static long lf = -2;
                if (lf == -2) lf = getenv("LARECOMP_FRAMES_LOG") ? atol(getenv("LARECOMP_FRAMES_LOG")) : -1;
                if (lf >= 0 && (long)g_frame >= lf && (long)g_frame < lf + 4)
                    LOG("[frames] shown: picture %d, %.2f ms after its moment\n", sh.pic, (double)(plat_now_ns() - sh.at) / 1e6);
            }
            {   // (test) LARECOMP_FRAMES_SHOTS=<frame>: from then on, the next 12 pictures shown: build/frm_<n>.png
                static long from = -2;
                static int shot;
                if (from == -2) from = getenv("LARECOMP_FRAMES_SHOTS") ? atol(getenv("LARECOMP_FRAMES_SHOTS")) : -1;
                extern char g_window_shot_request[256];
                if (from >= 0 && (long)g_frame >= from && shot < 12) {
                    LOG("[frames] shown: picture %d (shot %d)\n", sh.pic, shot);
                    snprintf(g_window_shot_request, 256, "build/frm_%02d.png", shot++);
                }
            }
            vk_pic_show(sh.pic, g_sizes);
        }
        vk_pic_release(sh.pic);
        pthread_mutex_lock(&g_qmu);
        g_qbusy = false;
        pthread_cond_broadcast(&g_qcond);
    }
    return NULL;
}
static void queue_show(int pic, uint64_t at) {
    if (!g_presenter) {
        pthread_t t;
        pthread_create(&t, NULL, presenter, NULL);
        g_presenter = true;
    }
    pthread_mutex_lock(&g_qmu);
    if (g_qn < QN) {
        g_q[(g_qh + g_qn) % QN] = (Show){pic, at};
        g_qn++;
        pthread_cond_broadcast(&g_qcond);
    } else {
        extern void vk_pic_release(int slot);
        vk_pic_release(pic);
    }
    pthread_mutex_unlock(&g_qmu);
}
// All queued pictures shown (before the game's own present shows one again: 60 fps or off)
static void presenter_drain(void) {
    if (!g_presenter) return;
    pthread_mutex_lock(&g_qmu);
    while (g_qn || g_qbusy) pthread_cond_wait(&g_qcond, &g_qmu);
    pthread_mutex_unlock(&g_qmu);
}

static void frames_present_many(NvnTexture *window, const uint64_t *lists, int n, int interval, int rate) {
    extern void backend_game_frame(NvnTexture *t);
    extern void backend_set_presented(NvnTexture *t);
    extern void vk_render_lock(void);
    extern void vk_render_unlock(void);
    extern int vk_pic_capture(NvnTexture *t);
    extern void vk_pic_ref(int slot);
    extern void vk_pic_restore(int slot, NvnTexture *t);
    extern void vk_replay_lists(const uint64_t *lists, int n);
    extern uint64_t game_pace_upcoming(int interval);
    extern void game_pace_present(int interval);
    extern uint64_t plat_now_ns(void);
    g_sizes = window;
    double P = (interval > 0 ? interval : 2) * 1e9 / 60.0, Q = 1e9 / rate;
    uint64_t D = game_pace_upcoming(interval);  // (this frame's deadline: its pictures come after it, a frame late)
    if (!g_tick || g_tick + (uint64_t)P < D || g_tick > D + (uint64_t)(2 * P)) g_tick = D + (uint64_t)Q;  // (in step again)
    while (g_tick <= D) g_tick += (uint64_t)Q;
    uint64_t at[16];
    int na = 0;
    while (g_tick <= D + (uint64_t)P && na < 16) at[na++] = g_tick, g_tick += (uint64_t)Q;
    bool on = n > 0 && g_frame >= 2 && g_snap[(g_frame + 1) % 3].n;
    static double replay_ns = 5e6;  // (how long the lists again take, smoothed)
    uint64_t t0 = plat_now_ns();
    int replays = 0, skipped = 0;
    // (the renderer's lock only around the copies: the replays take it list by list - exec.c backend_execute - so the
    // presenter shows the frame before's pictures in between, on time)
    vk_render_lock();
    int real = vk_pic_capture(window);  // (this frame's own picture)
    vk_render_unlock();
    int last = real;
    bool cut = false;
    g_lerp_tried = g_lerp_kept = 0;
    int uses[16] = {0};  // (how often each picture is queued: one showing each)
    for (int i = 0; i < na; i++) {
        double t = (double)(at[i] - D) / P;  // (0..1: how far from the frame before to this one)
        int pic = last;
        if (t < 0.99 && on && !cut && real >= 0) {
            uint64_t now = plat_now_ns();
            if ((double)now + replay_ns + 1e6 < (double)D) {  // (time for it before the deadline)
                g_frames_w = (float)((1 + t) / 2);  // (two frames before -> this one: the frame before is halfway)
                g_lerp_tried = g_lerp_kept = 0;
                counts_clear(&g_counts);
                g_frames_replay = true;
                vk_replay_lists(lists, n);
                g_frames_replay = false;
                replays++;
                replay_ns = replay_ns * 0.8 + (double)(plat_now_ns() - now) * 0.2;
                cut = g_lerp_tried && g_lerp_kept * 2 > g_lerp_tried;
                vk_render_lock();
                int p = cut ? -1 : vk_pic_capture(window);
                vk_render_unlock();
                if (p >= 0) pic = last = p;
            } else {
                skipped++;
            }
        } else if (t >= 0.99) {
            pic = real;  // (this frame's own)
        }
        if (pic < 0 || pic >= 16) continue;
        if (uses[pic]++) vk_pic_ref(pic);  // (captured with one showing; another for each more)
        {
            static long from = -2;
            if (from == -2) from = getenv("LARECOMP_FRAMES_LOG") ? atol(getenv("LARECOMP_FRAMES_LOG")) : -1;
            if (from >= 0 && (long)g_frame >= from && (long)g_frame < from + 4)  // (test) LARECOMP_FRAMES_LOG=<frame>
                LOG("[frames] frame %llu step at +%.1f ms (t %.2f): picture %d%s\n", (unsigned long long)g_frame,
                    (double)(at[i] - D) / 1e6, t, pic, pic == real ? " (the frame's own)" : "");
        }
        queue_show(pic, at[i]);
    }
    if (real >= 0 && real < 16 && !uses[real]) { extern void vk_pic_release(int slot); vk_pic_release(real); }
    vk_render_lock();
    if (replays && real >= 0) vk_pic_restore(real, window);  // (the window texture as the game left it)
    backend_set_presented(window);
    vk_render_unlock();
    backend_game_frame(window);  // (what goes by the game's frames; the pictures: the presenter)
    game_pace_present(interval);
    if (g_stats > 0 && g_frame % 30 == 0)
        LOG("[frames] frame %llu: %d pictures at %d a second, %d drawn again (%.1f ms each), %d without time, %u shown, "
            "%u late%s\n", (unsigned long long)g_frame, na, rate, replays, replay_ns / 1e6, skipped, (unsigned)g_shown,
            (unsigned)g_late, cut ? ", a cut" : "");
    (void)t0;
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
static void frames_present_one(NvnTexture *window, const uint64_t *lists, int n, int interval);
void frames_present(NvnTexture *window, const uint64_t *lists, int n, int interval) {
    int rate = frames_rate();
    if (rate > 60 && window) {  // (90, 120, 144: the presenter thread)
        if (g_held) {  // (from 60: the frame before's own picture first)
            extern void backend_present(NvnTexture *t);
            backend_present(g_held);
            g_held = NULL;
        }
        if (g_stats < 0) g_stats = getenv("LARECOMP_FRAMES_STATS") != NULL;
        frames_present_many(window, lists, n, interval, rate);
    } else {
        presenter_drain();  // (from 90 and up: what's queued shown first)
        frames_present_one(window, lists, n, interval);
    }
    g_frame++;
    snap_clear(&g_snap[g_frame % 3]);
    counts_clear(&g_counts);  // (the next frame's run of the lists)
}
static void frames_present_one(NvnTexture *window, const uint64_t *lists, int n, int interval) {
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
        g_frames_w = 0.75f;  // (half a frame back: three quarters of the way from two frames before)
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
}
