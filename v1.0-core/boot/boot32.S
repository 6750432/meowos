/* MeowOS v1.0 M0: 32-bit trampoline -> 4-level paging -> long mode. */
.code32
.section .boot, "ax"
.global _start
_start:
    cli
    movl $0x90000, %esp
    movw $0x10, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %ss

    /* zero PML4 / PDPT / PD at 8 MiB */
    movl $0x800000, %edi
    xorl %eax, %eax
    movl $0x1800, %ecx
    cld
    rep stosl

    /* PML4[0] -> PDPT, PDPT[0] -> PD */
    movl $0x801007, %eax
    movl %eax, 0x800000
    movl $0x802007, %eax
    movl %eax, 0x801000

    /* identity 0..10 MiB, 2 MiB pages */
    movl $0x000087, %eax
    movl %eax, 0x802000
    movl $0x200087, %eax
    movl %eax, 0x802008
    movl $0x400087, %eax
    movl %eax, 0x802010
    movl $0x600087, %eax
    movl %eax, 0x802018
    movl $0x800087, %eax
    movl %eax, 0x802020

    /* higher-half alias: PML4[511] -> PDPT_H[510] -> PD_H[0] */
    movl $0x804003, %eax
    movl %eax, 0x800FF8
    movl $0x805003, %eax
    movl %eax, 0x804FF0
    movl $0x83, %eax
    movl %eax, 0x805000
    movl $0x200083, %eax
    movl %eax, 0x805008
    movl $0x400083, %eax
    movl %eax, 0x805010
    movl $0x600083, %eax
    movl %eax, 0x805018
    movl $0x800083, %eax
    movl %eax, 0x805020

    /* PAE + PSE */
    movl %cr4, %eax
    orl $0x30, %eax
    movl %eax, %cr4

    /* CR3 */
    movl $0x800000, %eax
    movl %eax, %cr3

    /* EFER.LME */
    movl $0xC0000080, %ecx
    rdmsr
    orl $0x100, %eax
    wrmsr

    lgdt gdt_desc

    /* CR0.PG */
    movl %cr0, %eax
    orl $0x80000000, %eax
    movl %eax, %cr0

    /* far jump: 64-bit code selector 0x08 */
    .byte 0xEA
    .long long_entry
    .word 0x08
1:
    hlt
    jmp 1b

.align 8
gdt:
    .quad 0
    .quad 0x00AF9A000000FFFF
    .quad 0x00CF92000000FFFF
gdt_end:
gdt_desc:
    .word gdt_end - gdt - 1
    .long gdt
