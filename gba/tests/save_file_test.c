// Runs the real save_file.h over a small in-memory card that can lose power or fail at any operation.
#include <assert.h>
#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint8_t u8; typedef uint32_t u32; typedef u32 Result; typedef int FHandle;
typedef struct { u32 fsize; } FILINFO;
enum { RES_OK = 0, RES_FR_DISK_ERR = 8, RES_FR_NO_FILE = 11, RES_FR_EXIST = 15 };
#define FA_OPEN_EXISTING 0
#define FA_READ 1

#define SIZE 0x2800u  // not a multiple of the read buffer
typedef struct { char name[520]; u8 data[SIZE + 16]; u32 size; bool used; } File;
static File g_card[4];
static int g_op, g_failAt = -1, g_cutAt = -1;
static bool g_corrupt, g_failAfter;
static jmp_buf g_power;
static u32 g_pos;

static File* find(const char *name) {
    for (int i = 0; i < 4; i++) if (g_card[i].used && !strcmp(g_card[i].name, name)) return &g_card[i];
    return NULL;
}
static File* create(const char *name) {
    for (int i = 0; i < 4; i++) if (!g_card[i].used) {
        g_card[i].used = true; strcpy(g_card[i].name, name); g_card[i].size = 0; return &g_card[i];
    }
    abort();
}
static bool step(void) { const int op = g_op++; if (op == g_cutAt) longjmp(g_power, 1); return g_failAfter ? op < g_failAt : op != g_failAt; }

static void safeStrcpy(char *out, const char *in, size_t n) { strncpy(out, in, n - 1); out[n - 1] = 0; }
static Result fUnlink(const char *p) { if (!step()) return RES_FR_DISK_ERR; File *f = find(p); if (!f) return RES_FR_NO_FILE; f->used = false; return RES_OK; }
static Result fRename(const char *a, const char *b) {
    if (!step()) return RES_FR_DISK_ERR;
    File *f = find(a); if (!f) return RES_FR_NO_FILE; if (find(b)) return RES_FR_EXIST; strcpy(f->name, b); return RES_OK;
}
static Result fStat(const char *p, FILINFO *fi) { if (!step()) return RES_FR_DISK_ERR; File *f = find(p); if (!f) return RES_FR_NO_FILE; fi->fsize = f->size; return RES_OK; }
static Result fOpen(FHandle *h, const char *p, u8 mode) { (void)mode; if (!step()) return RES_FR_DISK_ERR; File *f = find(p); if (!f) return RES_FR_NO_FILE; *h = (int)(f - g_card); g_pos = 0; return RES_OK; }
static Result fRead(FHandle h, void *buf, u32 n, u32 *got) {
    if (!step()) return RES_FR_DISK_ERR;
    const u32 left = g_card[h].size - g_pos; *got = n < left ? n : left;
    memcpy(buf, g_card[h].data + g_pos, *got); g_pos += *got; return RES_OK;
}
static Result fClose(FHandle h) { (void)h; return RES_OK; }
static Result fsQuickWrite(const char *p, const void *data, u32 n) {
    File *f = find(p); if (!f) f = create(p);
    memcpy(f->data, data, n / 2); f->size = n / 2;  // a cut here leaves half a file
    if (!step()) return RES_FR_DISK_ERR;
    memcpy(f->data, data, n); f->size = n; if (g_corrupt) f->data[n - 1] ^= 1; return RES_OK;
}
#include "save_file.h"

static u8 g_old[SIZE], g_new[SIZE];
static bool holds(const char *name, const u8 *data) { File *f = find(name); return f && f->size == SIZE && !memcmp(f->data, data, SIZE); }
static void reset(bool withSave, bool withBackup) {
    memset(g_card, 0, sizeof(g_card)); g_op = 0; g_failAt = g_cutAt = -1; g_corrupt = g_failAfter = false;
    if (withSave) { File *f = create("a.sav"); memcpy(f->data, g_old, SIZE); f->size = SIZE; }
    if (withBackup) { File *f = create("a.sav.trinity-bak"); f->size = 3; }
}

