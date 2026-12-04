// vxcolor: the beam's colours, as the player picks them. A colour or a
// gradient across the screen, standing in for a game's plastic overlay; the
// page it is picked on; and the bytes a game's choice is kept in. Portable C
// (no pico-sdk): the plugin and the Mac tests share it.
//
// A gradient is a list of up to VXCV_STOPS colours and a direction: from the
// top down, from left to right, or from the middle out. vxcolor_apply()
// works it out once, when the choice changes: which of its colours each 8 x 1
// pixels have (the TMS9918 takes one for each), and each colour's byte at
// four brightnesses. vxcv_vectors() then looks them up, so a gradient costs
// the console nothing and the cart two loads a pixel more than one colour.
// Where two of its colours meet, a few lines take them in turn.
//
// The page (vxcolor_step(), vxcolor_draw()) stands to the right of the
// game's own picture, which moves over for it and shows each choice as it
// is picked. The game waits.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "vxcv.h"

// a game's choice, as it is kept
typedef struct {
    uint8_t id;                         // VXC_*
    uint8_t from, to, dir;              // the player's own gradient: two colours (VXC_WHITE to VXC_MAGENTA) and VXC_DOWN...
} vxcolor_pick_t;

// The choices. Their numbers are in the players' files: never give one
// another's, and put a new one after the last.
enum { VXC_WHITE, VXC_ICE, VXC_GREEN, VXC_YELLOW, VXC_RED, VXC_MAGENTA, VXC_CYAN, VXC_BLUE, VXC_SILVER, VXC_COLOURS,
       VXC_CUSTOM = 16, VXC_RAINBOW, VXC_FIRE, VXC_SUNSET, VXC_OCEAN, VXC_PRISM, VXC_GLOW, VXC_NEON };
enum { VXC_DOWN, VXC_ACROSS, VXC_OUT, VXC_DIRS };

typedef struct {
    vxcolor_pick_t now;                 // the choice
    vxcolor_pick_t kept;                // ...as the card has it
    bool open;                          // the page is up
    bool closing;                       // a key to close it is down: it closes when that is let go
    uint8_t row;                        // the row picked
    uint8_t held, rep;                  // the last step's keys; steps a direction has been held
} vxcolor_t;

void vxcolor_init(vxcolor_t *c);        // white
int vxcolor_count(void);                // the choices, in the page's order (0 is white)
void vxcolor_pick(vxcolor_t *c, int n); // choice n of them
void vxcolor_next(vxcolor_t *c);        // the next one (keypad 0, a pad's L)
// the choice into the tables vxcv_vectors() draws with
void vxcolor_apply(const vxcolor_t *c, vxcv_t *e);
// the card doesn't have this choice yet
bool vxcolor_changed(const vxcolor_t *c);

// ---- the page -------------------------------------------------------------------------
// the keys held, for vxcolor_step()
enum { VXC_K_UP = 1, VXC_K_DOWN = 2, VXC_K_LEFT = 4, VXC_K_RIGHT = 8,
       VXC_K_OK = 16,                   // a fire button, a pad's face button: closes it
       VXC_K_PAGE = 32,                 // keypad #, a pad's R: opens it, and closes it
       VXC_K_NEXT = 64 };               // keypad 0, a pad's L: the next choice, page or no page
// what vxcolor_step() says
enum { VXC_GAME,                        // no page: the game runs
       VXC_STEPPED,                     // no page, and the choice has changed
       VXC_PAGE,                        // the page is up, as it was
       VXC_DRAW,                        // the page is up and wants drawing (opened, or something changed)
       VXC_CLOSED };                    // it has closed: the game's picture again. No key that closed it is down any more.
int vxcolor_step(vxcolor_t *c, unsigned keys);       // once a TV frame
// the page over the picture vxcv_vectors() has just drawn in the choice's colours
void vxcolor_draw(const vxcolor_t *c, vxcv_t *e);

// ---- the card's bytes -----------------------------------------------------------------
// A file of VXC_SECTORS sectors, each a list of its own: "VXCL", a count and
// a check byte, then VXC_ENTRIES of 8 bytes, the oldest first: a game's
// CRC-32 and its choice. A game's sector is its CRC's, so only one is ever
// read or written. When a list is full its oldest entry goes.
#define VXC_SECTORS 8
#define VXC_ENTRIES 63
static inline int vxcolor_sector(uint32_t crc) { return (int)(crc % VXC_SECTORS); }
void vxcolor_blank(uint8_t sec[512]);                // a list with nothing in it
// the game's choice, if the list has one; one that is damaged counts as empty
bool vxcolor_get(vxcolor_t *c, const uint8_t sec[512], uint32_t crc);
void vxcolor_put(const vxcolor_t *c, uint8_t sec[512], uint32_t crc);
