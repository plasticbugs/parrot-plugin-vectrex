// vxcolor.c -- see vxcolor.h.
#include "vxcolor.h"

#include <string.h>

#include "font8.h"
#include "vdp.h"

// (built for size: none of it runs in a frame of the game's but the one a
// key changes the choice in)
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("Os")
#endif

// ---- the colours ------------------------------------------------------------------------
// The colours by VXC_ number, each at the beam's four brightnesses, the
// brightest first: the TMS9918's numbers. Most games draw most of their
// lines at the second, so that one has to be the colour too.
static const uint8_t ramps[VXC_COLOURS][4] = {
    [VXC_WHITE] = {15, 14, 5, 4},       // white, gray, light blue, dark blue
    [VXC_ICE] = {7, 5, 4, 4},           // cyan, light blue, dark blue
    [VXC_GREEN] = {3, 2, 12, 12},
    [VXC_YELLOW] = {11, 10, 10, 6},
    [VXC_RED] = {9, 8, 6, 6},
    [VXC_MAGENTA] = {13, 13, 13, 4},
    [VXC_CYAN] = {7, 7, 5, 4},
    [VXC_BLUE] = {5, 5, 4, 4},
    [VXC_SILVER] = {15, 14, 14, 5},     // (white beside red and yellow: its dim lines not blue)
};

typedef struct {
    char name[9];
    uint8_t id, dir, n, stops[VXCV_STOPS];
} choice_t;
static const choice_t choices[] = {
    {"WHITE", VXC_WHITE, 0, 1, {VXC_WHITE}},
    {"ICE", VXC_ICE, 0, 1, {VXC_ICE}},
    {"CYAN", VXC_CYAN, 0, 1, {VXC_CYAN}},
    {"BLUE", VXC_BLUE, 0, 1, {VXC_BLUE}},
    {"GREEN", VXC_GREEN, 0, 1, {VXC_GREEN}},
    {"YELLOW", VXC_YELLOW, 0, 1, {VXC_YELLOW}},
    {"RED", VXC_RED, 0, 1, {VXC_RED}},
    {"MAGENTA", VXC_MAGENTA, 0, 1, {VXC_MAGENTA}},
    {"RAINBOW", VXC_RAINBOW, VXC_DOWN, 6, {VXC_RED, VXC_YELLOW, VXC_GREEN, VXC_CYAN, VXC_BLUE, VXC_MAGENTA}},
    {"SUNSET", VXC_SUNSET, VXC_DOWN, 4, {VXC_BLUE, VXC_MAGENTA, VXC_RED, VXC_YELLOW}},
    {"FIRE", VXC_FIRE, VXC_DOWN, 3, {VXC_RED, VXC_YELLOW, VXC_SILVER}},
    {"OCEAN", VXC_OCEAN, VXC_DOWN, 3, {VXC_WHITE, VXC_CYAN, VXC_BLUE}},
    {"PRISM", VXC_PRISM, VXC_ACROSS, 6, {VXC_RED, VXC_YELLOW, VXC_GREEN, VXC_CYAN, VXC_BLUE, VXC_MAGENTA}},
    {"NEON", VXC_NEON, VXC_ACROSS, 3, {VXC_CYAN, VXC_BLUE, VXC_MAGENTA}},
    {"GLOW", VXC_GLOW, VXC_OUT, 3, {VXC_SILVER, VXC_YELLOW, VXC_RED}},
    {"CUSTOM", VXC_CUSTOM, 0, 0, {0}},
};
#define N_CHOICES ((int)(sizeof choices / sizeof choices[0]))
#define N_SINGLE  8                     // the first ones, each a colour of its own

static const choice_t *choice_of(const vxcolor_t *c) {
    for (int i = 0; i < N_CHOICES; i++)
        if (choices[i].id == c->now.id) return &choices[i];
    return &choices[0];
}

// which of the single colours this is (-1: none of them)
static int single(uint8_t id) {
    int i = N_SINGLE;
    while (--i >= 0 && choices[i].id != id) ;
    return i;
}

