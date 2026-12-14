// Button prompts for the controller, keyboard or mouse in use, in Pikmin 1 and 2 (Controls tab "Button icons").
//
// Each button the games show is a picture of its own: a texture of the GameCube's that Hagi replaces with a sharper one
// of the Switch's button (data/texture_replace), found by the texture's hash. Those hashes are listed here with the
// Switch button each one shows and how it sits in its picture. Where one is bound, what the player presses for that
// button (runtime/hle/glyphs.c: their bindings, the set of icons) is drawn the same way - the gray buttons of the HUD and
// menus, the white ones in text - and put in its place as a texture pack's picture would be (gvk_pack.c). A Switch
// controller's stay the game's own, as do the sticks' on any controller.
#include "gvk_prompts.h"

#include <dirent.h>
#include <stdlib.h>
#include <string.h>

#include "../glyphs.h"
#include "../hle.h"
#include "../input_bind.h"
#include "../nvn/glyph_art.h"
#include "../title.h"

#include <SDL3/SDL.h>

enum { PE_WHOLE = 100, PE_UPDOWN, PE_TILT_UP, PE_TILT_DOWN, PE_ARROW, PE_GLOW };  // (a stick or the d-pad as a whole, the
// right stick up and down, the left one's moving picture, an arrow with the button's name, a button with rays around it)
typedef struct {
    uint64_t hash;
    int title, style;
    GlyphIcon icon;       // what it shows (extra: filled in from below)
    int extra;            // PE_*, or a d-pad direction (GD_*)
    float cx, cy, r, sx;  // as GaButton's
} Prompt;
static const Prompt k_prompts[] = {
    {0x963084839055321eull, 0, GB_GRAY, {0, GA_CIRCLE, BIND_B, 0}, 0, 0.500f, 0.500f, 0.500f, 0.750f},  // 64x64
    {0x970189b0094c92f4ull, 0, GB_GRAY, {0, GA_CIRCLE, BIND_PLUS, 0}, 0, 0.500f, 0.500f, 0.500f, 0.750f},  // 64x64
    {0x9eb6672e860f3e26ull, 0, GB_GRAY, {0, GA_CIRCLE, BIND_MINUS, 0}, 0, 0.500f, 0.500f, 0.500f, 0.750f},  // 64x64
    {0x327671a42dddf87eull, 0, GB_GRAY, {0, GA_CIRCLE, BIND_A, 0}, 0, 0.500f, 0.500f, 0.419f, 0.761f},  // 160x160
    {0xbefa8cc898cab26aull, 0, GB_GRAY, {0, GA_CIRCLE, BIND_A, 0}, 0, 0.500f, 0.500f, 0.492f, 0.746f},  // 128x128
    {0x508e6878467ba66dull, 0, GB_GRAY, {0, GA_CIRCLE, BIND_X, 0}, 0, 0.500f, 0.500f, 0.492f, 0.746f},  // 128x128
    {0x7d4468852658cfe4ull, 0, GB_GRAY, {0, GA_CIRCLE, BIND_Y, 0}, 0, 0.500f, 0.500f, 0.492f, 0.746f},  // 128x128
    {0x5dfd1a847a2311cbull, 0, GB_GRAY, {0, GA_CIRCLE, BIND_PLUS, 0}, 0, 0.500f, 0.500f, 0.500f, 1.000f},  // 64x64
    {0x7b3dfa7b02c1ee54ull, 0, GB_GRAY, {0, GA_CIRCLE, BIND_MINUS, 0}, 0, 0.500f, 0.500f, 0.500f, 1.000f},  // 64x64
    {0xddb111e72f624dd3ull, 0, GB_GRAY, {0, GA_TRIGGER, BIND_ZL, 0}, 0, 0.500f, 0.500f, 0.500f, 1.000f},  // 64x64
    {0xf8ea1373442a4f42ull, 0, GB_GRAY, {0, GA_STICK, BIND_RSTICK, 0}, PE_UPDOWN, 0.500f, 0.500f, 0.480f, 0.750f},  // 128x128
    {0x34de7fc37b87b4ffull, 0, GB_GRAY, {0, GA_STICK, BIND_LSTICK, 0}, PE_WHOLE, 0.500f, 0.500f, 0.480f, 0.750f},  // 128x128
    {0xce7e7ad4461d697aull, 0, GB_GRAY, {0, GA_STICK, BIND_LSTICK, 0}, PE_TILT_UP, 0.500f, 0.500f, 0.420f, 0.750f},  // 224x224
    {0xdef77256a683a1a1ull, 0, GB_GRAY, {0, GA_STICK, BIND_LSTICK, 0}, PE_WHOLE, 0.500f, 0.500f, 0.420f, 0.750f},  // 224x224
    {0xe4cc6d90fde8a804ull, 0, GB_GRAY, {0, GA_STICK, BIND_LSTICK, 0}, PE_WHOLE, 0.500f, 0.500f, 0.420f, 0.750f},  // 224x224
    {0xe8491fd21bdd8ad5ull, 0, GB_GRAY, {0, GA_STICK, BIND_LSTICK, 0}, PE_WHOLE, 0.500f, 0.500f, 0.420f, 0.750f},  // 224x224
    {0xeaa517f23712164dull, 0, GB_GRAY, {0, GA_STICK, BIND_LSTICK, 0}, PE_TILT_DOWN, 0.500f, 0.500f, 0.420f, 0.750f},  // 224x224
    {0x1cc57e51c01eda23ull, 0, GB_GRAY, {0, GA_STICK, BIND_LSTICK, 0}, PE_WHOLE, 0.500f, 0.500f, 0.420f, 0.750f},  // 224x224
    {0x26baf9b507469426ull, 0, GB_GRAY, {0, GA_STICK, BIND_LSTICK, 0}, PE_WHOLE, 0.500f, 0.500f, 0.420f, 0.750f},  // 224x224
    {0x51256ff6005e0ebeull, 0, GB_GRAY, {0, GA_STICK, BIND_LSTICK, 0}, PE_TILT_DOWN, 0.500f, 0.500f, 0.420f, 0.750f},  // 224x224
    {0x7b347c437067576dull, 0, GB_GRAY, {0, GA_STICK, BIND_LSTICK, 0}, PE_TILT_UP, 0.500f, 0.500f, 0.420f, 0.750f},  // 224x224
    {0x8ba70604b6690c1bull, 1, GB_GRAY, {0, GA_CIRCLE, BIND_B, 0}, 0, 0.500f, 0.500f, 0.492f, 0.746f},  // 128x128
    {0xe66053c43480e024ull, 1, GB_GRAY, {0, GA_CIRCLE, BIND_A, 0}, 0, 0.500f, 0.500f, 0.492f, 0.746f},  // 128x128
    {0xa948bff318369447ull, 1, GB_GRAY, {0, GA_CIRCLE, BIND_Y, 0}, 0, 0.500f, 0.500f, 0.492f, 0.746f},  // 128x128
    {0x2e2ba2d253a3105aull, 1, GB_GRAY, {0, GA_CIRCLE, BIND_X, 0}, 0, 0.500f, 0.500f, 0.492f, 0.746f},  // 128x128
    {0x07139e1b2e1ad441ull, 1, GB_GRAY, {0, GA_CIRCLE, BIND_A, 0}, 0, 0.500f, 0.500f, 0.450f, 0.841f},  // 128x140
    {0xcb31773ea91262c6ull, 1, GB_GRAY, {0, GA_CIRCLE, BIND_B, 0}, 0, 0.500f, 0.500f, 0.492f, 0.746f},  // 128x128
    {0x8d5719a7333f4d09ull, 1, GB_WHITE, {0, GA_CIRCLE, BIND_A, 0}, 0, 0.500f, 0.500f, 0.484f, 0.742f},  // 128x128
    {0x9d79625301e8ccfaull, 1, GB_WHITE, {0, GA_CIRCLE, BIND_B, 0}, 0, 0.500f, 0.500f, 0.484f, 0.742f},  // 128x128
    {0xaa422671a94791e4ull, 1, GB_WHITE, {0, GA_CIRCLE, BIND_Y, 0}, 0, 0.500f, 0.500f, 0.484f, 0.742f},  // 128x128
    {0xec935c95d7004019ull, 1, GB_WHITE, {0, GA_CIRCLE, BIND_PLUS, 0}, 0, 0.500f, 0.500f, 0.484f, 0.742f},  // 128x128
    {0x08e8cc278d970849ull, 1, GB_WHITE, {0, GA_CIRCLE, BIND_X, 0}, 0, 0.500f, 0.500f, 0.484f, 0.742f},  // 128x128
    {0x732c07421b9601c1ull, 1, GB_WHITE, {0, GA_CIRCLE, BIND_MINUS, 0}, 0, 0.500f, 0.500f, 0.484f, 0.742f},  // 128x128
    {0x6d0bed2b66c4d325ull, 1, GB_GRAY, {0, GA_TRIGGER, BIND_ZL, 0}, 0, 0.500f, 0.500f, 0.500f, 0.750f},  // 128x128
    {0xc1c747ff1b3274fcull, 1, GB_WHITE, {0, GA_TRIGGER, BIND_ZR, 0}, 0, 0.500f, 0.500f, 0.461f, 0.750f},  // 128x128
    {0x30ddf6177fdd4a06ull, 1, GB_WHITE, {0, GA_TRIGGER, BIND_ZL, 0}, 0, 0.500f, 0.500f, 0.461f, 0.750f},  // 128x128
    {0xd66fc97e6fd9c77cull, 1, GB_WHITE, {0, GA_RECT, BIND_R, 0}, 0, 0.500f, 0.500f, 0.430f, 0.750f},  // 128x128
    {0xf04ed8449911609bull, 1, GB_WHITE, {0, GA_RECT, BIND_L, 0}, 0, 0.500f, 0.500f, 0.430f, 0.750f},  // 128x128
    {0xf7267b849a5da5a6ull, 1, GB_GRAY, {0, GA_RECT, BIND_R, 0}, PE_ARROW, 0.523f, 0.520f, 0.480f, 0.750f},  // 128x128
    {0x0a7412c9113e4542ull, 1, GB_GRAY, {0, GA_RECT, BIND_L, 0}, PE_ARROW, 0.484f, 0.520f, 0.480f, 0.750f},  // 128x128
    {0x4ebfd57b11ec3d4dull, 1, GB_GRAY, {0, GA_DOTS, BIND_RIGHT, 0}, GD_RIGHT, 0.504f, 0.500f, 0.406f, 0.750f},  // 128x128
    {0x508e6878467ba66dull, 1, GB_GRAY, {0, GA_DOTS, BIND_DOWN, 0}, GD_DOWN, 0.500f, 0.500f, 0.500f, 0.750f},  // 128x128
    {0x7d4468852658cfe4ull, 1, GB_GRAY, {0, GA_DOTS, BIND_UP, 0}, GD_UP, 0.500f, 0.500f, 0.500f, 0.750f},  // 128x128
    {0xd5912d1208ac462bull, 1, GB_GRAY, {0, GA_DOTS, BIND_LEFT, 0}, GD_LEFT, 0.492f, 0.500f, 0.406f, 0.750f},  // 129x128
    {0x3f35bfb78370240bull, 1, GB_WHITE, {0, GA_DOTS, BIND_UP, 0}, PE_WHOLE, 0.500f, 0.500f, 0.500f, 0.750f},  // 128x128
    {0x2e4b1f24a9c26470ull, 1, GB_WHITE, {0, GA_STICK, BIND_RSTICK, 0}, PE_WHOLE, 0.500f, 0.500f, 0.480f, 0.750f},  // 128x128
    {0x6d630a3a9a61a118ull, 1, GB_WHITE, {0, GA_STICK, BIND_LSTICK, 0}, PE_WHOLE, 0.500f, 0.500f, 0.480f, 0.750f},  // 128x128
    {0xf8ea1373442a4f42ull, 1, GB_GRAY, {0, GA_STICK, BIND_RSTICK, 0}, PE_UPDOWN, 0.500f, 0.500f, 0.480f, 0.750f},  // 128x128
    {0x7f69a858b3200637ull, 1, GB_GRAY, {0, GA_CIRCLE, BIND_Y, 0}, PE_GLOW, 0.348f, 0.500f, 0.460f, 1.000f},  // 528x137
    {0xd16fe8e94d259974ull, 1, GB_GRAY, {0, GA_STICK, BIND_LSTICK, 0}, PE_WHOLE, 0.500f, 0.500f, 0.420f, 0.750f},  // 128x128
    {0xe58a8f1a408cbc45ull, 1, GB_GRAY, {0, GA_STICK, BIND_LSTICK, 0}, PE_WHOLE, 0.500f, 0.500f, 0.420f, 0.750f},  // 128x128
    {0x04ba69fb5f03fc2eull, 1, GB_GRAY, {0, GA_STICK, BIND_LSTICK, 0}, PE_WHOLE, 0.500f, 0.500f, 0.420f, 0.750f},  // 128x128
    {0x33c40d9aca36f260ull, 1, GB_GRAY, {0, GA_STICK, BIND_LSTICK, 0}, PE_TILT_DOWN, 0.500f, 0.500f, 0.420f, 0.750f},  // 128x128
    {0x34de7fc37b87b4ffull, 1, GB_GRAY, {0, GA_STICK, BIND_LSTICK, 0}, PE_TILT_UP, 0.500f, 0.500f, 0.420f, 0.750f},  // 128x128
    {0x086286c854c6dd3dull, 1, GB_GRAY, {0, GA_STICK, BIND_LSTICK, 0}, PE_TILT_UP, 0.500f, 0.500f, 0.420f, 0.750f},  // 128x128
    {0x6a2aa88e9bf971f4ull, 1, GB_GRAY, {0, GA_STICK, BIND_LSTICK, 0}, PE_TILT_DOWN, 0.500f, 0.500f, 0.420f, 0.750f},  // 128x128
    {0x7b347c437067576dull, 1, GB_GRAY, {0, GA_STICK, BIND_LSTICK, 0}, PE_TILT_UP, 0.500f, 0.500f, 0.420f, 0.750f},  // 224x224
    {0x991da07ecf1e5e56ull, 1, GB_GRAY, {0, GA_STICK, BIND_LSTICK, 0}, PE_WHOLE, 0.500f, 0.500f, 0.420f, 0.750f},  // 224x224
    {0xce7e7ad4461d697aull, 1, GB_GRAY, {0, GA_STICK, BIND_LSTICK, 0}, PE_TILT_UP, 0.500f, 0.500f, 0.420f, 0.750f},  // 224x224
    {0xdef77256a683a1a1ull, 1, GB_GRAY, {0, GA_STICK, BIND_LSTICK, 0}, PE_WHOLE, 0.500f, 0.500f, 0.420f, 0.750f},  // 224x224
    {0xeaa517f23712164dull, 1, GB_GRAY, {0, GA_STICK, BIND_LSTICK, 0}, PE_TILT_DOWN, 0.500f, 0.500f, 0.420f, 0.750f},  // 224x224
    {0x26baf9b507469426ull, 1, GB_GRAY, {0, GA_STICK, BIND_LSTICK, 0}, PE_WHOLE, 0.500f, 0.500f, 0.420f, 0.750f},  // 224x224
    {0x51256ff6005e0ebeull, 1, GB_GRAY, {0, GA_STICK, BIND_LSTICK, 0}, PE_TILT_DOWN, 0.500f, 0.500f, 0.420f, 0.750f},  // 224x224
    {0x63c4d25d760a6977ull, 1, GB_GRAY, {0, GA_CIRCLE, BIND_PLUS, 0}, 0, 0.500f, 0.500f, 0.492f, 0.746f},  // 128x128
    {0x1cd007b3dcd6d44bull, 1, GB_GRAY, {0, GA_CIRCLE, BIND_MINUS, 0}, 0, 0.500f, 0.500f, 0.492f, 0.746f},  // 128x128
};
enum { N = sizeof k_prompts / sizeof *k_prompts };

