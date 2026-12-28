// vxcard.c -- see vxcard.h.
#include "vxcard.h"

#include <string.h>

#define MAX_FILES 96                // 8K files of the folder looked at

uint8_t vxcard_sec[512];            // (not on the stack: the plugin's is 2K)
#define sec vxcard_sec

static const struct { uint32_t crc; const char *name; } known[] = {
    {0xBA13FB57, "exec rom"},                   // MAME's exec_rom.bin
    {0x6D2BD167, "exec rom intl"},              // exec_rom_intl_284001-1.bin
    {0xA6E4DAC4, "fast boot"},                  // the two quick-start hacks MAME's driver lists
    {0x71DCF0F4, "fast boot intl"},
};

uint32_t vxcard_crc32_on(uint32_t crc, const uint8_t *d, uint32_t n) {
    crc = ~crc;
    while (n--) {
        crc ^= *d++;
        for (int i = 0; i < 8; i++) crc = (crc >> 1) ^ (0xEDB88320u & -(crc & 1));
    }
    return ~crc;
}

uint32_t vxcard_crc32(const uint8_t *d, uint32_t n) { return vxcard_crc32_on(0, d, n); }

const char *vxcard_system_rom(const uint8_t *d, uint32_t n) {
    if (n != VX_ROM_SIZE) return NULL;
    uint32_t crc = vxcard_crc32(d, n);
    for (unsigned i = 0; i < sizeof known / sizeof known[0]; i++)
        if (known[i].crc == crc) return known[i].name;
    return NULL;
}

int32_t vxcard_read(fs_t *fs, const fs_file_t *f, uint8_t *dst, uint32_t max, void (*tick)(void)) {
    if (f->is_dir || f->size > max || fs_open(fs, f) != FS_OK) return -1;
    uint32_t n = (uint32_t)f->size;
    for (uint32_t at = 0; at < n; at += 512) {
        uint32_t lba = fs_lba(fs, at / 512);
        if (!lba || !fs->read(lba, sec)) return -1;
        memcpy(dst + at, sec, n - at < 512 ? n - at : 512);
        if (tick) tick();
    }
    return (int32_t)n;
}

bool vxcard_read_big(fs_t *fs, const fs_file_t *f, uint8_t *image, void (*tick)(void)) {
    uint32_t to;
    if (f->is_dir || f->size > VX_BIG_SIZE || !vx_big_place((uint32_t)f->size, 0, &to) || fs_open(fs, f) != FS_OK) return false;
    memset(image, 0xFF, VX_BIG_SIZE);
    for (uint32_t at = 0; at < f->size; at += 512) {
        uint32_t lba = fs_lba(fs, at / 512);
        if (!lba || !fs->read(lba, sec)) return false;
        vx_big_place((uint32_t)f->size, at, &to);           // (a bank starts at a sector's start in all three sizes)
        memcpy(image + to, sec, 512);
        if (tick) tick();
    }
    return true;
}

static bool named(const char *name, const char *want) {
    for (; *name && *want; name++, want++) {
        char c = *name;
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        if (c != *want) return false;
    }
    return !*name && !*want;
}

// shared: a folder other plugins use too (/BIOS), where SYSTEM.BIN may be theirs
static const char *load_rom(fs_t *fs, const char *folder, bool shared, void (*tick)(void)) {
    static fs_dir_t dir;                // (too big for the stack)
    // the listing is in the pictures' room, as the messages are: the machine hasn't started
    _Static_assert(MAX_FILES * sizeof(fs_file_t) + 7 <= VX_SCRATCH, "the listing fits the pictures' room");
    fs_file_t *files = (fs_file_t *)(((uintptr_t)vx_scratch() + 7) & ~(uintptr_t)7);
    int n = 0, own = -1;
    fs_file_t e;
    if (fs_dir_open_path(fs, &dir, folder) != FS_OK) return NULL;
    while (n < MAX_FILES && fs_dir_next(fs, &dir, &e) == 1) {   // the listing first: reading a file moves fsro's map
        if (e.is_dir || e.size != VX_ROM_SIZE || dir.lname[0] == '.') continue;
        if (named(dir.lname, "EXEC_ROM.BIN") || (!shared && named(dir.lname, "SYSTEM.BIN"))) own = n;
        files[n++] = e;
    }
    // (a file with one of those names first: with a folder of games it saves reading every 8K one)
    for (int k = -1; k < n; k++) {
        int i = k < 0 ? own : k;
        if (i < 0 || (k >= 0 && i == own)) continue;
        if (vxcard_read(fs, &files[i], vx_rom(), VX_ROM_SIZE, tick) != VX_ROM_SIZE) continue;
        const char *name = vxcard_system_rom(vx_rom(), VX_ROM_SIZE);
        if (name) return name;
    }
    if (own >= 0 && vxcard_read(fs, &files[own], vx_rom(), VX_ROM_SIZE, tick) == VX_ROM_SIZE) return "your own";
    return NULL;
}

const char *vxcard_load_rom(fs_t *fs, void (*tick)(void)) {
    const char *name = load_rom(fs, VXCARD_BIOS, true, tick);
    return name ? name : load_rom(fs, VXCARD_HOME, false, tick);
}

// ---- the games' colours ---------------------------------------------------------------
// the file, opened, if it is there and is one of ours
static bool open_save(fs_t *fs) {
    fs_file_t f;
    return fs_find(fs, VXCARD_HOME "/" VXCARD_SAVE, &f) == FS_OK && !f.is_dir && f.size == VXC_SECTORS * 512 && fs_open(fs, &f) == FS_OK;
}

bool vxcard_load_colour(fs_t *fs, vxcolor_t *c, uint32_t crc) {
    uint32_t lba;
    return open_save(fs) && (lba = fs_lba(fs, (uint32_t)vxcolor_sector(crc))) && fs->read(lba, sec) && vxcolor_get(c, sec, crc);
}

static int name16(const char *s, uint16_t *out) {
    int n = 0;
    for (; s[n]; n++) out[n] = (uint8_t)s[n];
    return n;
}

bool vxcard_make(fs_t *fs, const char *file, uint32_t size) {
    uint16_t name[16];
    fs_file_t f;
    bool made;
    int n = name16(file, name);
    int r = fs_create(fs, VXCARD_HOME, name, n, size, &f, &made);
    if (r == FS_ENOFILE) {              // (no such folder: the system ROM was opened from another)
        n = name16(VXCARD_HOME + 1, name);
        if (fs_mkdir(fs, "/", name, n, &f, &made) != FS_OK) return false;
        n = name16(file, name);
        r = fs_create(fs, VXCARD_HOME, name, n, size, &f, &made);
    }
    return r == FS_OK && made && fs_open(fs, &f) == FS_OK;      // (not made: a file of that name that isn't ours)
}

static bool make_save(fs_t *fs) {
    if (!vxcard_make(fs, VXCARD_SAVE, VXC_SECTORS * 512)) return false;
    vxcolor_blank(sec);
    for (uint32_t k = 0; k < VXC_SECTORS; k++)
        if (fs_write_sec(fs, k, sec) != FS_OK) return false;
    return true;
}

bool vxcard_save_colour(fs_t *fs, vxcolor_t *c, uint32_t crc) {
    if (!fs->write || (!open_save(fs) && !make_save(fs))) return false;
    const uint32_t k = (uint32_t)vxcolor_sector(crc), lba = fs_lba(fs, k);
    if (!lba || !fs->read(lba, sec)) return false;
    vxcolor_put(c, sec, crc);
    if (fs_write_sec(fs, k, sec) != FS_OK) return false;
    c->kept = c->now;
    return true;
}
