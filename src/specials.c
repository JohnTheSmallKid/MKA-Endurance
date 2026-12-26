const int Restored_KhameleonSpecialsY[] = {
    0x4221, 0x3000019, 0x1A, 0x80000004, 0x80000002,
    0x4228, 0x3000019, 0x1D, 0x80000002, 0x80000001, -1 };
const int Restored_KhameleonSpecialsA[] = { 0, 0x3000019, 0x10, 0x80000004, 0x80000002, -1 };
const int Restored_KhameleonSpecialsB[] = { 0, 0x3000019, 0x20, 0x80000001, 0x80000001, -1 };

unsigned int Restored_SpecialJumpB[66] __attribute__((section(".data"))) = { 0 };
unsigned int Restored_SpecialJumpX[66] __attribute__((section(".data"))) = { 0 };
unsigned int Restored_SpecialJumpA[66] __attribute__((section(".data"))) = { 0 };
unsigned int Restored_SpecialJumpY[66] __attribute__((section(".data"))) = { 0 };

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
