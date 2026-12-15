// Pikmin 3 Deluxe's button prompts for the controller, keyboard or mouse in use (Controls tab "Button icons"), drawn
// sharp for a 4K screen.
//
// The game writes its prompts as characters of two picture fonts of its own (font.szs in each language's system
// folder: picture_font and picture_font_S, the same in every language). Each font's glyphs are one BC3 sheet the game
// uploads as it loads the font - 1024 x 1024 and 512 x 1024 - with a cell for each character, rows from the sheet's
// bottom up and each glyph upside down as the GPU reads it, in the order of the font's code table (both fonts share
// it: k_buttons). A sheet is known by its first 64 KB as uploaded (the game lays it out again on loading: not the
// file's bytes). In its place goes one three times its size (runtime/nvn/vulkan/textures.c, the texture mod path):
// the game's own glyphs scaled up, and the button cells drawn again (runtime/nvn/glyph_art.c) with what the player
// presses for that Switch button (runtime/hle/glyphs.c: the bindings, the set of icons); a Switch controller's keep
// the game's own. Made again whenever the icons to show change (glyph_generation). The game samples the sheet by
// coordinates, so three times the texels is three times the detail: its UI is laid out at 1280 x 720, drawn at
// 3840 x 2160 on a 4K screen.
#include "p3prompts.h"

#include <math.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#include "../glyphs.h"
#include "../hle.h"
#include "../input_bind.h"
#include "../nvn/glyph_art.h"
#include "../nvn/tegra.h"
#include "../title.h"

#include <SDL3/SDL.h>

#define SCALE 3

typedef struct { uint64_t fp; uint32_t w, h; int cw, ch, cols; const char *name; } Sheet;
static const Sheet k_sheets[] = {
    {0x1cff21703d18bed5ull, 512, 1024, 82, 55, 6, "picture_font_S"},
    {0, 1024, 1024, 111, 76, 9, "picture_font"},  // (its fingerprint: not seen uploaded yet - logged when it is)
};
#define N_SHEETS ((int)(sizeof k_sheets / sizeof *k_sheets))

// The button characters: their glyph (the cell's place in the sheet) and the Switch input each shows. The Joy-Con's
// arrow buttons, its four dots and the Pro Controller's cross, whole or with one direction lit, are the d-pad (the
// hints: "press [up] to view a strategy hint"). SL, SR
// and HOME stay the game's (no other controller has them), as does the stick being pressed (which stick it is the
// picture doesn't say).
typedef struct { int glyph; GlyphIcon icon; } Button;
static const Button k_buttons[] = {
    {0, {0, GA_CIRCLE, BIND_A, 0}},           // ' '
    {1, {0, GA_DOTS, BIND_UP, GD_UP}},        // '!' the up arrow button
    {2, {0, GA_DOTS, BIND_DOWN, GD_DOWN}},    // '"'
    {3, {0, GA_DOTS, BIND_RIGHT, GD_RIGHT}},  // '#'
    {4, {0, GA_DOTS, BIND_LEFT, GD_LEFT}},    // '$'
    {8, {0, GA_CIRCLE, BIND_A, 0}},           // '0'
    {9, {0, GA_CIRCLE, BIND_B, 0}},           // '1'
    {10, {0, GA_CIRCLE, BIND_X, 0}},          // '2'
    {11, {0, GA_CIRCLE, BIND_Y, 0}},          // '3'
    {12, {0, GA_TRIGGER, BIND_ZL, 0}},        // '4'
    {13, {0, GA_TRIGGER, BIND_ZR, 0}},        // '5'
    {14, {0, GA_RECT, BIND_L, 0}},            // '6'
    {15, {0, GA_RECT, BIND_R, 0}},            // '7'
    {16, {0, GA_STICK, BIND_RSTICK, 0}},      // '8'
    {17, {0, GA_CIRCLE, BIND_PLUS, 0}},       // '@'
    {18, {0, GA_CIRCLE, BIND_MINUS, 0}},      // 'A'
    {20, {0, GA_DOTS, BIND_UP, -1}},          // 'C' the four dots
    {21, {0, GA_STICK, BIND_LSTICK, 0}},      // 'D' a stick (the left one moves the leader)
    {22, {0, GA_DOTS, BIND_UP, GD_UP}},       // 'E'
    {23, {0, GA_DOTS, BIND_RIGHT, GD_RIGHT}}, // 'F'
    {24, {0, GA_DOTS, BIND_DOWN, GD_DOWN}},   // 'G'
    {25, {0, GA_DOTS, BIND_LEFT, GD_LEFT}},   // 'H'
    {26, {0, GA_STICK, BIND_LSTICK, 0}},      // 'I'
    {27, {0, GA_DOTS, BIND_UP, -1}},          // 'P' the cross
    {28, {0, GA_DOTS, BIND_UP, GD_UP}},       // 'Q'
    {29, {0, GA_DOTS, BIND_DOWN, GD_DOWN}},   // 'R'
    {30, {0, GA_DOTS, BIND_LEFT, GD_LEFT}},   // 'S'
    {31, {0, GA_DOTS, BIND_RIGHT, GD_RIGHT}}, // 'T'
    {32, {0, GA_DOTS, BIND_LEFT, -1}},        // 'U' left and right
};
#define N_BUTTONS ((int)(sizeof k_buttons / sizeof *k_buttons))

