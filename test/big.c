// big.c -- the big cartridges' test, on the computer itself (test/big.sh):
// mkbig.py's cartridge run by the plugin's own code, from a card made here,
// and its flash's saves, with the power cut at every one of their writes.
//   big GAME128 GAME192 GAME256 [CARD.img ...]
// No system ROM is needed: a stand-in starts the cartridge, and its text
// calls return at once. A CARD.img (a whole card, exFAT say) runs
// the saves again on it; it is read, never written.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "vxcard.h"
#include "vxsave.h"

static uint8_t *card;
static uint32_t card_secs;
static long writes, cut = -1;               // the write the power goes at, -1 never
static int bad;

#define CHECK(ok, ...) do { if (!(ok)) { bad++; printf("FAILED: " __VA_ARGS__); printf("\n"); } } while (0)

static bool rd(uint32_t lba, uint8_t *to) {
    if (lba >= card_secs || (cut >= 0 && writes > cut)) return false;
    memcpy(to, card + (size_t)lba * 512, 512);
    return true;
}
// what the writes since keep() wrote over, to put it back
static struct { uint32_t lba; uint8_t was[512]; } undo[4000];
static int nundo = -1;
static void keep(void) { nundo = 0; }
static void put_back(void) { while (nundo > 0) { nundo--; memcpy(card + (size_t)undo[nundo].lba * 512, undo[nundo].was, 512); } }

static bool wr(uint32_t lba, const uint8_t *from) {
    if (lba >= card_secs || (cut >= 0 && writes > cut)) return false;
    if (nundo >= 0) {
        if (nundo == 4000) { printf("more writes than the test keeps\n"); exit(1); }
        undo[nundo].lba = lba;
        memcpy(undo[nundo++].was, card + (size_t)lba * 512, 512);
    }
    // (the sector it goes at is half written)
    memcpy(card + (size_t)lba * 512, from, cut >= 0 && writes == cut ? 256 : 512);
    return writes++ != cut;
}

static void put16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

// a card with no partitions, in 4K clusters: 16 MB of FAT16, or 270 MB of FAT32
static void make_fat(bool fat32) {
    const unsigned fat = fat32 ? 544 : 17, first = 32 + 2 * fat;
    card_secs = fat32 ? 552000 : 33000;
    free(card);
    card = calloc(card_secs, 512);
    for (size_t k = (size_t)(first + 64) * 512; k < 9000 * 512; k++) card[k] = (uint8_t)(k * 7 >> 3);   // (not blank: a new file's bytes are any)
    uint8_t *b = card;
    memcpy(b, "\xEB\x3C\x90MSDOS5.0", 11);
    put16(b + 11, 512); b[13] = 8; put16(b + 14, 32); b[16] = 2; b[21] = 0xF8; put16(b + 24, 63); put16(b + 26, 255);
    put16(b + 32, card_secs & 0xFFFF); put16(b + 34, card_secs >> 16);
    if (fat32) {
        put16(b + 36, fat); b[44] = 2; b[48] = 1; b[66] = 0x29; memcpy(b + 71, "TEST       FAT32   ", 19);
        memcpy(b + 512, "RRaA", 4); memcpy(b + 512 + 484, "rrAa", 4); memset(b + 512 + 488, 0xFF, 8); b[1022] = 0x55; b[1023] = 0xAA;
    } else {
        put16(b + 17, 512); put16(b + 22, fat); b[36] = 0x80; b[38] = 0x29; memcpy(b + 43, "TEST       FAT16   ", 19);
    }
    b[510] = 0x55; b[511] = 0xAA;
    for (int f = 0; f < 2; f++) {
        if (fat32) memcpy(card + (32 + fat * f) * 512, "\xF8\xFF\xFF\x0F\xFF\xFF\xFF\x0F\xFF\xFF\xFF\x0F", 12);
        else memcpy(card + (32 + fat * f) * 512, "\xF8\xFF\xFF\xFF", 4);
    }
}

static uint8_t *image;
static fs_t fs;
static vxsave_t sv;

static int name16(const char *s, uint16_t *out) { int n = 0; for (; s[n]; n++) out[n] = (uint8_t)s[n]; return n; }

static void mount(void) {
    memset(&fs, 0, sizeof fs);
    CHECK(fs_mount(&fs, rd) == FS_OK, "the card doesn't mount");
    fs_set_writer(&fs, wr);
}

