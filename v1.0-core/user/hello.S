.code64
.section .text
.global _start
_start:
    lea path(%rip), %rbx
    xorl %ecx, %ecx
    movl $3, %eax
    int $0x80
    movl %eax, %r12d
    movl %eax, %ebx
    movl $4, %eax
    lea buf(%rip), %rcx
    movl $8, %edx
    int $0x80
    testl %eax, %eax
    jz 1f
    movl %eax, %edx
    movl $1, %eax
    movl $1, %ebx
    lea buf(%rip), %rcx
    int $0x80
1:  movl %r12d, %ebx
    xorl %ecx, %ecx
    xorl %edx, %edx
    movl $9, %eax
    int $0x80
    movl %r12d, %ebx
    movl $1, %eax
    lea msg(%rip), %rcx
    movl $8, %edx
    int $0x80
    movl %r12d, %ebx
    xorl %ecx, %ecx
    xorl %edx, %edx
    movl $9, %eax
    int $0x80
    movl %r12d, %ebx
    movl $4, %eax
    lea buf(%rip), %rcx
    movl $8, %edx
    int $0x80
    movl %eax, %edx
    movl $1, %eax
    movl $1, %ebx
    lea buf(%rip), %rcx
    int $0x80
2:  jmp 2b
.section .rodata
path: .asciz "/hello.txt"
msg:  .ascii "VFS7 OK\n"
.section .bss
buf: .skip 16
