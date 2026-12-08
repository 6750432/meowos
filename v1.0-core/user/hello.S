.code64
.section .text
.global _start
_start:
    movl $13, %eax
    int $0x80
    cmpl $1, %eax
    je .La
.Lb:
    movl $1, %eax
    movl $1, %ebx
    lea bmsg(%rip), %rcx
    movl $1, %edx
    int $0x80
    movl $0x400000, %ecx
1:  decl %ecx
    jnz 1b
    jmp .Lb
.La:
    movl $1, %eax
    movl $1, %ebx
    lea amsg(%rip), %rcx
    movl $1, %edx
    int $0x80
    movl $0x400000, %ecx
1:  decl %ecx
    jnz 1b
    jmp .La

.section .rodata
amsg: .ascii "A"
bmsg: .ascii "B"
