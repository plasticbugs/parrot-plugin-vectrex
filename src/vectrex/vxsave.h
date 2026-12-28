// vxsave.h -- what a big cartridge's game has written to its flash (its
// scores, its settings, a character), kept on the card. The game's own file
// is never written. Portable: the plugin and test/big.c share it.
//
// The file is /Vectrex/XXXXXXXX.SAV, XXXXXXXX the CRC-32 of the game, so its
// name and its place on the card don't matter. It has two halves, each a
// whole save: a sector that says what it is, then the 4K sectors of the
// flash that differ from the game's file. A save goes into the half that
// isn't the newest, its first sector last. So a power cut at any moment
// leaves the save before it as it was.
//
//   first sector (little-endian):
//     0  "VXFS", 1 (the version)       8  the save's number (the highest is the newest)
//    12  the game's CRC-32            16  the flash's sectors that follow, a bit each (64)
//    24  the CRC-32 of those          508 the CRC-32 of bytes 0-507
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "../sdplayer/fsro.h"
#include "vx.h"

#define VXSAVE_HALF    (1 + VX_FLASH_SECTORS * (VX_FLASH_SECTOR / 512))     // card sectors
#define VXSAVE_SECTORS (2 * VXSAVE_HALF)
#define VXSAVE_QUIET   60           // steps without a write to the flash before it is saved: a second
#define VXSAVE_RETRY   600          // steps before a save that failed is tried again

typedef struct {
    fs_t *fs;
    uint32_t crc;                   // the game's
    uint32_t number;                // the newest save's (0: none yet)
    uint8_t newest;                 // the half it is in
    uint8_t state;                  // 0: nothing being written
    bool failed;                    // the last try didn't work
    uint32_t saved, seen;           // the flash's count of writes: as the card has it, as the last step saw it
    uint32_t doing;                 // ...as the save being written has it
    uint32_t wait;                  // steps to go
    uint64_t mask, left;            // the flash sectors in this save; those not written yet
    uint32_t at;                    // the next card sector of the half
    uint32_t sum;                   // the CRC-32 so far
} vxsave_t;

// A game of this CRC-32 starts, its flash in image as its file has it: the
// newest save that is whole goes over it. Returns the sectors it had (for
// vx_init_big()), 0 for none.
uint64_t vxsave_load(vxsave_t *s, fs_t *fs, uint32_t crc, uint8_t *image);
// Once a TV frame: a second after the game's last write, the save, a card
// sector a step (the first step finds the file, or makes it).
void vxsave_step(vxsave_t *s);
// the card has everything the game wrote
bool vxsave_done(const vxsave_t *s);
// the rest at once (on the way back to the menu): vxsave_done()
bool vxsave_finish(vxsave_t *s);
// fs has had another file open: a save under way starts again
void vxsave_again(vxsave_t *s);
