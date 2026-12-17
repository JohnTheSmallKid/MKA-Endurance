/*
 * Khameleon's special moves. The game matches special-move inputs in four
 * handlers, one per attack button (0x001FBE30 B, 0x001FC500 X, 0x001FCCD0 A,
 * 0x001FD4B0 Y), each a switch on the fighter's character (+0x2F0) that
 * hands that character's table to 0x00162300. A table: records
 * {condition, 0x3000000 | input window, script function, directions
 * 0x8000000n ...}, then -1. Hers are the Wii's (mk7.dol 0x804AC024-0x804AC07C;
 * the function numbers are her khameleon.mko's, the same on both).
 *
 * The switches cover characters 0-62; the exe patch moves each jump table
 * here with three more entries (63 and 64 as the default, 65 Khameleon),
 * widens its bound and points the switch at the copy.
 */

/* Y: Yellow Surge (down, back), Serpent's Shadow (back, forward) */
const int Restored_KhameleonSpecialsY[] = {
    0x4221, 0x3000019, 0x1A, 0x80000004, 0x80000002,
    0x4228, 0x3000019, 0x1D, 0x80000002, 0x80000001, -1 };
/* A: Square Wave (down, back) */
const int Restored_KhameleonSpecialsA[] = { 0, 0x3000019, 0x10, 0x80000004, 0x80000002, -1 };
/* B: Venom From Above (forward, forward) */
const int Restored_KhameleonSpecialsB[] = { 0, 0x3000019, 0x20, 0x80000001, 0x80000001, -1 };

/* filled in by the exe patch */
unsigned int Restored_SpecialJumpB[66] __attribute__((section(".data"))) = { 0 };
unsigned int Restored_SpecialJumpX[66] __attribute__((section(".data"))) = { 0 };
unsigned int Restored_SpecialJumpA[66] __attribute__((section(".data"))) = { 0 };
unsigned int Restored_SpecialJumpY[66] __attribute__((section(".data"))) = { 0 };

/* case 65: the table to 0x00162300, then on as a case without one does
   (its "no table" entry: sll $v0, $s0, 3, then the default) */
#define SPECIAL_CASE(name, table, no_table)                     \
    __asm__(".set push\n.set noreorder\n"                       \
            ".global " name "\n" name ":\n"                     \
            "    lui   $4, %hi(" table ")\n"                    \
            "    jal   0x00162300\n"                            \
            "    addiu $4, $4, %lo(" table ")\n"                \
            "    j     " no_table "\n"                          \
            "    nop\n"                                         \
            ".set pop\n")

SPECIAL_CASE("Restored_KhameleonCaseB", "Restored_KhameleonSpecialsB", "0x001FC470");
SPECIAL_CASE("Restored_KhameleonCaseA", "Restored_KhameleonSpecialsA", "0x001FD41C");
SPECIAL_CASE("Restored_KhameleonCaseY", "Restored_KhameleonSpecialsY", "0x001FDC80");

