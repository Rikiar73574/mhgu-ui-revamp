OUTPUT_FORMAT(elf32-littlearm)
OUTPUT_ARCH(arm)
ENTRY(equipment_filter)
SECTIONS {
    . = 0;
    .payload : {
        *(.text.equipment_filter)
        *(.text .text.* .rodata .rodata.*)
    }
    /DISCARD/ : { *(.ARM.exidx* .ARM.extab* .comment .note*) }
    ASSERT(equipment_filter == 0, "filter entry must be first")
    ASSERT(SIZEOF(.payload) <= 4096, "filter exceeds the reload bank")
    ASSERT(SIZEOF(.data) == 0 && SIZEOF(.bss) == 0 && SIZEOF(.got) == 0,
           "filter payload must have no writable globals or external references")
}
