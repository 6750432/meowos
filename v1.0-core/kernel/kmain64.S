/* MeowOS v1.0 M1: pure assembly IDT/PIC/PIT/keyboard bring-up. */
.code64
.section .text, "ax"
.global kmain64
.extern serial_puts
.extern serial_putc

kmain64:
    cli
    cld
    call serial_init
    lea msg_m1(%rip), %rsi
    call serial_puts
    call setup_gdt

    /* bump physical page allocator smoke test */
    movq $0x300000, next_page(%rip)
    call pmm_alloc
    lea msg_pmm(%rip), %rsi
    call serial_puts
    call serial_hex
    movb $'\n', %al
    call serial_putc

    /* zero IDT (4096 bytes) */
    cld
    lea idt(%rip), %rdi
    xorl %eax, %eax
    movl $512, %ecx
    rep stosq

    /* build 48 IDT gates from isr_table */
    lea isr_table(%rip), %rsi
    lea idt(%rip), %rdi
    xorl %edx, %edx
1:
    movq (%rsi,%rdx,8), %rax
    movw %ax, 0(%rdi)
    movw $0x08, 2(%rdi)
    movb $0, 4(%rdi)
    movb $0x8E, 5(%rdi)
    shrq $16, %rax
    movw %ax, 6(%rdi)
    shrq $16, %rax
    movl %eax, 8(%rdi)
    movl $0, 12(%rdi)
    addq $16, %rdi
    incq %rdx
    cmpq $48, %rdx
    jb 1b

    /* int 0x80 gate: DPL=3, 64-bit interrupt gate */
    lea idt(%rip), %rdi
    addq $0x800, %rdi
    lea syscall_entry(%rip), %rax
    movw %ax, 0(%rdi)
    movw $0x08, 2(%rdi)
    movb $0, 4(%rdi)
    movb $0xEE, 5(%rdi)
    shrq $16, %rax
    movw %ax, 6(%rdi)
    shrq $16, %rax
    movl %eax, 8(%rdi)
    movl $0, 12(%rdi)

    lea idt(%rip), %rax
    lea idt_desc(%rip), %rdi
    movw $4095, 0(%rdi)
    movq %rax, 2(%rdi)
    lidt idt_desc(%rip)
    movq $0, ticks(%rip)

    /* PIC remap: IRQ0..15 -> 0x20..0x2F */
    movb $0x11, %al
    outb %al, $0x20
    outb %al, $0xA0
    movb $0x20, %al
    outb %al, $0x21
    movb $0x28, %al
    outb %al, $0xA1
    movb $0x04, %al
    outb %al, $0x21
    movb $0x02, %al
    outb %al, $0xA1
    movb $0x01, %al
    outb %al, $0x21
    outb %al, $0xA1
    movb $0xFC, %al          /* unmask IRQ0/IRQ1 */
    outb %al, $0x21
    movb $0xFF, %al
    outb %al, $0xA1

    /* PIT 100 Hz */
    movb $0x36, %al
    outb %al, $0x43
    movw $11932, %ax
    outb %al, $0x40
    movb %ah, %al
    outb %al, $0x40

    /* copy raw user hello to 0x180000 */
    lea user_code(%rip), %rsi
    movl $0x180000, %edi
    movl $user_len, %ecx
    cld
    rep movsb

    sti
    /* iretq to ring3: SS, RSP, RFLAGS, CS, RIP */
    pushq $0x33
    pushq $0x1A0000
    pushq $0x202
    pushq $0x2B
    pushq $0x180000
    iretq
2:
    hlt
    jmp 2b

/* ---------------- GDT / TSS ---------------- */
setup_gdt:
    /* zero 104-byte TSS */
    cld
    lea tss(%rip), %rdi
    xorl %eax, %eax
    movl $13, %ecx
    rep stosq
    lea tss(%rip), %rdi
    movq $0x90000, 4(%rdi)      /* RSP0 */
    movw $0x68, 102(%rdi)       /* I/O map base */

    /* TSS descriptor at GDT entry 3 */
    lea gdt64(%rip), %rdi
    lea tss(%rip), %rax
    movw $0x67, 24(%rdi)
    movw %ax, 26(%rdi)
    shrq $16, %rax
    movb %al, 28(%rdi)
    movb $0x89, 29(%rdi)
    movb $0, 30(%rdi)
    shrq $8, %rax
    movb %al, 31(%rdi)
    shrq $8, %rax
    movl %eax, 32(%rdi)
    movl $0, 36(%rdi)

    lgdt gdt64_desc(%rip)
    movw $0x18, %ax
    ltr %ax
    ret

