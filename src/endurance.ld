/*
 * Linker script for the Endurance code.
 *
 * Loads at 0x009C4A00, which is right where the original program ends (used
 * to be the start of the heap). The SLUS patch pushes the heap up to make
 * room and adds this as a new loadable segment.
 */

ENTRY(main_menu_endurance_case)

MEMORY
{
    endurance_area (rwx) : ORIGIN = 0x009C4A00, LENGTH = 0xD000    /* 52 KB (Endurance + the restored content). The pool budget at 0x0069F100
                                                                       stays 0xE31F80 no matter what this is.
                                                                       Linker will error if the code gets too big. */
}

SECTIONS
{
    .text   : { *(.text .text.*) }     > endurance_area
    .rodata : { *(.rodata .rodata.*) } > endurance_area
    .data   : { *(.data .data.* .sdata .sdata.*) } > endurance_area
    .bss    : { *(.bss .bss.* .sbss .sbss.* COMMON) } > endurance_area

    /DISCARD/ : { *(.comment) *(.MIPS.abiflags) *(.reginfo) *(.mdebug.*) *(.pdr) *(.gnu.attributes) }
}
