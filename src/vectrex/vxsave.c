// vxsave.c -- see vxsave.h.
#include "vxsave.h"

#include <string.h>

#include "vxcard.h"

enum { S_IDLE, S_OPEN, S_DATA, S_HEAD };

#define head vxcard_sec                 // (one sector's room for both: nothing here calls vxcard.c with it in use)

static uint32_t get32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static void put32(uint8_t *p, uint32_t v) {
    for (int k = 0; k < 4; k++) p[k] = (uint8_t)(v >> 8 * k);
}

static void name_of(uint32_t crc, char name[13]) {
    for (int k = 0; k < 8; k++) name[k] = "0123456789ABCDEF"[crc >> (28 - 4 * k) & 15];
    memcpy(name + 8, ".SAV", 5);
}

static bool open_file(vxsave_t *s) {
    char path[sizeof VXCARD_HOME + 13] = VXCARD_HOME "/";
    fs_file_t f;
    name_of(s->crc, path + sizeof VXCARD_HOME);
    return fs_find(s->fs, path, &f) == FS_OK && !f.is_dir && f.size == VXSAVE_SECTORS * 512 && fs_open(s->fs, &f) == FS_OK;
}

static bool make_file(vxsave_t *s) {
    char name[13];
    name_of(s->crc, name);
    if (!vxcard_make(s->fs, name, VXSAVE_SECTORS * 512)) return false;
    memset(head, 0, sizeof head);           // (its bytes are whatever the card held: an old save perhaps)
    return fs_write_sec(s->fs, 0, head) == FS_OK && fs_write_sec(s->fs, VXSAVE_HALF, head) == FS_OK;
}

static bool read_sec(fs_t *fs, uint32_t k, uint8_t *to) {
    uint32_t lba = fs_lba(fs, k);
    return lba && fs->read(lba, to);
}

static unsigned lowest(uint64_t mask) {
    unsigned k = 0;
    while (!(mask >> k & 1)) k++;
    return k;
}

// half h's first sector, if it is this game's: into head, and its number (0: it isn't)
static uint32_t read_head(vxsave_t *s, unsigned h) {
    if (!read_sec(s->fs, h * VXSAVE_HALF, head) || memcmp(head, "VXFS\1\0\0\0", 8) || get32(head + 12) != s->crc ||
        get32(head + 508) != vxcard_crc32(head, 508))
        return 0;
    return get32(head + 8);
}

// half h, whose first sector is in head: its data read through and checked, then into image
static bool take(vxsave_t *s, unsigned h, uint8_t *image) {
    const uint64_t mask = get32(head + 16) | (uint64_t)get32(head + 20) << 32;
    const uint32_t want = get32(head + 24);
    for (int pass = 0; pass < 2; pass++) {
        uint32_t at = h * VXSAVE_HALF + 1, sum = 0;
        for (uint64_t left = mask; left; left &= left - 1) {
            uint8_t *to = image + lowest(left) * VX_FLASH_SECTOR;
            for (unsigned k = 0; k < VX_FLASH_SECTOR; k += 512) {
                if (!read_sec(s->fs, at++, head)) return false;
                if (pass) memcpy(to + k, head, 512);
                else sum = vxcard_crc32_on(sum, head, 512);
            }
        }
        if (!pass && sum != want) return false;
    }
    s->mask = mask;
    return true;
}

uint64_t vxsave_load(vxsave_t *s, fs_t *fs, uint32_t crc, uint8_t *image) {
    memset(s, 0, sizeof *s);
    s->fs = fs;
    s->crc = crc;
    if (!open_file(s)) return 0;
    uint32_t n[2] = {read_head(s, 0), read_head(s, 1)};
    unsigned h = n[1] > n[0];
    for (int tries = 0; tries < 2; tries++, h ^= 1) {
        if (!n[h]) continue;
        // (a newer half whose data is damaged still has the higher number: the next save must pass it)
        if (n[h] > s->number) s->number = n[h];
        if (read_head(s, h) && take(s, h, image)) {
            s->newest = (uint8_t)h;
            return s->mask;
        }
    }
    return 0;
}

bool vxsave_done(const vxsave_t *s) {
    uint32_t n;
    vx_flash_touched(&n);
    return n == s->saved;
}

static void failed(vxsave_t *s) {
    s->state = S_IDLE;
    s->failed = true;
    s->wait = VXSAVE_RETRY;
}

static void work(vxsave_t *s) {
    const unsigned half = s->newest ^ 1;
    switch (s->state) {
    case S_OPEN:
        s->mask = s->left = vx_flash_touched(&s->doing);
        s->at = 1;
        s->sum = 0;
        if (!open_file(s) && !make_file(s)) { failed(s); return; }
        s->state = S_DATA;
        break;
    case S_DATA: {
        const uint8_t *from = vx_flash_sector(lowest(s->left)) + (s->at - 1) % (VX_FLASH_SECTOR / 512) * 512;
        memcpy(head, from, 512);            // (from the PSRAM: the card's write has it in SRAM)
        s->sum = vxcard_crc32_on(s->sum, head, 512);
        if (fs_write_sec(s->fs, half * VXSAVE_HALF + s->at, head) != FS_OK) { failed(s); return; }
        if (s->at++ % (VX_FLASH_SECTOR / 512) == 0) s->left &= s->left - 1;
        if (!s->left) s->state = S_HEAD;
        break;
    }
    case S_HEAD:
        memset(head, 0, sizeof head);
        memcpy(head, "VXFS\1", 5);
        put32(head + 8, s->number + 1);
        put32(head + 12, s->crc);
        put32(head + 16, (uint32_t)s->mask);
        put32(head + 20, (uint32_t)(s->mask >> 32));
        put32(head + 24, s->sum);
        put32(head + 508, vxcard_crc32(head, 508));
        if (fs_write_sec(s->fs, half * VXSAVE_HALF, head) != FS_OK) { failed(s); return; }
        s->number++;
        s->newest = (uint8_t)half;
        s->saved = s->doing;
        s->state = S_IDLE;
        s->failed = false;
        break;
    default: break;
    }
}

void vxsave_step(vxsave_t *s) {
    uint32_t n;
    vx_flash_touched(&n);
    if (n != s->seen) {                     // the game is writing: wait until it has done
        s->seen = n;
        s->state = S_IDLE;
        s->wait = VXSAVE_QUIET;
        return;
    }
    if (s->state != S_IDLE) { work(s); return; }
    if (n == s->saved) return;
    if (s->wait) { s->wait--; return; }
    s->state = S_OPEN;
}

bool vxsave_finish(vxsave_t *s) {
    if (vxsave_done(s)) return true;
    s->state = S_OPEN;                      // (from the start: the machine has stopped, so nothing changes under it)
    while (s->state != S_IDLE) work(s);
    return vxsave_done(s);
}

void vxsave_again(vxsave_t *s) {
    if (s->state != S_IDLE) s->state = S_OPEN;
}