static void put_game(const char *from) {
    static uint8_t d[VX_BIG_SIZE];
    FILE *f = fopen(from, "rb");
    if (!f) { perror(from); exit(1); }
    uint32_t n = (uint32_t)fread(d, 1, sizeof d, f);
    fclose(f);
    uint16_t nm[16];
    fs_file_t e;
    bool made;
    fs_delete(&fs, "/", nm, name16("GAME.VEC", nm));
    CHECK(fs_create(&fs, "/", nm, name16("GAME.VEC", nm), n, &e, &made) == FS_OK && made && fs_open(&fs, &e) == FS_OK, "no room for the game");
    for (uint32_t k = 0; k < n / 512; k++) fs_write_sec(&fs, k, d + k * 512);
}

static uint32_t game_size, crc;
// the plugin's start: the game off the card, its save over it, the machine
static uint64_t start_game(void) {
    fs_file_t f;
    CHECK(fs_find(&fs, "/GAME.VEC", &f) == FS_OK && vxcard_read_big(&fs, &f, image, NULL), "the game doesn't read");
    game_size = (uint32_t)f.size;
    crc = vxcard_crc32(image, VX_BIG_SIZE);
    uint64_t t = vxsave_load(&sv, &fs, crc, image);
    vx_init_big(image, game_size, t, 0x101);
    return t;
}
static void run(int frames) { while (frames--) vx_run(25000); }

static int runs(void) { return vx_peek(0xC8F1); }
static void check_program(int want_runs, const char *what) {
    CHECK(vx_peek(0xC8F2) == 0xA5, "%s: the program didn't finish", what);
    CHECK(vx_peek(0xC8F0) == 0, "%s: its check %d found %02X", what, vx_peek(0xC8F0), vx_peek((uint16_t)(0xC900 + vx_peek(0xC8F0) - 1)));
    CHECK(runs() == want_runs, "%s: RUNS %d, not %d", what, runs(), want_runs);
}

