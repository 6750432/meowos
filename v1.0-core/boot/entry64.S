.code64
.section .text, "ax"
.global long_entry
.extern kmain64
long_entry:
    movabs $0xFFFFFFFF80000000, %rax
    lea high_entry(%rip), %rcx
    addq %rax, %rcx
    jmp *%rcx
high_entry:
    movw $0x10, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %fs
    movw %ax, %gs
    movw %ax, %ss
    movq $0x90000, %rsp
    xorq %rbp, %rbp
    call kmain64
1:
    cli
    hlt
    jmp 1b
