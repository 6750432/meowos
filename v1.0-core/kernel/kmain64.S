/* MeowOS v1.0 M1: pure assembly IDT/PIC/PIT/keyboard bring-up. */
.code64
.section .text, "ax"
.global kmain64
.extern serial_puts
.extern serial_putc

kmain64:
    cli
    call serial_init
    lea msg_m1(%rip), %rsi
    call serial_puts

    /* zero IDT (4096 bytes) */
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

    sti
2:
    hlt
    jmp 2b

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
msg_m1: .asciz "MeowOS v1.0 x86_64 M1: IDT/PIC/PIT/keyboard\n"
msg_exc: .asciz "EXC "

.section .data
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
.align 8
ticks: .skip 8
idt_desc: .skip 10