bool p3prompts_candidate(uint32_t w, uint32_t h) {
    if (!title_now()->a32) return false;
    for (int i = 0; i < N_SHEETS; i++) if (k_sheets[i].w == w && k_sheets[i].h == h) return true;
    return false;
}

static uint64_t fingerprint(const uint8_t *p, uint64_t n) {
    uint64_t h = 0xcbf29ce484222325ull;
    for (uint64_t i = 0; i < n && i < 65536; i++) h = (h ^ p[i]) * 0x100000001b3ull;
    return h;
}

int p3prompts_sheet(const uint8_t *level0, uint64_t size, uint32_t w, uint32_t h, uint32_t format, uint32_t wb, uint32_t hb,
                    uint32_t bhl, uint32_t bdl) {
    if (!level0 || !p3prompts_candidate(w, h)) return -1;
    uint64_t fp = fingerprint(level0, size);
    for (int i = 0; i < N_SHEETS; i++)
        if (k_sheets[i].fp == fp && k_sheets[i].w == w && k_sheets[i].h == h) return i;
    // (debug) LARECOMP_P3_FONT_LOG=<format, hex>: other textures of the sheets' sizes in that format, their fingerprints,
    // each decoded as BC3 to build/p3font_<fingerprint>.bmp - finding the big font's sheet
    static int nlog;
    const char *e = ENV("LARECOMP_P3_FONT_LOG");
    if (e && (*e == '*' || format == (uint32_t)strtoul(e, NULL, 16)) && nlog++ < 60) {  // (*: any format)
        LOG("[prompts] %ux%u upload (format %#x), fingerprint %016llx\n", w, h, format, (unsigned long long)fp);
        uint8_t *blocks = malloc((size_t)wb * hb * 16);
        if (blocks) {
            tegra_deswizzle(level0, blocks, wb, hb, 1, 16, bhl, bdl);
            uint8_t *rgba = glyph_blocks_decode(blocks, (int)w, (int)h, GF_BC3);
            if (rgba) {
                char path[96];
                snprintf(path, sizeof path, "build/p3font_%016llx.bmp", (unsigned long long)fp);
                SDL_Surface *s = SDL_CreateSurfaceFrom((int)w, (int)h, SDL_PIXELFORMAT_ABGR8888, rgba, (int)w * 4);
                if (s) SDL_SaveBMP(s, path), SDL_DestroySurface(s);
                free(rgba);
            }
            free(blocks);
        }
    }
    return -1;
}

