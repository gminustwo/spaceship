// Pikmin 3 Deluxe on a screen wider than 16:9 (Video tab "Aspect ratio": Unlocked): the world seen wider instead of
// stretched; on one taller than 16:9 (a Steam Deck's 16:10), seen further up and down. The game's cameras are perspective projections that make their matrix from near, far, field of view
// and an aspect ratio kept at +0xac (main 0x12e6e3c, called whenever one is drawn through); the generated code calls
// rt_p3_projection first (tools/gen32.py HOOKS). A 16:9 one gets the window's shape there
// (runtime/nvn/output_scale.c: how much wider the picture is drawn), so its view goes out to the sides as the render
// targets do. Others - square shadow maps, reflections - stay as they are.
#include <math.h>
#include <string.h>

#include "../hle.h"

double output_scale_shape(void);  // runtime/nvn/output_scale.c
bool widescreen_allowed(void);    // runtime/hle/game.c

static _Atomic float g_written;  // the last widened aspect put in a projection (one the game set itself is 16:9)

void rt_p3_projection(Cpu *c) {
    float *aspect = (float *)(uintptr_t)g2h(c->r[0] + 0xac), a;
    memcpy(&a, aspect, 4);
    const float base = 16.0f / 9.0f;
    float w = g_written;
    bool ours = w > 0 && fabsf(a - w) < 1e-4f;
    if (!ours && fabsf(a - base) > 0.01f) return;  // (not a full-screen camera's)
    double shape = widescreen_allowed() ? output_scale_shape() : 1.0;
    float want = shape > 1.005 || shape < 0.995 ? (float)(base * shape) : base;
    if (want != a) {
        memcpy(aspect, &want, 4);
        if (want != base) g_written = want;
        static int nlog;
        if (nlog++ < 4) LOG("[wide] a camera's aspect %.4f -> %.4f\n", a, want);
    }
    // Taller than 16:9 (a Steam Deck's 16:10): the view as wide as on 16:9 and further up and down - the tangent of half
    // the vertical angle (+0xa8: the matrix's height at the near plane is 2 near x it) larger by 1 / shape. The game's
    // own is kept per camera (what it last wrote there itself), so it's never scaled twice and comes back as it was.
    static struct { uint32_t cam; float own, written; } seen[16];
    static int next;
    float *tanp = (float *)(uintptr_t)g2h(c->r[0] + 0xa8), t;
    memcpy(&t, tanp, 4);
    int k = -1;
    for (int i = 0; i < 16; i++) if (seen[i].cam == c->r[0]) k = i;
    if (k < 0) {
        if (shape >= 0.995) return;  // (never changed: nothing to put back)
        k = next, next = (next + 1) % 16, seen[k].cam = c->r[0], seen[k].written = NAN;
    }
    if (!(fabsf(t - seen[k].written) < 1e-7f)) seen[k].own = t;  // (the game's own value: new, or written again by it)
    float want_t = shape < 0.995 ? (float)(seen[k].own / shape) : seen[k].own;
    if (want_t != t) memcpy(tanp, &want_t, 4);
    seen[k].written = want_t;
}