int prompt_find(uint64_t hash) {
    int t = title_index();
    for (int i = 0; i < N; i++) if (k_prompts[i].hash == hash && k_prompts[i].title == t) return i;
    return -1;
}

bool prompt_spec(int i, GaSpec *s) {
    const Prompt *p = &k_prompts[i];
    GlyphIcon ic = p->icon;
    ic.extra = p->extra == PE_WHOLE && ic.shape == GA_DOTS ? -1 : p->extra < PE_WHOLE ? (int8_t)p->extra : 0;
    if (!glyph_icon_spec(&ic, s)) return false;
    if (p->extra == PE_UPDOWN && s->sym == GS_KEYS4) s->sym = GS_KEYS2;
    return true;
}

// The game's own sharp picture for a hash (a PNG in data/texture_replace's archives), NULL: none
static SDL_Surface *game_picture(uint64_t hash) {
    char dir[512], path[800];
    snprintf(dir, sizeof dir, "%s/romfs/data/texture_replace", title_root(-1));
    DIR *d = opendir(dir);
    SDL_Surface *s = NULL;
    for (struct dirent *e; d && !s && (e = readdir(d));) {
        size_t l = strlen(e->d_name);
        if (l < 5 || strcmp(e->d_name + l - 4, ".hix")) continue;
        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        FILE *ix = fopen(path, "rb");
        if (!ix) continue;
        uint8_t head[8], r[17];
        uint32_t n = 0, off = 0, size = 0;
        if (fread(head, 1, 8, ix) == 8) memcpy(&n, head + 4, 4);
        for (; n && fread(r, 1, 17, ix) == 17; n--)
            if (!memcmp(r, &hash, 8)) { memcpy(&off, r + 9, 4), memcpy(&size, r + 13, 4); break; }
        fclose(ix);
        if (!size || size > 64u << 20) continue;
        memcpy(path + strlen(path) - 3, "har", 3);
        FILE *ar = fopen(path, "rb");
        uint8_t *b = malloc(size);
        if (ar && !fseek(ar, 12 + (long)off, SEEK_SET) && fread(b, 1, size, ar) == size) {
            SDL_Surface *p = SDL_LoadPNG_IO(SDL_IOFromConstMem(b, size), true);
            if (p) s = SDL_ConvertSurface(p, SDL_PIXELFORMAT_ABGR8888), SDL_DestroySurface(p);
        }
        if (ar) fclose(ar);
        free(b);
    }
    if (d) closedir(d);
    return s;
}