int main(void) {
    for (u32 i = 0; i < SIZE; i++) { g_old[i] = (u8)(i * 7); g_new[i] = (u8)(i * 13 + 1); }
    int cuts = 0, fails = 0;
    for (int first = 0; first < 2; first++) for (int backup = 0; backup < 2; backup++) {
        const bool had = !first;
        reset(had, backup);
        assert(writeSave("a.sav", g_new, SIZE) == RES_OK && holds("a.sav", g_new) && !find("a.sav.trinity-tmp"));
        if (had) assert(holds("a.sav.trinity-bak", g_old));
        const int ops = g_op;

        for (int at = 0; at < ops; at++) {
            // Power lost: after the next start the save is the old or the new one, whole.
            reset(had, backup); g_cutAt = at;
            if (!setjmp(g_power)) { writeSave("a.sav", g_new, SIZE); assert(false); }
            g_cutAt = -1; cuts++;
            if (!find("a.sav")) recoverSave("a.sav", SIZE);
            if (had) assert(holds("a.sav", g_old) || holds("a.sav", g_new));
            else if (backup) assert(holds("a.sav", g_new) || find("a.sav")->size == 3);  // the older copy came back
            else assert(!find("a.sav") || holds("a.sav", g_new));

            // One failing operation: never reported as saved unless it was, and the next try works.
            reset(had, backup); g_failAt = at;
            const Result res = writeSave("a.sav", g_new, SIZE);
            assert(res != RES_OK || holds("a.sav", g_new));
            if (had) assert(holds("a.sav", g_old) || holds("a.sav", g_new));
            g_failAt = -1; fails++;
            assert(writeSave("a.sav", g_new, SIZE) == RES_OK && holds("a.sav", g_new));
        }
        reset(had, backup); g_corrupt = true;  // the card says yes and stores something else
        assert(writeSave("a.sav", g_new, SIZE) != RES_OK && !find("a.sav.trinity-tmp"));
        if (had) assert(holds("a.sav", g_old));
    }
    // No backup: not one of our swaps, so this is a game without a save.
    reset(false, false); File *f = create("a.sav.trinity-tmp"); f->size = SIZE;
    assert(recoverSave("a.sav", SIZE) == RES_FR_NO_FILE && !find("a.sav"));

    // The second rename and its undo both fail: the save is missing, and comes back whole.
    reset(true, true); assert(writeSave("a.sav", g_new, SIZE) == RES_OK);
    const int swap = g_op - 1;
    reset(true, true); g_failAt = swap; g_failAfter = true;
    assert(writeSave("a.sav", g_new, SIZE) != RES_OK && !find("a.sav"));
    g_failAt = -1; g_failAfter = false;
    assert(recoverSave("a.sav", SIZE) == RES_OK && holds("a.sav", g_new));

    // Only the previous save is left, or a new one cut short.
    for (int cut = 0; cut < 2; cut++) {
        reset(true, false); strcpy(find("a.sav")->name, "a.sav.trinity-bak");
        if (cut) create("a.sav.trinity-tmp")->size = 9;
        assert(recoverSave("a.sav", SIZE) == RES_OK && holds("a.sav", g_old));
    }
    // A card that does not answer is an error, never "no save".
    for (int at = 0; at < 3; at++) {
        reset(true, false); strcpy(find("a.sav")->name, "a.sav.trinity-bak"); g_failAt = at;
        const Result res = recoverSave("a.sav", SIZE);
        assert(res != RES_OK && res != RES_FR_NO_FILE);
    }
    // A save of another size came from elsewhere: it is kept for good, not only until the next save, and a cut in the
    // middle still leaves the new save or that copy.
    reset(true, true); find("a.sav")->size = 9;
    assert(writeSave("a.sav", g_new, SIZE) == RES_OK && find("a.sav.trinity-old")->size == 9);
    const int resized = g_op;
    for (int i = 0; i < 3; i++) assert(writeSave("a.sav", i & 1 ? g_new : g_old, SIZE) == RES_OK);
    assert(holds("a.sav", g_old) && holds("a.sav.trinity-bak", g_new) && find("a.sav.trinity-old")->size == 9);
    for (int backup = 0; backup < 2; backup++) for (int at = 0; at < resized; at++) {
        reset(true, backup); find("a.sav")->size = 9; g_cutAt = at;
        if (!setjmp(g_power)) writeSave("a.sav", g_new, SIZE);
        g_cutAt = -1;
        if (!find("a.sav")) recoverSave("a.sav", SIZE);
        assert(find("a.sav") ? holds("a.sav", g_new) || find("a.sav")->size == 9 || find("a.sav.trinity-old") : false);
    }
    // An old copy alone does not bring a deleted save back.
    reset(false, false); create("a.sav.trinity-old")->size = 9;
    assert(recoverSave("a.sav", SIZE) == RES_FR_NO_FILE);
    // The player's own ".bak" and ".tmp" are left alone.
    reset(true, false); create("a.sav.bak")->size = 5;
    assert(writeSave("a.sav", g_new, SIZE) == RES_OK && find("a.sav.bak")->size == 5);
    printf("GBA save: %d power cuts and %d failures, no save lost\n", cuts, fails);
}