void vxcolor_init(vxcolor_t *c) {
    memset(c, 0, sizeof *c);
    c->now.from = VXC_RED;
    c->now.to = VXC_BLUE;
    c->kept = c->now;
}
int vxcolor_count(void) { return N_CHOICES; }
void vxcolor_pick(vxcolor_t *c, int n) { c->now.id = choices[n].id; }
void vxcolor_next(vxcolor_t *c) { vxcolor_pick(c, (int)(choice_of(c) - choices + 1) % N_CHOICES); }
bool vxcolor_changed(const vxcolor_t *c) { return memcmp(&c->now, &c->kept, sizeof c->now) != 0; }

// The choice's colours and direction. One of the player's own with the same
// colour twice is that colour.
static int stops_of(const vxcolor_t *c, const choice_t *ch, uint8_t *stops, int *dir) {
    *dir = ch->dir;
    int n = ch->n;
    memcpy(stops, ch->stops, sizeof ch->stops);
    if (ch->id == VXC_CUSTOM) {
        *dir = c->now.dir;
        n = 0;
        stops[n++] = c->now.from;
        if (c->now.to != c->now.from) stops[n++] = c->now.to;
    }
    return n;
}

// Where the gradient is at a place, 0-255 along its way. *r: the distance
// from the middle worked out last, where the next one's search starts (the
// places are taken down a column, so it is a step away at most).
static int along(int dir, int cx, int y, int *r) {
    if (dir == VXC_DOWN) return y * 4 / 3;
    const int x = cx * 8 + 4;
    int t;
    if (dir == VXC_ACROSS) {
        t = (x - (128 - VXCV_PW / 2)) * 256 / VXCV_PW;
    } else {                            // (a TV's pixel is 8/7 as wide as it is high)
        const int dx = x - 128, dy = 2 * y - 191, d2 = dx * dx * 64 / 49 + dy * dy / 4;
        while (*r * *r < d2) ++*r;
        while (*r && (*r - 1) * (*r - 1) >= d2) --*r;
        t = *r * 256 / 120;             // (the tube's sides are 91 from the middle, its corners 132)
    }
    return t < 0 ? 0 : t > 255 ? 255 : t;
}

#define MIX 40                          // of 256: so much of a colour's width, at each end, is mixed
void vxcolor_apply(const vxcolor_t *c, vxcv_t *e) {
    uint8_t stops[VXCV_STOPS];
    int dir, r = 0;
    const int n = stops_of(c, choice_of(c), stops, &dir);
    for (int l = 0; l < 4; l++)
        for (int s = 0; s < n; s++) e->ramp[l][s] = (uint8_t)(ramps[stops[s]][l] << 4 | 1);
    e->flat = n == 1;
    if (e->flat) memset(e->stop, 0, sizeof e->stop);
    // (all 32 columns of cells: the lines stay in the picture's 20, but a game's text can be wider)
    for (int cx = 0; cx < 32 && !e->flat; cx++)
        for (int y = 0; y < VXCV_H; y += 2) {
            const int p = along(dir, cx, y, &r) * n, f = p & 255, s = p >> 8;
            uint8_t *at = e->stop + (y >> 3) * 256 + cx * 8 + (y & 7);
            // near its border with the one before, or with the next, every second line is that one's
            at[0] = (uint8_t)(f < MIX && s > 0 ? s - 1 : s);
            at[1] = (uint8_t)(f >= 256 - MIX && s < n - 1 ? s + 1 : s);
        }
    e->dirty = true;
}

// ---- the page's keys ----------------------------------------------------------------------
#define REPEAT_FIRST 20                 // steps a direction is held before it repeats
#define REPEAT_EVERY 5                  // and then every this many

// the player's own gradient has three rows more, under its name: its two colours and its direction
static int rows_of(const vxcolor_t *c) { return N_CHOICES + (c->now.id == VXC_CUSTOM ? 3 : 0); }

// one of the single colours to the next of them (by 1 or -1)
static uint8_t turn(uint8_t id, int by) { return choices[(single(id) + by + N_SINGLE) % N_SINGLE].id; }

