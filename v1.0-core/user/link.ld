ENTRY(_start)
SECTIONS { . = 0x180000; .text : { *(.text*) } .rodata : { *(.rodata*) } .bss : { *(.bss*) } }
