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

    /* zero PML4 / PDPT / PD */
    movl $0x200000, %edi
    xorl %eax, %eax
    movl $0x1400, %ecx
    cld
    rep stosl

    /* PML4[0] -> PDPT, PDPT[0] -> PD */
    movl $0x201003, %eax
    movl %eax, 0x200000
    movl $0x202003, %eax
    movl %eax, 0x201000

    /* one 2 MiB identity page: 0..2 MiB */
    movl $0x83, %eax
    movl %eax, 0x202000

    /* higher-half alias: PML4[511] -> PDPT_H[510] -> PD_H[0] */
    movl $0x204003, %eax
    movl %eax, 0x200FF8
    movl $0x205003, %eax
    movl %eax, 0x204FF0
    movl $0x83, %eax
    movl %eax, 0x205000

    /* PAE + PSE */
    movl %cr4, %eax
    orl $0x30, %eax
    movl %eax, %cr4

    /* CR3 */
    movl $0x200000, %eax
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
