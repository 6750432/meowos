.code64
.section .text
.global _start
_start:
    movl $1, %eax
    movl $1, %ebx
    lea emsg(%rip), %rcx
    movl $1, %edx
    int $0x80
    movl $0x400000, %ecx
1:  decl %ecx
    jnz 1b
    jmp _start
.section .rodata
emsg: .ascii "E"
