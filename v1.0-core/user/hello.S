.code64
.section .text
.global _start
_start:
    movl $10, %eax
    int $0x80
    testl %eax, %eax
    jz .Lchild
.Lparent:
    movl $1, %eax
    movl $1, %ebx
    lea pmsg(%rip), %rcx
    movl $1, %edx
    int $0x80
    movl $0x400000, %ecx
1:  decl %ecx
    jnz 1b
    jmp .Lparent
.Lchild:
    movl $11, %eax
    int $0x80
    movl $1, %eax
    movl $1, %ebx
    lea cmsg(%rip), %rcx
    movl $1, %edx
    int $0x80
    movl $0x400000, %ecx
1:  decl %ecx
    jnz 1b
    jmp .Lchild

.section .rodata
pmsg: .ascii "P"
cmsg: .ascii "C"