/* ---------------- physical page allocator ---------------- */
pmm_alloc:
    movq next_page(%rip), %rax
    addq $4096, next_page(%rip)
    ret

/* ---------------- serial ---------------- */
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
    movw $0x3FA, %dx
    movb $1, %al
    outb %al, %dx
    movw $0x3FC, %dx
    movb $0x0B, %al
    outb %al, %dx
    ret

serial_putc:
    pushq %rax
    pushq %rdx
    movw $0x3FD, %dx
1:  inb %dx, %al
    testb $0x20, %al
    jz 1b
    popq %rdx
    popq %rax
    movw $0x3F8, %dx
    outb %al, %dx
    ret

serial_puts:
    lodsb
    testb %al, %al
    jz 2f
    call serial_putc
    jmp serial_puts
2:  ret

serial_hex:
    pushq %rbx
    pushq %rcx
    movl %eax, %ebx
    movl $8, %ecx
1:  movl %ebx, %eax
    shrl $28, %eax
    cmpl $10, %eax
    jb 2f
    addl $('A'-10), %eax
    jmp 3f
2:  addl $'0', %eax
3:  call serial_putc
    shll $4, %ebx
    loop 1b
    popq %rcx
    popq %rbx
    ret

/* ---------------- exceptions ---------------- */
.macro EXC n
.global isr\n
isr\n:
    pushq $0
    pushq $\n
    jmp isr_common
.endm
EXC 0
EXC 1
EXC 2
EXC 3
EXC 4
EXC 5
EXC 6
EXC 7
EXC 8
EXC 9
EXC 10
EXC 11
EXC 12
EXC 13
EXC 14
EXC 15
EXC 16
EXC 17
EXC 18
EXC 19
EXC 20
EXC 21
EXC 22
EXC 23
EXC 24
EXC 25
EXC 26
EXC 27
EXC 28
EXC 29
EXC 30
EXC 31

/* IRQ stubs 32..47 */
.macro IRQ n
.global isr\n
isr\n:
    pushq $0
    pushq $\n
    jmp irq_common
.endm
IRQ 32
IRQ 33
IRQ 34
IRQ 35
IRQ 36
IRQ 37
IRQ 38
IRQ 39
IRQ 40
IRQ 41
IRQ 42
IRQ 43
IRQ 44
IRQ 45
IRQ 46
IRQ 47

syscall_entry:
    cmpl $1, %eax
    je sys_write
    cmpl $2, %eax
    je sys_exit
    cmpl $3, %eax
    je sys_open
    cmpl $4, %eax
    je sys_read
    cmpl $5, %eax
    je sys_close
    cmpl $9, %eax
    je sys_seek
    movq $-1, %rax
    iretq

sys_write:
    cmpl $1, %ebx
    je 3f
    cmpl $3, %ebx
    jne 4f
    movl %edx, %r8d
    movl %edx, %r9d
    movl %ecx, %esi
    lea vfs_data(%rip), %rdi
    movl %edx, %ecx
    cld
    rep movsb
    movl %r9d, vfs_size(%rip)
    movl %r9d, %eax
    iretq
3:  movl %edx, %r8d
    movl %edx, %r9d
    movl %ecx, %esi
1:  testl %r8d, %r8d
    jz 2f
    movzbl (%rsi), %eax
    call serial_putc
    incq %rsi
    decl %r8d
    jmp 1b
2:  movl %r9d, %eax
    iretq
4:  movq $-1, %rax
    iretq

sys_open:
    movl %ebx, %edi
    lea vfs_name(%rip), %rsi
    movl $10, %ecx
    cld
    repe cmpsb
    jne 1f
    movl $0, vfs_off(%rip)
    movl $3, %eax
    iretq
1:  movq $-1, %rax
    iretq

sys_read:
    cmpl $3, %ebx
    jne 3f
    movl vfs_size(%rip), %r8d
    subl vfs_off(%rip), %r8d
    cmpl %edx, %r8d
    jbe 1f
    movl %edx, %r8d
1:  lea vfs_data(%rip), %rsi
    movl vfs_off(%rip), %eax
    addq %rax, %rsi
    movl %ecx, %edi
    movl %r8d, %ecx
    cld
    rep movsb
    addl %r8d, vfs_off(%rip)
    movl %r8d, %eax
    iretq
3:  movq $-1, %rax
    iretq

sys_close:
    xorl %eax, %eax
    iretq

