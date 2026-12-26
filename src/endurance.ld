ENTRY(main_menu_endurance_case)

MEMORY
{
    endurance_area (rwx) : ORIGIN = 0x009C4A00, LENGTH = 0x13800
}

SECTIONS
{
    .text   : { *(.text .text.*) }     > endurance_area
    .rodata : { *(.rodata .rodata.*) } > endurance_area
    .data   : { *(.data .data.* .sdata .sdata.*) } > endurance_area
    .bss    : { *(.bss .bss.* .sbss .sbss.* COMMON) } > endurance_area

    /DISCARD/ : { *(.comment) *(.MIPS.abiflags) *(.reginfo) *(.mdebug.*) *(.pdr) *(.gnu.attributes) }
}
