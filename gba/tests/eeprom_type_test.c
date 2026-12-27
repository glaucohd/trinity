// Host test of the EEPROM size lookup. With a gba_db.bin as argument it also checks real entries.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32;
typedef struct { u8 sha1[20]; char serial[4]; u32 attr; } GbaDbEntry;
enum { SAVE_TYPE_EEPROM_64k = 2 };
#include "arm11/eeprom_type.h"

int main(int argc, char **argv) {
    const GbaDbEntry e[] = {{{0}, "BDQ", 0}, {{0}, "AAA", 2}, {{0}, "AAA", 3}, {{0}, "BBB", 0}, {{0}, "BBB", 2},
                            {{0}, "CCC", 14}, {{0}, "DDD", 2}, {{0}, "DDD", 15}, {{0}, "EEE", 0x10}};
    const u32 n = sizeof(e) / sizeof(*e);
#define LOOK(s) eepromTypeFromEntries(e, n, s, EEPROM_TYPE_UNKNOWN)
    assert(LOOK("BDQ") == 0 && LOOK("AAA") == 2 && LOOK("EEE") == 0);
    assert(LOOK("BBB") == EEPROM_TYPE_AMBIGUOUS && LOOK("CCC") == EEPROM_TYPE_AMBIGUOUS && LOOK("DDD") == EEPROM_TYPE_AMBIGUOUS);
    assert(LOOK("ZZZ") == EEPROM_TYPE_UNKNOWN);
    // Entries that arrive in separate blocks still have to agree.
    assert(eepromTypeFromEntries(e + 4, 1, "BBB", eepromTypeFromEntries(e + 3, 1, "BBB", EEPROM_TYPE_UNKNOWN)) == EEPROM_TYPE_AMBIGUOUS);
    if (argc > 1) {
        static GbaDbEntry db[4096];
        FILE *f = fopen(argv[1], "rb"); assert(f);
        const u32 count = (u32)fread(db, sizeof(*db), 4096, f); fclose(f);
        for (int i = 2; i < argc; i++) if (strlen(argv[i]) == 4) printf("%s: %u\n", argv[i], eepromTypeFromEntries(db, count, argv[i], EEPROM_TYPE_UNKNOWN));
    }
    puts("GBA save type: game code lookup passed");
}
