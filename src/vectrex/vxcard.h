// vxcard.h -- the plugin's files on the card, through fsro: the system ROM
// from /BIOS or /Vectrex, and the cartridge the menu opened. Portable: the
// plugin and the Mac test (test/card.sh, on disk images) share it.
//
// The system ROM is known by its size (8K) and CRC-32, whatever its name,
// as the Star Wars plugin knows its ROMs: MAME's exec_rom.bin, which
// GoodVect has as "Mine Storm (1982).vec", or one of the other three MAME
// lists. Failing those, an 8K file named EXEC_ROM.BIN or SYSTEM.BIN is taken
// as it is (a ROM of one's own; in /BIOS, which other plugins share, only
// EXEC_ROM.BIN). /BIOS is looked in first, then /Vectrex.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "../sdplayer/fsro.h"
#include "vx.h"
#include "vxcolor.h"

#define VXCARD_BIOS "/BIOS"             // the system ROM is looked for here first,
#define VXCARD_HOME "/Vectrex"          // then here (names match in any case: /VECTREX too)
#define VXCARD_SAVE "VECTREX.SAV"       // in there: the games' colours (vxcolor.h), 4K

extern uint8_t vxcard_sec[512];         // a card sector's room, for these and vxsave.c

uint32_t vxcard_crc32(const uint8_t *d, uint32_t n);
uint32_t vxcard_crc32_on(uint32_t crc, const uint8_t *d, uint32_t n);      // ...of more bytes after those (0 at the start)
// are these 8K a system ROM we know? (its name for the note, or NULL)
const char *vxcard_system_rom(const uint8_t *d, uint32_t n);

// a file's bytes into dst (at most max): its size, or -1 (too big, or a read
// failed). tick: called between sectors (the plugin serves the console), or NULL.
int32_t vxcard_read(fs_t *fs, const fs_file_t *f, uint8_t *dst, uint32_t max, void (*tick)(void));

// a big cartridge's file into the VX_BIG_SIZE bytes at image, each bank in its
// place (vx_big_place()); false: not such a file, or a read failed
bool vxcard_read_big(fs_t *fs, const fs_file_t *f, uint8_t *image, void (*tick)(void));

// the system ROM out of VXCARD_BIOS, or else VXCARD_HOME, into vx_rom():
// its name, or NULL if there is none in either
const char *vxcard_load_rom(fs_t *fs, void (*tick)(void));

// A new file of `size` bytes in VXCARD_HOME (made too, if it isn't there),
// opened; its bytes are whatever the card held. false: it couldn't be made,
// or there is one of that name already.
bool vxcard_make(fs_t *fs, const char *file, uint32_t size);        // (fs_set_writer() first)

// The games' colours. A game is known by its CRC-32 (vxcard_crc32() of the
// cartridge; of the system ROM for the game inside it), so its name and its
// place on the card don't matter. load: the game's choice into *c, if the
// file has one. save: *c written to the file, which is made the first time
// (its folder too). A sector is written after that, and the rest of the
// file is left alone. false: nothing was read or written, and *c is as it
// was. Both use fs_open(): the file it had open is closed.
bool vxcard_load_colour(fs_t *fs, vxcolor_t *c, uint32_t crc);
bool vxcard_save_colour(fs_t *fs, vxcolor_t *c, uint32_t crc);      // (fs_set_writer() first)