// The game's sheet as RGBA (rows as stored: top row first in memory), three times its size
static uint8_t *scaled(const uint8_t *rgba, uint32_t w, uint32_t h) {
    uint32_t W = w * SCALE, H = h * SCALE;
    uint8_t *o = malloc((size_t)W * H * 4);
    if (!o) return NULL;
    for (uint32_t y = 0; y < H; y++) {
        float sy = (y + 0.5f) / SCALE - 0.5f;
        int y0 = (int)floorf(sy);
        float fy = sy - y0;
        int ya = y0 < 0 ? 0 : y0, yb = y0 + 1 >= (int)h ? (int)h - 1 : y0 + 1;
        for (uint32_t x = 0; x < W; x++) {
            float sx = (x + 0.5f) / SCALE - 0.5f;
            int x0 = (int)floorf(sx);
            float fx = sx - x0;
            int xa = x0 < 0 ? 0 : x0, xb = x0 + 1 >= (int)w ? (int)w - 1 : x0 + 1;
            const uint8_t *p00 = rgba + ((size_t)ya * w + xa) * 4, *p01 = rgba + ((size_t)ya * w + xb) * 4;
            const uint8_t *p10 = rgba + ((size_t)yb * w + xa) * 4, *p11 = rgba + ((size_t)yb * w + xb) * 4;
            // (premultiplied while blending: no dark fringes from transparent texels' colors)
            float a = (p00[3] * (1 - fx) + p01[3] * fx) * (1 - fy) + (p10[3] * (1 - fx) + p11[3] * fx) * fy;
            uint8_t *d = o + ((size_t)y * W + x) * 4;
            for (int c = 0; c < 3; c++) {
                float v = (p00[c] * p00[3] * (1 - fx) + p01[c] * p01[3] * fx) * (1 - fy) +
                          (p10[c] * p10[3] * (1 - fx) + p11[c] * p11[3] * fx) * fy;
                d[c] = a > 0.5f ? (uint8_t)fminf(255, v / a + 0.5f) : 0;
            }
            d[3] = (uint8_t)(a + 0.5f);
        }
    }
    return o;
}

// One button's cell drawn again in the scaled sheet (upside down, as stored)
static void draw_button(uint8_t *img, uint32_t W, const Sheet *s, const Button *bt, const GaSpec *spec) {
    int row = bt->glyph / s->cols, col = bt->glyph % s->cols;
    int cw = (s->cw + 1) * SCALE, ch = (s->ch + 1) * SCALE;
    int x0 = col * cw, y0 = (int)(s->h * SCALE) - (row + 1) * ch;
    if (x0 < 0 || y0 < 0) return;
    uint8_t *px = calloc((size_t)cw * ch, 4);
    if (!px) return;
    GaButton b = {GB_WHITE, 0.5f, 0.5f, 0.44f, 1.0f, bt->icon.shape == GA_DOTS ? bt->icon.extra : -1, 0};
    glyph_art_button(px, cw, ch, &b, spec, glyph_font());
    for (int y = 0; y < ch; y++)
        memcpy(img + ((size_t)(y0 + ch - 1 - y) * W + x0) * 4, px + (size_t)y * cw * 4, (size_t)cw * 4);
    free(px);
}

ModImage *p3prompts_make(int sheet, uint64_t key, const uint8_t *level0, uint32_t wb, uint32_t hb, uint32_t bhl, uint32_t bdl) {
    if (sheet < 0 || sheet >= N_SHEETS || !level0) return NULL;
    const Sheet *s = &k_sheets[sheet];
    uint64_t t0 = plat_now_ns();
    uint8_t *blocks = malloc((size_t)wb * hb * 16);
    if (!blocks) return NULL;
    tegra_deswizzle(level0, blocks, wb, hb, 1, 16, bhl, bdl);
    uint8_t *rgba = glyph_blocks_decode(blocks, (int)s->w, (int)s->h, GF_BC3);
    free(blocks);
    uint8_t *img = rgba ? scaled(rgba, s->w, s->h) : NULL;
    free(rgba);
    if (!img) return NULL;
    uint32_t W = s->w * SCALE, H = s->h * SCALE;
    int drawn = 0;
    for (int i = 0; i < N_BUTTONS; i++) {
        GaSpec spec;
        if (!glyph_icon_spec(&k_buttons[i].icon, &spec)) continue;  // (a Switch controller's: the game's own)
        draw_button(img, W, s, &k_buttons[i], &spec);
        drawn++;
    }
    ModImage *m = calloc(1, sizeof *m);
    if (m && !texmods_set_rgba(m, img, W, H, (uint64_t)W * 4)) { free(m); m = NULL; }
    free(img);
    if (!m) return NULL;
    m->key = key;
    atomic_store(&m->state, 1);
    LOG("[prompts] %s: %ux%u for 4K, %d buttons drawn for the controller in use (%.0f ms)\n", s->name, W, H, drawn,
        (plat_now_ns() - t0) / 1e6);
    return m;
}
