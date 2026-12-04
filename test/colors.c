// colors.c -- the beam's colours on the Mac or Linux (test/colors.sh): the
// page's keys, the choices' tables, the bytes a choice is kept in, and lists
// made from a picture of lines of our own, run on a model of the console's
// VRAM. No ROM and no card.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "vxcolor.h"

static int bad;
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); bad++; } } while (0)

static vxcv_t e;
static uint8_t list[VXCV_LIST_MAX], vram[0x4000];

// the kernel's commands that write VRAM; lose: a run at that address is lost on the way
static void run_list(const uint8_t *l, size_t len, int lose) {
    for (size_t i = 0; i < len;) {
        if (l[i] == 1) {
            int a = l[i + 1] | (l[i + 2] & 0x3F) << 8, n = l[i + 3];
            if (lose < a || lose >= a + n) memcpy(vram + a, l + i + 4, (size_t)n);
            i += 4 + (size_t)n;
        } else i += l[i] == 2 ? 2 + (size_t)l[i + 1] : l[i] == 3 ? 3 : 1;
    }
}
static void frames(int n, int lose) {
    static const vx_ay_t quiet;
    while (n--) {
        vxcv_sound(&e, &quiet, NULL, 0, false);
        run_list(list, vxcv_tv_frame(&e, list), lose);
    }
}
static bool same(void) { return !memcmp(vram, e.vram_pat, VXCV_BYTES) && !memcmp(vram + 0x2000, e.vram_col, VXCV_BYTES); }

// lines over the whole tube at the four brightnesses, moved a little by t
static void picture(int t) {
    static vx_vec_t v[96];
    for (int i = 0; i < 96; i++) {
        int x = (i % 12) * 380 - 2100 + t * 7, y = (i / 12) * 700 - 2500 + t * 5;
        v[i] = (vx_vec_t){.x0 = (int16_t)x, .y0 = (int16_t)y, .x1 = (int16_t)(x + 300), .y1 = (int16_t)(y + 600), .z = (uint8_t)(60 + 64 * (i & 3) - (i & 3))};
    }
    vxcv_vectors(&e, v, 96, NULL, 0);
}

// a key pressed and let go: what the step it was pressed in said, or the one it was let go in
static int press(vxcolor_t *c, unsigned k) {
    int r = vxcolor_step(c, k), q = vxcolor_step(c, 0);
    return q == VXC_CLOSED ? q : r;
}