int vxcolor_step(vxcolor_t *c, unsigned keys) {
    const uint8_t now = (uint8_t)keys, pressed = (uint8_t)(now & ~c->held);
    c->held = now;
    if (!c->open) {
        if (pressed & VXC_K_PAGE) {
            c->open = true;
            c->closing = false;
            c->rep = 0;
            c->row = (uint8_t)(choice_of(c) - choices);
            return VXC_DRAW;
        }
        if (!(pressed & VXC_K_NEXT)) return VXC_GAME;
        vxcolor_next(c);
        return VXC_STEPPED;
    }
    // the key that closes it does so when it is let go, so the game never
    // sees it (a fire button fires)
    if (c->closing || (pressed & (VXC_K_OK | VXC_K_PAGE))) {
        c->closing = (now & (VXC_K_OK | VXC_K_PAGE)) != 0;
        if (c->closing) return VXC_PAGE;
        c->open = false;
        return VXC_CLOSED;
    }
    // a direction: once when pressed, then again and again while it is held
    const uint8_t dirs = now & (VXC_K_UP | VXC_K_DOWN | VXC_K_LEFT | VXC_K_RIGHT);
    uint8_t go = pressed & (dirs | VXC_K_NEXT);
    if (!dirs) c->rep = 0;
    else if (++c->rep >= REPEAT_FIRST) {
        c->rep = REPEAT_FIRST - REPEAT_EVERY;
        go |= dirs;
    }
    const int n = rows_of(c), by = go & VXC_K_LEFT ? -1 : go & VXC_K_RIGHT ? 1 : 0;
    if (go & VXC_K_NEXT) {
        vxcolor_next(c);
        c->row = (uint8_t)(choice_of(c) - choices);
    } else if (go & (VXC_K_UP | VXC_K_DOWN)) {
        c->row = (uint8_t)((c->row + (go & VXC_K_UP ? n - 1 : 1)) % n);
        if (c->row < N_CHOICES) vxcolor_pick(c, c->row);
    } else if (by && c->row >= N_CHOICES) {
        if (c->row == N_CHOICES) c->now.from = turn(c->now.from, by);
        else if (c->row == N_CHOICES + 1) c->now.to = turn(c->now.to, by);
        else c->now.dir = (uint8_t)((c->now.dir + by + VXC_DIRS) % VXC_DIRS);
    } else {
        return VXC_PAGE;
    }
    return VXC_DRAW;
}

// ---- the page -----------------------------------------------------------------------------
// The picture's 20 columns of cells move from 6-25 to 1-20, and the list has
// 21-30, clear of the TV's edge. A name is in its own colours: a gradient's
// from its first to its last, a single one's as its bright lines are and then
// as the less bright ones are. The one picked is a bar of them.
#define LIST_COL  21
#define LIST_COLS 10
#define ROW(i)    (1 + (i) + ((i) >= N_SINGLE))     // (a row empty between the two kinds)
#define HINT_ROW  22

static const uint8_t arrows[2][8] = {{0x04, 0x0C, 0x1C, 0x3C, 0x1C, 0x0C, 0x04, 0}, {0x20, 0x30, 0x38, 0x3C, 0x38, 0x30, 0x20, 0}};

static void cell(vxcv_t *e, int col, int row, const uint8_t *glyph, uint8_t colour, bool bar) {
    for (int r = 0; r < 8; r++) {
        unsigned a = (unsigned)(row * 256 + col * 8 + r);
        e->want_pat[a] = bar ? (uint8_t)~glyph[r] : glyph[r];
        e->want_col[a] = colour;
    }
}

// a row of the list: s from column `in` on, in n colours; turns: with arrows
// about it, left and right change it
static void name(vxcv_t *e, int row, int in, const char *s, const uint8_t *colours, int n, bool bar, bool turns) {
    const int len = (int)strlen(s);
    for (int k = 0; k < LIST_COLS; k++) {
        const int i = k - in;
        const bool on = i >= 0 && i < len;
        const uint8_t *g = turns && k == in - 1 ? arrows[0] : turns && k == LIST_COLS - 1 ? arrows[1] : font8[on ? s[i] - 32 : 0];
        cell(e, LIST_COL + k, row, g, colours[bar ? k * n / LIST_COLS : on ? i * n / len : 0], bar);
    }
}