bool prompt_draw(int i, const GaSpec *s, ModImage *m) {
    const Prompt *p = &k_prompts[i];
    GaButton b = {p->style, p->cx, p->cy, p->r, p->sx, p->extra == PE_TILT_UP ? GD_UP : p->extra == PE_TILT_DOWN ? GD_DOWN : -1,
                  p->extra == PE_ARROW && s->sym == GS_TEXT ? (p->icon.input == BIND_L ? -1 : 1) : 0};
    int w = 256, h = 256;
    SDL_Surface *under = p->extra == PE_GLOW ? game_picture(p->hash) : NULL;
    if (under) w = under->w, h = under->h;
    else if (p->extra == PE_GLOW) return false;
    uint8_t *px = malloc((size_t)w * h * 4);
    glyph_art_button(px, w, h, &b, s, glyph_font());
    if (under) {  // (its rays stay; where its own button was, the new one)
        float X = b.cx * w, Y = b.cy * h, R = b.r * h + 2;
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                const uint8_t *u = (const uint8_t *)under->pixels + (size_t)y * under->pitch + x * 4;
                uint8_t *o = px + ((size_t)y * w + x) * 4;
                if (o[3] < u[3] && hypotf(x - X, y - Y) > R) memcpy(o, u, 4);
            }
        SDL_DestroySurface(under);
    }
    bool ok = texmods_set_rgba(m, px, (uint32_t)w, (uint32_t)h, (uint64_t)w * 4);
    free(px);
    return ok;
}
