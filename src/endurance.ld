ENTRY(main_menu_endurance_case)

MEMORY
{
    endurance_area (rwx) : ORIGIN = 0x009C4A00, LENGTH = CODE_AREA_SIZE
}

SECTIONS
{
    _code_start = ORIGIN(endurance_area);
    _code_end = ORIGIN(endurance_area) + LENGTH(endurance_area);
    .text   : { *(.text .text.*) }     > endurance_area
    .rodata : { *(.rodata .rodata.*) } > endurance_area
    .data   : { *(.data .data.* .sdata .sdata.*) } > endurance_area
    .bss    : {
        *(EXCLUDE_FILE(*rollback.o *input_online.o *network_memory.o *frostroom.o) .bss EXCLUDE_FILE(*rollback.o *input_online.o *network_memory.o *frostroom.o) .bss.*
          EXCLUDE_FILE(*rollback.o *input_online.o *network_memory.o *frostroom.o) .sbss EXCLUDE_FILE(*rollback.o *input_online.o *network_memory.o *frostroom.o) .sbss.*)
        *(EXCLUDE_FILE(*rollback.o *input_online.o *network_memory.o *frostroom.o) COMMON)
        . = ALIGN(64);
        _own_start = .;
        *(.bss .bss.* .sbss .sbss.* COMMON)
        . = ALIGN(64);
        _own_end = .;
    } > endurance_area

    /DISCARD/ : { *(.comment) *(.MIPS.abiflags) *(.reginfo) *(.mdebug.*) *(.pdr) *(.gnu.attributes) }
}