void vxcolor_draw(const vxcolor_t *c, vxcv_t *e) {
    for (int r = 0; r < VXCV_BYTES; r += 256) {
        memmove(e->want_pat + r + 8, e->want_pat + r + 48, VXCV_PW);
        memmove(e->want_col + r + 8, e->want_col + r + 48, VXCV_PW);
        memset(e->want_pat + r, 0, 8);
        memset(e->want_pat + r + 8 + VXCV_PW, 0, 256 - 8 - VXCV_PW);
    }
    static const char *const dirs[VXC_DIRS] = {"DOWN", "ACROSS", "OUT"};
    for (int i = 0; i < rows_of(c); i++) {
        uint8_t stops[VXCV_STOPS], colours[VXCV_STOPS];
        int dir, n = 1;
        const bool own = i >= N_CHOICES;            // a row of the player's own gradient
        const char *s;
        if (!own) {
            n = stops_of(c, &choices[i], stops, &dir);
            s = choices[i].name;
        } else if (i == N_CHOICES + 2) {
            stops[0] = VXC_SILVER;
            s = dirs[c->now.dir];
        } else {
            stops[0] = i == N_CHOICES ? c->now.from : c->now.to;
            s = choices[single(stops[0])].name;
        }
        for (int k = 0; k < n; k++) colours[k] = (uint8_t)(ramps[stops[k]][0] << 4 | 1);
        if (n == 1) colours[n++] = (uint8_t)(ramps[stops[0]][1] << 4 | 1);
        name(e, ROW(i), own ? 2 : 1, s, colours, n, i == c->row, i == c->row && own);
    }
    static const uint8_t gray = C_GRAY << 4 | 1;
    name(e, HINT_ROW, 1, "FIRE: OK", &gray, 1, false, false);
    e->dirty = true;
}

// ---- the card's bytes ----------------------------------------------------------------------
// 0 "VXCL", 4 a 1, 5 the count, 6 the check (2 bytes), then the entries
#define AT(i) (8 + 8 * (i))

static uint16_t check(const uint8_t *sec) {
    uint16_t k = 0x5A5A;
    for (int i = 0; i < 512; i++)
        if (i != 6 && i != 7) k = (uint16_t)((k << 1 | k >> 15) ^ sec[i]);
    return k;
}
static void seal(uint8_t *sec) {
    const uint16_t k = check(sec);
    sec[6] = (uint8_t)k;
    sec[7] = (uint8_t)(k >> 8);
}
static bool good(const uint8_t *sec) {
    const uint16_t k = check(sec);
    return !memcmp(sec, "VXCL\1", 5) && sec[5] <= VXC_ENTRIES && sec[6] == (uint8_t)k && sec[7] == (uint8_t)(k >> 8);
}

void vxcolor_blank(uint8_t sec[512]) {
    memset(sec, 0, 512);
    memcpy(sec, "VXCL\1", 5);
    seal(sec);
}

static int find(const uint8_t *sec, uint32_t crc) {
    const uint8_t b[4] = {(uint8_t)crc, (uint8_t)(crc >> 8), (uint8_t)(crc >> 16), (uint8_t)(crc >> 24)};
    for (int i = 0; i < sec[5]; i++)
        if (!memcmp(sec + AT(i), b, 4)) return i;
    return -1;
}

bool vxcolor_get(vxcolor_t *c, const uint8_t sec[512], uint32_t crc) {
    if (!good(sec)) return false;
    const int i = find(sec, crc);
    if (i < 0) return false;
    const uint8_t *b = sec + AT(i) + 4;
    const vxcolor_pick_t p = {b[0], b[1], b[2], b[3]};
    if (single(p.from) < 0 || single(p.to) < 0 || p.dir >= VXC_DIRS) return false;
    int k = 0;
    while (k < N_CHOICES && choices[k].id != p.id) k++;
    if (k == N_CHOICES) return false;               // (a newer plugin's)
    c->now = c->kept = p;
    return true;
}

void vxcolor_put(const vxcolor_t *c, uint8_t sec[512], uint32_t crc) {
    if (!good(sec)) vxcolor_blank(sec);
    int i = find(sec, crc), n = sec[5];
    if (i < 0 && n == VXC_ENTRIES) i = 0;           // full: the oldest goes
    if (i >= 0) {                                   // the newest last
        memmove(sec + AT(i), sec + AT(i + 1), (size_t)(n - i - 1) * 8);
        n--;
    }
    uint8_t *b = sec + AT(n);
    for (int k = 0; k < 4; k++) b[k] = (uint8_t)(crc >> 8 * k);
    b[4] = c->now.id;
    b[5] = c->now.from;
    b[6] = c->now.to;
    b[7] = c->now.dir;
    sec[5] = (uint8_t)(n + 1);
    seal(sec);
}