sys_seek:
    cmpl $3, %ebx
    jne 1f
    movl %ecx, vfs_off(%rip)
    xorl %eax, %eax
    iretq
1:  movq $-1, %rax
    iretq

sys_exit:
    cli
    hlt
    jmp sys_exit

isr_common:
    movq (%rsp), %rax
    lea msg_exc(%rip), %rsi
    call serial_puts
    call serial_hex
    movb $'\n', %al
    call serial_putc
1:  cli
    hlt
    jmp 1b

irq_common:
    movq (%rsp), %rax
    cmpq $32, %rax
    je irq0
    cmpq $33, %rax
    je irq1
    jmp irq_eoi

irq0:
    incq ticks(%rip)
    movq ticks(%rip), %rax
    xorl %edx, %edx
    movl $100, %ecx
    divq %rcx
    testq %rdx, %rdx
    jnz irq_eoi
    movb $'.', %al
    call serial_putc
    jmp irq_eoi

irq1:
    movw $0x60, %dx
    inb %dx, %al
    pushq %rax
    movb $'K', %al
    call serial_putc
    popq %rax
    call serial_hex
    jmp irq_eoi

irq_eoi:
    movb $0x20, %al
    outb %al, $0x20
    addq $16, %rsp
    iretq

.section .rodata
.align 8
user_code:
    .byte 0xB8,0x03,0x00,0x00,0x00      /* open */
    .byte 0xBB,0x00,0x01,0x18,0x00      /* path 0x180100 */
    .byte 0x31,0xC9
    .byte 0xCD,0x80
    .byte 0x89,0xC3                      /* fd */
    .byte 0xB8,0x01,0x00,0x00,0x00      /* write */
    .byte 0xB9,0x00,0x02,0x18,0x00      /* msg 0x180200 */
    .byte 0xBA,0x08,0x00,0x00,0x00
    .byte 0xCD,0x80
    .byte 0xB8,0x09,0x00,0x00,0x00      /* seek */
    .byte 0x31,0xC9
    .byte 0x31,0xD2
    .byte 0xCD,0x80
    .byte 0xB8,0x04,0x00,0x00,0x00      /* read */
    .byte 0xB9,0x00,0x10,0x18,0x00
    .byte 0xBA,0x08,0x00,0x00,0x00
    .byte 0xCD,0x80
    .byte 0x89,0xC2
    .byte 0xB8,0x01,0x00,0x00,0x00      /* write stdout */
    .byte 0xBB,0x01,0x00,0x00,0x00
    .byte 0xB9,0x00,0x10,0x18,0x00
    .byte 0xCD,0x80
    .byte 0xB8,0x02,0x00,0x00,0x00      /* exit */
    .byte 0xCD,0x80
    .byte 0xEB,0xFE
    .fill (0x100 - (. - user_code)),1,0x90
user_path:
    .asciz "hello.txt"
    .fill (0x200 - (. - user_code)),1,0x90
user_msg:
    .ascii "VFS2 OK\n"
user_end:
.equ user_len, user_end - user_code

user_end:
.equ user_len, user_end - user_code

user_end:
.equ user_len, user_end - user_code

vfs_name: .asciz "hello.txt"
msg_m1: .asciz "MeowOS v1.0 x86_64 M4: writable VFS\n"
msg_pmm: .asciz "PMM "
msg_exc: .asciz "EXC "

.section .data
.align 16
gdt64:
    .quad 0
    .quad 0x00AF9A000000FFFF
    .quad 0x00CF92000000FFFF
    .quad 0
    .quad 0
    .quad 0x00AFFA000000FFFF
    .quad 0x00CFF2000000FFFF
gdt64_end:
gdt64_desc:
    .word gdt64_end - gdt64 - 1
    .quad gdt64

.align 8
isr_table:
    .quad isr0,isr1,isr2,isr3,isr4,isr5,isr6,isr7
    .quad isr8,isr9,isr10,isr11,isr12,isr13,isr14,isr15
    .quad isr16,isr17,isr18,isr19,isr20,isr21,isr22,isr23
    .quad isr24,isr25,isr26,isr27,isr28,isr29,isr30,isr31
    .quad isr32,isr33,isr34,isr35,isr36,isr37,isr38,isr39
    .quad isr40,isr41,isr42,isr43,isr44,isr45,isr46,isr47

.section .bss
.align 16
idt: .skip 4096
.align 16
tss: .skip 104
.align 8
ticks: .skip 8
next_page: .skip 8
vfs_size: .skip 4
vfs_off: .skip 4
vfs_data: .skip 512
idt_desc: .skip 10