int main(void) {
    vxcolor_t c;
    const int n = vxcolor_count();

    // ---- the keys
    vxcolor_init(&c);
    CHECK(c.now.id == VXC_WHITE && !vxcolor_changed(&c));
    CHECK(vxcolor_step(&c, VXC_K_UP | VXC_K_OK) == VXC_GAME);                   // the game's own keys
    vxcolor_step(&c, 0);
    for (int i = 0; i < n; i++) CHECK(press(&c, VXC_K_NEXT) == VXC_STEPPED);    // 0 or L, all the way round
    CHECK(c.now.id == VXC_WHITE && !vxcolor_changed(&c));
    CHECK(press(&c, VXC_K_PAGE) == VXC_DRAW && c.open && c.row == 0);
    CHECK(vxcolor_step(&c, 0) == VXC_PAGE);
    uint32_t seen = 0;
    for (int i = 0; i < n; i++) {                                               // each choice, going down
        CHECK(!(seen >> c.now.id & 1));
        seen |= 1u << c.now.id;
        CHECK(press(&c, VXC_K_DOWN) == VXC_DRAW);
    }
    CHECK(c.now.id == VXC_CUSTOM && c.row == n);                                // under the last one, its first colour
    const uint8_t from = c.now.from, to = c.now.to;
    CHECK(press(&c, VXC_K_RIGHT) == VXC_DRAW && c.now.from != from);
    CHECK(press(&c, VXC_K_LEFT) == VXC_DRAW && c.now.from == from);
    press(&c, VXC_K_DOWN);
    CHECK(press(&c, VXC_K_LEFT) == VXC_DRAW && c.now.to != to);
    press(&c, VXC_K_DOWN);
    CHECK(press(&c, VXC_K_RIGHT) == VXC_DRAW && c.now.dir == VXC_ACROSS);
    CHECK(press(&c, VXC_K_DOWN) == VXC_DRAW && c.row == 0 && c.now.id == VXC_WHITE);
    CHECK(press(&c, VXC_K_LEFT) == VXC_PAGE);                                   // nothing to change there
    int moved = 0;
    for (int i = 0; i < 40; i++) moved += vxcolor_step(&c, VXC_K_DOWN) == VXC_DRAW;
    CHECK(moved >= 4 && moved <= 6);                                            // held: once, then again and again
    vxcolor_step(&c, 0);
    for (unsigned k = VXC_K_OK; k <= VXC_K_PAGE; k *= 2) {                      // closed when the key is let go, and not before
        CHECK(vxcolor_step(&c, k) == VXC_PAGE && c.open);
        CHECK(vxcolor_step(&c, k) == VXC_PAGE && c.open);
        CHECK(vxcolor_step(&c, 0) == VXC_CLOSED && !c.open);
        CHECK(vxcolor_step(&c, 0) == VXC_GAME);
        press(&c, VXC_K_PAGE);
    }

    // ---- each choice on the console
    vxcolor_init(&c);
    vxcv_init(&e);
    memset(vram, 0x55, sizeof vram);                                            // (its own noise)
    for (int k = 0; k < n; k++) {
        vxcolor_pick(&c, k);
        vxcolor_apply(&c, &e);
        CHECK(e.flat == (k < 8));
        int stops = 0;
        for (int i = 0; i < VXCV_BYTES; i++)
            if (e.stop[i] > stops) stops = e.stop[i];
        CHECK(stops < VXCV_STOPS && (stops > 0) == !e.flat);
        CHECK(e.stop[12 * 256 + 31 * 8] == e.stop[12 * 256 + 25 * 8] && e.stop[12 * 256] == e.stop[12 * 256 + 6 * 8]);     // wide text: as the edges
        for (int s = 0; s <= stops; s++)
            for (int l = 0; l < 4; l++) {
                const int fg = e.ramp[l][s] >> 4;
                CHECK((e.ramp[l][s] & 15) == 1 && fg > 1);
                CHECK(l > 1 || (fg != 4 && fg != 6 && fg != 12));               // dark ones only for dim lines
            }
        for (int t = 0; t < 30; t++) { picture(t); frames(1, -1); }
        frames(200, -1);
        CHECK(!vxcv_backlog(&e) && same());
        // the page over it, and the game's picture again
        static uint8_t game[VXCV_W * VXCV_H], page[VXCV_W * VXCV_H], again[VXCV_W * VXCV_H];
        vxcv_screen(&e, game);
        c.row = (uint8_t)k;
        vxcolor_draw(&c, &e);
        frames(4, -1);
        CHECK(!vxcv_backlog(&e) && same());
        vxcv_screen(&e, page);
        int off = 0, edge = 0;
        for (int y = 0; y < VXCV_H; y++) {
            off += memcmp(page + y * VXCV_W + 8, game + y * VXCV_W + 48, VXCV_PW) != 0;     // moved, and otherwise the same
            for (int x = 0; x < 8; x++) edge += page[y * VXCV_W + x] > 1 || page[y * VXCV_W + 248 + x] > 1;
        }
        CHECK(!off && !edge);
        // a run the console loses comes back by itself
        const int at = 0x2000 + 8 * 256 + 8 * 23;                               // (a colour of the list's)
        vram[at] ^= 0x70;
        vram[at - 0x2000] ^= 0xFF;
        CHECK(!same());
        frames(200, -1);
        CHECK(same());
        picture(29);
        frames(4, 0x0A40);                                                      // and one lost on the way
        frames(200, -1);
        CHECK(same());
        vxcv_screen(&e, again);
        CHECK(!memcmp(game, again, sizeof game));
    }
    vxcolor_pick(&c, 0);
    vxcolor_apply(&c, &e);
    CHECK(e.ramp[0][0] == 0xF1 && e.ramp[1][0] == 0xE1 && e.ramp[2][0] == 0x51 && e.ramp[3][0] == 0x41);    // white, as ever

    // ---- the card's bytes
    uint8_t sec[512];
    vxcolor_blank(sec);
    CHECK(!vxcolor_get(&c, sec, 1));
    for (uint32_t g = 0; g < VXC_ENTRIES + 5; g++) {                            // (more games than a list holds)
        vxcolor_init(&c);
        vxcolor_pick(&c, (int)(g % (uint32_t)n));
        c.now.dir = (uint8_t)(g % VXC_DIRS);
        vxcolor_put(&c, sec, 1000 + g);
    }
    for (uint32_t g = 0; g < VXC_ENTRIES + 5; g++) {
        vxcolor_init(&c);
        const bool got = vxcolor_get(&c, sec, 1000 + g);
        CHECK(got == (g >= 5));                                                 // the oldest five are gone
        vxcolor_t w;
        vxcolor_init(&w);
        vxcolor_pick(&w, (int)(g % (uint32_t)n));
        if (got) CHECK(c.now.id == w.now.id && c.now.dir == g % VXC_DIRS && !vxcolor_changed(&c));
    }
    vxcolor_put(&c, sec, 1005);                                                 // one again: the newest now, and nobody goes
    CHECK(sec[5] == VXC_ENTRIES && vxcolor_get(&c, sec, 1005) && vxcolor_get(&c, sec, 1006));
    for (int i = 0; i < 512; i++) {                                             // a byte damaged: an empty list, white
        sec[i] ^= 0x10;
        CHECK(!vxcolor_get(&c, sec, 1010));
        sec[i] ^= 0x10;
    }
    CHECK(vxcolor_get(&c, sec, 1010));
    memset(sec, 0xE5, sizeof sec);
    CHECK(!vxcolor_get(&c, sec, 1010));
    vxcolor_put(&c, sec, 7);
    CHECK(sec[5] == 1 && vxcolor_get(&c, sec, 7));

    if (bad) printf("%d checks failed\n", bad);
    else puts("the colors are right");
    return bad != 0;
}
