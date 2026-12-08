.code64
.section .text, "ax"
.global long_entry
.extern kmain64
long_entry:
    movw $0x10, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %fs
    movw %ax, %gs
    movw %ax, %ss
    movq $0x90000, %rsp
    xorq %rbp, %rbp
    movw $0x3F8, %dx
    movb $'X', %al
    outb %al, %dx
    call kmain64
1:
    cli
    hlt
    jmp 1b
