ENTRY(_start)
SECTIONS {
    . = 0x100000;
    .boot : { *(.boot) }
    . = 0x101000;
    .text : { *(.text*) }
    .rodata : { *(.rodata*) }
    .data : { *(.data*) }
    .bss : { *(COMMON) *(.bss*) }
}