static void saves(const char *what) {
    static uint8_t before[VX_BIG_SIZE], after[VX_BIG_SIZE], file[VX_BIG_SIZE];
    // a first run, saved a step at a time as the plugin does: nothing for a second, then a sector a step
    CHECK(start_game() == 0, "%s: a save before the first", what);
    memcpy(file, image, sizeof file);
    run(1);
    long w0 = writes;
    vxsave_step(&sv);
    for (int k = 0; k < VXSAVE_QUIET; k++) vxsave_step(&sv);
    CHECK(writes == w0, "%s: written too soon", what);
    int steps = 0;
    long most = 0;
    while (!vxsave_done(&sv) && steps++ < 100) { long w = writes; vxsave_step(&sv); if (steps > 2 && writes - w > most) most = writes - w; }
    CHECK(vxsave_done(&sv) && steps == 19 && most == 1, "%s: %d steps, up to %ld writes in one", what, steps, most);
    check_program(1, what);
    // again and again: each run finds what the last one left
    for (int n = 2; n <= 4; n++) {
        mount();
        CHECK(start_game() != 0, "%s: no save", what);
        run(1);
        check_program(n, what);
        CHECK(vxsave_finish(&sv), "%s: it doesn't finish", what);
    }
    // the game writes while a save is under way: the save has all of it
    mount();
    start_game();
    for (int k = 0; k < 3; k++) { run(1); vxsave_step(&sv); }
    for (int k = 0; k < VXSAVE_QUIET + 8; k++) vxsave_step(&sv);
    CHECK(sv.state != 0, "%s: no save under way", what);
    vx_reset();
    run(1);
    for (int k = 0; k < 200; k++) { if (k == 70) vxsave_again(&sv); vxsave_step(&sv); }
    CHECK(vxsave_done(&sv), "%s: not saved after a second write", what);
    memcpy(before, image, sizeof before);
    mount();
    start_game();
    CHECK(!memcmp(before, image, sizeof before), "%s: the save isn't what the game wrote", what);
    // the power cut at every write of the next save, and of the first one
    for (int first = 0; first < 2; first++) {
        if (first) {
            uint16_t nm[16];
            char s[16];
            snprintf(s, sizeof s, "%08X.SAV", crc);
            // (its two first sectors spoiled first: a new file can land where the deleted one was, and a
            // cut in the two writes before it is marked empty would bring that whole old save back)
            static const uint8_t junk[512] = {1};
            for (int h = 0; h < 2; h++) { memcpy(card + (size_t)fs_lba(&fs, h * VXSAVE_HALF) * 512, junk, 512); }
            CHECK(fs_delete(&fs, VXCARD_HOME, nm, name16(s, nm)) == FS_OK, "%s: its file isn't %s", what, s);
            memcpy(before, file, sizeof before);
        }
        keep();
        int old = 0, new = 0;
        for (long c = 0; c < 2000; c++) {
            put_back();
            mount();
            start_game();
            run(1);
            memcpy(after, image, sizeof after);
            writes = 0;
            cut = c;
            bool done = vxsave_finish(&sv);
            cut = -1;
            mount();
            start_game();
            bool is_old = !memcmp(image, before, sizeof before), is_new = !memcmp(image, after, sizeof after);
            CHECK(is_old || is_new, "%s: cut at write %ld, the save is neither the old nor the new", what, c);
            CHECK(!done || is_new, "%s: it said done, and it isn't there", what);
            old += is_old; new += is_new;
            if (done || bad > 20) break;
        }
        nundo = -1;
        CHECK(old > 5 && new, "%s: %d old, %d new", what, old, new);
        printf("%s: the power cut at each of %d writes of %s save: the old one every time, then the new\n", what, old, first ? "the first" : "a");
    }
    // the newest half damaged: the one before it; the game's own file as it was
    mount();
    start_game(); run(1); vxsave_finish(&sv);
    int n = runs();
    mount(); start_game(); run(1); vxsave_finish(&sv);
    CHECK(runs() == n + 1, "%s: RUNS %d after %d", what, runs(), n);
    card[(size_t)fs_lba(&fs, sv.newest * VXSAVE_HALF + 3) * 512 + 9] ^= 4;
    mount(); start_game(); run(1);
    CHECK(runs() == n + 1, "%s: a damaged save was used (RUNS %d)", what, runs());
    CHECK(vxsave_finish(&sv), "%s: no save after a damaged one", what);
    mount(); start_game(); run(1);
    CHECK(runs() == n + 2, "%s: the save after a damaged one isn't the newest", what);
    fs_file_t f;
    CHECK(fs_find(&fs, "/GAME.VEC", &f) == FS_OK && vxcard_read_big(&fs, &f, image, NULL) && !memcmp(image, file, sizeof file), "%s: the game's file changed", what);
}

int main(int argc, char **argv) {
    if (argc < 4) return 1;
    image = malloc(VX_BIG_SIZE);
    uint8_t *rom = vx_rom();
    memset(rom, 0x39, VX_ROM_SIZE);         // every call returns
    memcpy(rom + 0x1000, "\x10\xCE\xCB\xEA\x7E\x00\x20", 7);   // LDS #$CBEA, JMP $0020: the program, after its title
    rom[0x1FFE] = 0xF0; rom[0x1FFF] = 0x00;
    make_fat(false);
    static const char *const size[] = {"128K", "192K", "256K"};
    for (int k = 0; k < 3; k++) {
        mount();
        put_game(argv[1 + k]);
        CHECK(start_game() == 0, "%s: a save", size[k]);
        run(1);
        check_program(1, size[k]);
    }
    uint32_t to;
    CHECK(!vx_big_place(0x10000, 0, &to) && !vx_big_place(0x18000, 0, &to) && !vx_big_place(0x40200, 0, &to), "an odd size taken");
    if (!bad) printf("128K, 192K and 256K: every bank, PB6, /IRQ and the flash\n");
    saves("FAT16");
    make_fat(true);
    mount();
    put_game(argv[3]);
    saves("FAT32");
    for (int k = 4; k < argc; k++) {
        FILE *f = fopen(argv[k], "rb");
        if (!f) { perror(argv[k]); return 1; }
        fseek(f, 0, SEEK_END);
        card_secs = (uint32_t)(ftell(f) / 512);
        rewind(f);
        card = realloc(card, (size_t)card_secs * 512);
        if (fread(card, 512, card_secs, f) != card_secs) return 1;
        fclose(f);
        mount();
        put_game(argv[3]);
        saves(fs_type_name(&fs));
    }
    printf(bad ? "%d FAILED\n" : "all right\n", bad);
    return bad != 0;
}
