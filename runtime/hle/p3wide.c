// Pikmin 3 Deluxe on a screen wider than 16:9 (Video tab "Aspect ratio": Unlocked): the world seen wider instead of
// stretched. The game's cameras are perspective projections that make their matrix from near, far, field of view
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
    float want = shape > 1.005 ? (float)(base * shape) : base;
    if (want != a) {
        memcpy(aspect, &want, 4);
        if (want != base) g_written = want;
        static int nlog;
        if (nlog++ < 4) LOG("[wide] a camera's aspect %.4f -> %.4f\n", a, want);
    }
}
