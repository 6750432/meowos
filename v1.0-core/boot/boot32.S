/* MeowOS v1.0 M0: 32-bit trampoline -> long mode. */
.code32
.section .boot, "ax"
.global _start
_start:
    cli
    movl $0x90000, %esp
    call serial_init
    movb $'A', %al
    call serial_putc
    movw $0x10, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %ss

    /* 清 3 个页表页：PML4/PDPT/PD */
    movl $0x200000, %edi
    xorl %eax, %eax
    movl $0x1000, %ecx
    cld
    rep stosl

    /* PML4[0] -> PDPT, PDPT[0] -> PD */
    movl $0x200000, %edi
    movl $0x201003, %eax
    movl %eax, (%edi)
    movl $0x201000, %edi
    movl $0x202003, %eax
    movl %eax, (%edi)

    /* PD: 512 × 2 MiB identity pages */
    movl $0x202000, %edi
    movl $0x203003, %eax
    movl %eax, (%edi)
    movl $0x203000, %edi
    movl $0x3, %eax
    movl $512, %ecx
1:
    movl %eax, (%edi)
    addl $0x1000, %eax
    addl $4, %edi
    loop 1b

    movb $'B', %al
    call serial_putc
    movl $0x200000, %edi
    movl $0xDEADBEEF, %eax
    call serial_hex
    movl %eax, (%edi)
    movl (%edi), %eax
    call serial_hex
    movl $0x201003, %eax
    movl %eax, (%edi)
    movl (%edi), %eax
    call serial_hex
    addl $0x1000, %edi
    movl (%edi), %eax
    call serial_hex
    addl $0x1000, %edi
    movl (%edi), %eax
    call serial_hex
    /* PAE + CR3 */
    movl %cr4, %eax
    orl $0x30, %eax
    movl %eax, %cr4
    movl $0x200000, %eax
    movl %eax, %cr3

    movb $'C', %al
    call serial_putc
    /* EFER.LME */
    movl $0xC0000080, %ecx
    rdmsr
    orl $0x100, %eax
    wrmsr

    movb $'D', %al
    call serial_putc
    lgdt gdt_desc
    movl $0x203400, %edi
    movl (%edi), %eax
    call serial_hex
    movb $'E', %al
    call serial_putc
    movl %cr4, %eax
    call serial_hex
    movl %cr3, %eax
    call serial_hex
    movl %cr0, %eax
    call serial_hex
    /* CR0.PG */
    movl %cr0, %eax
    orl $0x80000000, %eax
    movl %eax, %cr0
    .byte 0xEA
    .long long_entry
    .word 0x08
1:
    hlt
    jmp 1b

serial_init:
    movw $0x3F9, %dx
    xorl %eax, %eax
    outb %al, %dx
    movw $0x3FB, %dx
    movb $0x80, %al
    outb %al, %dx
    movw $0x3F8, %dx
    movb $1, %al
    outb %al, %dx
    movw $0x3F9, %dx
    xorl %eax, %eax
    outb %al, %dx
    movw $0x3FB, %dx
    movb $3, %al
    outb %al, %dx
    ret
serial_hex:
    pushl %ebx
    pushl %ecx
    pushl %eax
    movl %eax, %ebx
    movl $8, %ecx
1:  movl %ebx, %eax
    shrl $28, %eax
    cmpl $10, %eax
    jb 2f
    addl $('A' - 10), %eax
    jmp 3f
2:  addl $'0', %eax
3:  call serial_putc
    shll $4, %ebx
    loop 1b
    popl %eax
    popl %ecx
    popl %ebx
    ret

serial_putc:
    pushw %ax
    pushw %dx
    movw $0x3FD, %dx
1:  inb %dx, %al
    testb $0x20, %al
    jz 1b
    popw %dx
    popw %ax
    movw $0x3F8, %dx
    outb %al, %dx
    ret

.align 8
gdt:
    .quad 0
    .quad 0x00AF9A000000FFFF
    .quad 0x00CF92000000FFFF
gdt_end:
gdt_desc:
    .word gdt_end - gdt - 1
    .long gdt
